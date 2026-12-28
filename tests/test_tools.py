"""資料解析與歷史紀錄回歸測試。合成資料只存於暫存目錄。"""
import csv
from pathlib import Path
import tempfile
import unittest
from tools.serial_logger import decode, fields
from tools.analyze_results import capture, root


class Logs(unittest.TestCase):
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
