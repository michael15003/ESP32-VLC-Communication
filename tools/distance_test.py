"""Phase 7 距離與遮光測試。手動輸入 A，只寫 TX，收發結果在每包結束後比對。"""
import argparse
from contextlib import ExitStack
import csv
from datetime import datetime, timezone
import math
from pathlib import Path
import time

import serial
if __package__:
    from .serial_logger import decode, fields
else:
    from serial_logger import decode, fields

ROOT = Path(__file__).resolve().parents[1] / "experiments"
PORTS = {"TX": "COM4", "RX": "COM3"}
SUMMARY = ("trial distance_cm ambient sequence outcome reason locks adc_on adc_off "
           "adc_span threshold weak_events rx_errors corrected_bits").split()


def open_port(name):
    port = serial.Serial(port=None, baudrate=115200, timeout=.15, write_timeout=2)
    port.dtr = port.rts = False
    port.port = name
    port.open()
    return port


def read_rows(ports, writers, files, trial, distance, ambient):
    for side, port in ports.items():
        while port.in_waiting:
            line = port.readline().decode("utf-8", errors="replace").rstrip("\r\n")
            row = dict(decode(line), port=PORTS[side], trial=trial, distance_cm=distance,
                       ambient=ambient, bit_rate=2, timestamp=datetime.now(timezone.utc).isoformat())
            writers[side].writerow(row)
            files[side].flush()
            if line.startswith(("RX_CAL=", "RX_PACKET=", "RX_ERR=", "TX_PACKET=", "DROP=")):
                print(line, flush=True)
            yield side, row
    time.sleep(.015)


def check_role(side, row):
    if row.get("side") != side or row.get("schedule") != "DUAL" or row.get("mode") != "MANCHESTER":
        raise ValueError(f"請確認 {PORTS[side]} 是 {side}，兩端都要使用 Phase 7 dual。")


def ready(read):
    # 先清點等待期間的紀錄，不把上一包的事件算進新一包。
    seen = set()
    adaptive = False
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        for side, row in read(0):
            if row.get("schedule"):
                check_role(side, row)
                seen.add(side)
            if side == "RX" and row.get("calibration") == "SEARCH" and "rx_bit" in row:
                adaptive = True
            if side == "TX" and row["message"].startswith(("TX=", "TX_PACKET=START")):
                raise ValueError("TX 還在傳送。請等 DONE 後再開始。")
        if seen == {"TX", "RX"} and adaptive:
            return
    raise ValueError("未確認兩端的 DUAL 狀態及 RX 自適應搜尋。請檢查埠號、連線及 Phase 7 韌體。")


def collect(ports, read, trial):
    # 唯一寫入點。電腦不向 RX 傳遞時鐘、內容或發送狀態。
    ports["TX"].write(b"A\r\n")
    records = {"TX": [], "RX": []}
    deadline = time.monotonic() + 70
    done = False
    while time.monotonic() < deadline:
        for side, row in read(trial):
            records[side].append(row)
            if side == "TX" and row.get("packet_status") in ("DONE", "ABORT", "DROP") and not done:
                done = True
                # 留足一個接收板狀態報告週期，未收到封包也照常結束。
                deadline = time.monotonic() + 6
    return records["TX"], records["RX"]


def assess(tx, rx):
    starts = [r for r in tx if r.get("packet_status") == "START"]
    ends = [r for r in tx if r.get("packet_status") == "DONE"]
    locks = [r for r in rx if r["message"].startswith("RX_CAL=LOCK")]
    result = dict(sequence=starts[0].get("sequence", "") if starts else "", locks=len(locks),
                  weak_events=sum(r.get("calibration") == "WEAK" for r in rx),
                  rx_errors=sum(r["message"].startswith("RX_ERR=") for r in rx))
    if len(locks) == 1:
        for k in ("adc_on", "adc_off", "adc_span", "threshold"):
            result[k] = locks[0].get(k, "")

    def finish(outcome, reason):
        return dict(result, outcome=outcome, reason=reason)

    if (len(starts) != 1 or len(ends) != 1 or not result["sequence"]
            or ends[0].get("sequence") != result["sequence"]
            or any(r.get("packet_status") in ("ABORT", "DROP") for r in tx)):
        return finish("INVALID", "TX_INCOMPLETE")
    if any(starts[0].get(k) != v for k, v in
           {"payload_len":"1", "fec":"1", "xor_enabled":"1", "injected_bits":"0",
            "transformed_first":"0x1B", "wire_bytes":"11"}.items()):
        return finish("INVALID", "UNEXPECTED_TX")
    # 接收板必須持續回報狀態。斷線、重開機或日誌遺失時不判為光路失敗。
    health = [r for r in rx if r.get("schedule")]
    times = [int(r["device_ms"]) for r in health if r.get("device_ms", "").isdigit()]
    if (len(times) != len(health) or len(times) < 11 or times[-1]-times[0] < 50000
            or any(b <= a or b-a > 8000 for a, b in zip(times, times[1:]))
            or any(r.get("side") != "RX" or r.get("schedule") != "DUAL"
                   or r.get("mode") != "MANCHESTER" for r in health)
            or not health[0].get("logdrop") or health[0]["logdrop"] != health[-1].get("logdrop")
            or any("READY P7" in r["message"] for r in rx+tx)):
        return finish("INVALID", "CHECK_LOG")
    ok = [r for r in rx if r.get("packet_status") == "OK"]
    if len(ok) > 1 or (ok and ok[0].get("sequence") != result["sequence"]):
        return finish("INVALID", "CHECK_SEQUENCE")
    if ok:
        row = ok[0]
        result["corrected_bits"] = row.get("corrected_bits", "")
        if (row.get("crc") == "PASS" and row.get("payload_len") == "1"
                and row["message"].partition(" text=")[2] == "A"):
            return finish("PASS", "OK")
        return finish("FAIL", "CHECK_PAYLOAD")
    if any(r.get("crc") == "FAIL" for r in rx):
        return finish("FAIL", "CRC_FAIL")
    return finish("FAIL", "NO_OK" if locks else "NO_LOCK")


def run(distance, ambient, count):
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S_%fZ")
    run_id = f"field_{stamp}_{distance:g}cm_{ambient}"
    raw = ROOT / "raw_data/local" / run_id
    summary = ROOT / "processed_data/local" / (run_id + ".csv")
    with ExitStack() as stack:
        ports = {k: stack.enter_context(open_port(v)) for k, v in PORTS.items()}
        raw.mkdir(parents=True, exist_ok=False)
        summary.parent.mkdir(parents=True, exist_ok=True)
        def new_file(path):
            return stack.enter_context(path.open("x", encoding="utf-8-sig", newline=""))
        files = {side: new_file(raw / (port + ".csv")) for side, port in PORTS.items()}
        writers = {side: csv.DictWriter(file, fieldnames=fields+["trial"]) for side, file in files.items()}
        for writer in writers.values():
            writer.writeheader()
        log = new_file(summary)
        table = csv.DictWriter(log, fieldnames=SUMMARY)
        table.writeheader()
        log.flush()
        def read(trial):
            return read_rows(ports, writers, files, trial, distance, ambient)
        print(f"{distance:g} cm  {ambient}  |  原始檔 {raw}\n摘要 {summary}")
        valid = passed = 0
        for i in range(1, count+1):
            answer = input(f"第 {i}/{count} 次，固定光路後輸入 A 並按 Enter，或輸入 Q 離開 > ").strip()
            if answer.upper() != "A":
                break
            print("確認 COM4 發送端與 COM3 接收端，請保持位置不動。")
            ready(read)
            row = assess(*collect(ports, read, i))
            table.writerow(dict(row, trial=i, distance_cm=distance, ambient=ambient))
            log.flush()
            print(f"第 {i} 次  {row['outcome']}  {row['reason']}  seq={row['sequence']}")
            if row["outcome"] == "INVALID":
                print("本次紀錄不完整，已保留。請查明原因後另開新組。")
                break
            valid += 1
            passed += row["outcome"] == "PASS"
        if valid:
            print(f"有效紀錄 {valid}/{count}，收到 {passed}/{valid}，PSR={passed/valid:.1%}，PER={(valid-passed)/valid:.1%}")
        print(f"摘要 {summary}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--distance", type=float, required=True, help="實測間距，單位為公分")
    parser.add_argument("--ambient", choices=["室內", "遮光"], required=True)
    parser.add_argument("--trials", type=int, default=3)
    args = parser.parse_args()
    if not math.isfinite(args.distance) or args.distance <= 0 or args.trials < 1:
        parser.error("間距與次數必須大於 0")
    try:
        run(args.distance, args.ambient, args.trials)
    except (KeyboardInterrupt, EOFError):
        print("\n已停止。中途取消的封包不計入已完成的統計。")
    except serial.SerialException as exc:
        parser.exit(1, f"請關閉占用 COM3、COM4 的監控並確認接線。{exc}\n")
    except (ValueError, OSError) as exc:
        parser.exit(1, f"{exc}\n")


if __name__ == "__main__":
    main()
