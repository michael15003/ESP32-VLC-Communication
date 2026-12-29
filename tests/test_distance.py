"""距離測試的合成串口與離線判定，所有輸出放在暫存目錄。"""
import csv
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from tools import distance_test as d

START = "TX_PACKET=START seq=0 len=1 mode=MANCHESTER fec=1 xor=1 inject=0 first=0x1B bytes=11"
DONE = "TX_PACKET=DONE seq=0 t=60000 mode=MANCHESTER"
LOCK = "RX_CAL=LOCK on=3820 off=4094 span=274 th=3929/3985 t=10000"
OK = "RX_PACKET=OK seq=0 len=1 crc=PASS order=NEXT t=55100 mode=MANCHESTER fec=1 xor=1 corrected=0 text=A"


def status(t, side="RX"):
    return f"RTOS=DUAL side={side} mode=MANCHESTER t={t} logdrop=0"


class Field(unittest.TestCase):
    def setUp(self):
        self.tx = list(map(d.decode, [START, DONE]))
        self.rx = [d.decode(status(5000*i)) for i in range(1, 13)]

    def outcome(self, *extra):
        return d.assess(self.tx, self.rx + list(map(d.decode, extra)))["outcome"]

    def test_one_result_per_packet(self):
        self.assertEqual(self.outcome(LOCK, OK), "PASS")
        self.assertEqual(self.outcome(LOCK, OK.replace("NEXT", "GAP").replace("corrected=0","corrected=1")), "PASS")
        self.assertEqual(self.outcome(LOCK, OK+"B"), "FAIL")
        self.assertEqual(self.outcome(LOCK, OK.replace("seq=0", "seq=2")), "INVALID")
        self.assertEqual(self.outcome(LOCK, OK, OK), "INVALID")
        self.assertEqual(self.outcome(), "FAIL")
        self.assertEqual(self.outcome("RX_CAL=WEAK span=43", "RX_ERR=STOP","RX_ERR=MANCHESTER"), "FAIL")
        self.assertEqual(self.outcome(LOCK, "RX_PACKET=CRC crc=FAIL"), "FAIL")
        self.assertEqual(self.outcome(LOCK, "RX_PACKET=SYNC crc=NA"), "FAIL")

    def test_incomplete(self):
        self.assertEqual(d.assess(self.tx, [])["outcome"], "INVALID")
        self.assertEqual(d.assess(self.tx[:-1], self.rx)["outcome"], "INVALID")
        self.assertEqual(d.assess(self.tx+[d.decode("TX_PACKET=ABORT")], self.rx)["outcome"], "INVALID")
        self.rx[-1]["logdrop"]="1"
        self.assertEqual(self.outcome(), "INVALID")
        del self.rx[5]
        self.rx[-1]["logdrop"]="0"
        self.assertEqual(self.outcome(), "INVALID")

    def test_wrong_port(self):
        with self.assertRaises(ValueError):
            d.ready(lambda _: [("TX",d.decode(status(0)))])

    def test_full_session(self):
        class Port:
            def __init__(self, side):
                self.side=side
                self.buffer=[status(1,side)]
                self.writes=[]
                if side=="RX":
                    self.buffer.append("RX=-1 i=-1 cal=SEARCH")
            def __enter__(self):
                return self
            def __exit__(self, *args):
                pass
            @property
            def in_waiting(self):
                return len(self.buffer)
            def readline(self):
                return (self.buffer.pop(0)+"\r\n").encode()
            def write(self, data):
                self.writes.append(data)
                self.buffer.extend([START, DONE])
                rx.buffer.extend([status(i*5000) for i in range(1,13)]+[LOCK, OK])
        tx,rx=Port("TX"),Port("RX")
        with tempfile.TemporaryDirectory() as folder, patch.object(d, "ROOT", Path(folder)), \
                patch.object(d, "open_port", side_effect=[tx,rx]), patch("builtins.input", return_value="A"), \
                patch.object(d.time, "monotonic", side_effect=range(200)), \
                patch.object(d.time,"sleep"), redirect_stdout(StringIO()) as output:
            d.run(.5,"室內",1)
            self.assertEqual(tx.writes,[b"A\r\n"])
            self.assertEqual(rx.writes,[])
            self.assertIn("PSR=100.0%",output.getvalue())
            path,=Path(folder,"processed_data/local").glob("*.csv")
            with path.open(encoding="utf-8-sig") as f:
                row,=csv.DictReader(f)
            self.assertEqual([row[k] for k in ("outcome","distance_cm","ambient","adc_span")],
                             ["PASS","0.5","室內","274"])
            self.assertEqual(len(list(Path(folder,"raw_data/local").glob("*/*.csv"))),2)
