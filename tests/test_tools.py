"""資料解析與歷史紀錄回歸測試。合成資料只存於暫存目錄。"""
import csv
from pathlib import Path
import tempfile
import unittest
from contextlib import redirect_stdout
from io import StringIO
from unittest.mock import patch
from tools.serial_logger import decode, fields, main as log_serial
from tools.compare_runtime import summaries
from tools.analyze_results import capture, root


class Logs(unittest.TestCase):
    def test_events_only_keeps_raw_lines(self):
        lines = ["RX=-1 i=-1", "RTOS=SINGLE side=RX", "RX_PACKET=OK crc=PASS text=A",
                 "RX_ERR=MANCHESTER", "RX_PACKET=CRC crc=FAIL", "RX_CAL=LOCK th=3300/3360"]
        with tempfile.TemporaryDirectory() as folder, patch("tools.serial_logger.serial.Serial") as port:
            path = Path(folder) / "simulation.csv"
            stream = port.return_value.__enter__.return_value
            stream.readline.side_effect = [(s + "\r\n").encode() for s in lines] + [KeyboardInterrupt()]
            output = StringIO()
            with patch("sys.argv", ["logger", "COM3", str(path), "--events-only"]), redirect_stdout(output):
                log_serial()
            self.assertEqual(output.getvalue().splitlines()[1:], lines[2:])
            with path.open(encoding="utf-8-sig", newline="") as f:
                rows = list(csv.DictReader(f))
            self.assertEqual([r["message"] for r in rows], lines)
            self.assertEqual((rows[0]["ambient"], rows[0]["distance_cm"]), ("", ""))
            stream.write.assert_not_called()

    def test_calibration(self):
        cal = decode("RX_CAL=LOCK on=2801 off=3201 span=400 th=2961/3041 t=10")
        self.assertEqual([cal[k] for k in ("calibration", "adc_on", "adc_off", "adc_span",
                                         "threshold")], ["LOCK", "2801", "3201", "400", "2961/3041"])
        self.assertEqual(decode("RX=1 th=2900/3000 cal=LOCK")["threshold"], "2900/3000")
        self.assertEqual(decode("RX=0")["threshold"], "3900/4000")
        self.assertNotIn("threshold", decode("RX_PACKET=OK text=th=1/2"))

    def test_runtime(self):
        status = ("RTOS=DUAL side=RX mode=MANCHESTER t=5000 fast_core=1 worker_core=0 "
                  "period_us=5000 intervals=999 maxerr_us=7 missed=0 qfull=0 logdrop=0 "
                  "fast_hwm=2048 worker_hwm=3560 uart_hwm=2056")
        self.assertEqual(decode(status)["schedule"], "DUAL")
        self.assertNotIn("uart_hwm", decode(status.replace("DUAL", "LOOP")))
        self.assertNotIn("schedule", decode("RX_PACKET=OK text=RTOS=DUAL"))
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "simulation.csv"
            with path.open("w", newline="", encoding="utf-8") as f:
                writer = csv.DictWriter(f, fieldnames=fields)
                writer.writeheader()
                writer.writerow(decode(status))
                writer.writerow(decode(status.replace("t=5000", "t=10000").replace("999", "1999")))
                writer.writerow(decode(status))
                writer.writerow(decode(status.replace("DUAL", "SINGLE")))
                writer.writerow(decode(status[:-4]))
            rows = list(summaries(path))
            self.assertEqual([r["intervals"] for r in rows], ["1999", "999", "999"])
            self.assertEqual(rows[-1]["schedule"], "SINGLE")

    def test_protection(self):
        tx = decode("TX_PACKET=START fec=1 xor=1 inject=1 first=0x1B bytes=11")
        self.assertEqual([tx[k] for k in ("fec", "xor_enabled", "injected_bits",
                                          "transformed_first", "wire_bytes")],
                         ["1", "1", "1", "0x1B", "11"])
        rx = decode("RX_PACKET=OK crc=PASS corrected=1 text=corrected=9")
        self.assertEqual(rx["corrected_bits"], "1")
        self.assertEqual(decode("RX_PACKET=CRC crc=FAIL corrected=0")["corrected_bits"], "0")

    def test_line_code(self):
        tx = decode("TX=1 i=0 mode=MANCHESTER half=0 led=0")
        self.assertEqual((tx["mode"], tx["half"], tx["led"]), ("MANCHESTER", "0", "0"))
        rx = decode("RX=0 i=8 light=0 mode=MANCHESTER phase_ms=-15")
        self.assertEqual((rx["light"], rx["phase_ms"]), ("0", "-15"))
        self.assertEqual(decode("RX_PACKET=OK mode=NRZ text=mode=BAD")["mode"], "NRZ")
        self.assertEqual(decode("RX_ERR=MANCHESTER")["packet_status"], "MANCHESTER")

    def test_packets(self):
        ok = decode("RX_PACKET=OK seq=2 len=3 crc=PASS order=GAP t=778 text=seq=5")
        self.assertEqual([ok[k] for k in ("packet_status", "sequence", "payload_len",
                                          "crc", "sequence_order", "device_ms")],
                         ["OK", "2", "3", "PASS", "GAP", "778"])
        bad = decode("RX_PACKET=CRC crc=FAIL t=781")
        self.assertEqual(bad["crc"], "FAIL")
        self.assertNotIn("sequence", bad)
        self.assertEqual(decode("TX_PACKET=DONE seq=2 t=782")["packet_status"], "DONE")

    def test_events(self):
        event = decode("RX_OK=0x41 duration=4750 text=A TX=1")
        self.assertEqual(event["byte_hex"], "0x41")
        self.assertNotIn("tx_bit", event)
        self.assertEqual(decode("RX_ERR=TIMEOUT duration=500")["packet_status"], "TIMEOUT")
        self.assertEqual(decode("TX=1 i=0 byte=0x41 t=123")["tx_bit"], "1")
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "simulation.csv"
            with path.open("w", newline="", encoding="utf-8") as f:
                w = csv.DictWriter(f, fieldnames=fields)
                w.writeheader()
                w.writerow(decode("RX=1 i=0 raw=3830 avg=3838 min=3820 max=3850 t=1"))
                w.writerow(decode("RX=0 i=1 avg=3375.5 th=3115/3275 cal=LOCK t=500"))
                w.writerow(event)
            self.assertEqual(capture(path), {"RX_OK": 1})
            self.assertTrue(path.with_suffix(".png").exists())

    def test_records(self):
        with (root / "raw_data/phase2_1.csv").open(encoding="utf-8-sig") as f:
            events = list(csv.DictReader(f))
        self.assertEqual(events[0]["duration_ms"], "301")
        complete = [int(r["duration_ms"]) for r in events if r["complete"] == "1"]
        self.assertEqual(complete, [2001] * 7)


if __name__ == "__main__":
    unittest.main()
