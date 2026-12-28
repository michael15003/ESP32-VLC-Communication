"""單埠唯讀記錄。時間戳只供離線分析。"""
import argparse
import csv
import re
from datetime import datetime, timezone
from pathlib import Path
import serial

runtime_fields = ("side fast_core worker_core period_us intervals maxerr_us missed qfull "
                  "logdrop fast_hwm worker_hwm uart_hwm").split()
fields = "timestamp port device_ms index adc_raw adc_avg adc_min adc_max threshold tx_bit rx_bit sequence crc corrected_bits packet_status duration_ms distance_cm bit_rate ambient byte_hex payload_len sequence_order byte_offset mode half led light phase_ms fec xor_enabled injected_bits transformed_first wire_bytes schedule".split() + runtime_fields + ["message"]
mapping = dict(t="device_ms", i="index", raw="adc_raw", avg="adc_avg", min="adc_min",
               max="adc_max", TX="tx_bit", RX="rx_bit", duration="duration_ms",
               byte="byte_hex", RX_OK="byte_hex", TX_DONE="byte_hex",
               seq="sequence", crc="crc", order="sequence_order", len="payload_len",
               mode="mode", half="half", led="led", light="light", phase_ms="phase_ms",
               fec="fec", xor="xor_enabled", inject="injected_bits", corrected="corrected_bits",
               first="transformed_first", bytes="wire_bytes",
               offset="byte_offset", TX_PACKET="packet_status", RX_PACKET="packet_status")


mapping.update({key: key for key in runtime_fields})
mapping["RTOS"] = "schedule"


def decode(line):
    row = {"message": line}
    prefix = line.split(" text=", 1)[0]
    for key, value in re.findall(r"(\w+)=(\S+)", prefix):
        if key in mapping:
            row[mapping[key]] = value
        if key in ("TX_DONE", "RX_OK", "RX_ERR", "DROP"):
            row["packet_status"] = key if key != "RX_ERR" else value
    if row.get("schedule") == "LOOP":
        for key in ("worker_core", "worker_hwm", "uart_hwm", "missed", "qfull", "logdrop"):
            row.pop(key, None)
    if "rx_bit" in row:
        row["threshold"] = "3900/4000"
    return row


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("port", choices=["COM3", "COM4"])
    ap.add_argument("output", type=Path)
    ap.add_argument("--distance", type=float, required=True)
    ap.add_argument("--ambient", required=True)
    args = ap.parse_args()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with serial.Serial(port=None, baudrate=115200, timeout=1) as stream:
        stream.dtr = stream.rts = False
        stream.port = args.port
        stream.open()
        with args.output.open("x", encoding="utf-8-sig", newline="") as file:
            writer = csv.DictWriter(file, fieldnames=fields)
            writer.writeheader()
            try:
                while True:
                    data = stream.readline()
                    if not data:
                        continue
                    line = data.decode("utf-8", errors="replace").rstrip("\r\n")
                    print(line, flush=True)
                    writer.writerow(dict(decode(line), port=args.port, bit_rate=2,
                                         distance_cm=args.distance, ambient=args.ambient,
                                         timestamp=datetime.now(timezone.utc).isoformat()))
                    file.flush()
            except KeyboardInterrupt:
                pass


if __name__ == "__main__":
    main()
