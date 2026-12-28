"""每份 Phase 6 CSV 取最後一筆完整狀態。不同板子、設定和開機回合各自列出。"""
import argparse
import csv
from pathlib import Path
import sys

keys = ("side schedule mode period_us device_ms intervals maxerr_us missed qfull "
        "logdrop fast_hwm worker_hwm uart_hwm").split()


def summaries(path):
    last = None
    run = 1
    with path.open(encoding="utf-8-sig", newline="") as stream:
        for row in csv.DictReader(stream):
            if not (row.get("side") and row.get("schedule") and row.get("mode")):
                continue
            required = keys[3:7] + ["fast_hwm"]
            if row["schedule"] != "LOOP":
                required += ["missed", "qfull", "logdrop", "worker_hwm", "uart_hwm"]
            if not all((row.get(k) or "").isdigit() for k in required):
                continue
            if last and (any(row[k] != last[k] for k in keys[:4])
                         or int(row["device_ms"]) < int(last["device_ms"])
                         or int(row["intervals"]) < int(last["intervals"])):
                yield last
                run += 1
            last = dict(file=path.name, run=run, **{k: row.get(k, "") for k in keys})
    if last:
        yield last
    else:
        raise ValueError(f"{path.name} 缺少完整的 Phase 6 狀態，請至少錄到一行 RTOS。")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    args = parser.parse_args()
    writer = csv.DictWriter(sys.stdout, fieldnames=["file", "run"] + keys, lineterminator="\n")
    writer.writeheader()
    for path in args.logs:
        try:
            writer.writerows(summaries(path))
        except ValueError as error:
            parser.error(str(error))


if __name__ == "__main__":
    main()
