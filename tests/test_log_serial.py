"""Tests de tools/log_serial.py sin placa: python3 -m unittest discover -s tests"""
import datetime as dt
import io
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "tools"))
from log_serial import DEFAULT_HEADER, CsvLogger  # noqa: E402

FIXED = dt.datetime(2026, 12, 23, 10, 30, 0)
ROW = "12000,2100,2105,43.2,24.1,55,23.8,1800,54.5,1.34,14.6,2026-12-23 10:30:00,25.0,21.0,13.0,60,OK,OK,OK"


def make():
    out = io.StringIO()
    return CsvLogger(out, now=lambda: FIXED), out


class CsvLoggerTest(unittest.TestCase):
    def test_header_then_rows(self):
        lg, out = make()
        self.assertIsNone(lg.feed(DEFAULT_HEADER + "\r\n"))
        self.assertEqual(lg.feed(ROW + "\n"), ROW)
        self.assertEqual(out.getvalue().splitlines(),
                         ["hora," + DEFAULT_HEADER, "2026-12-23 10:30:00," + ROW])

    def test_rows_without_header_get_default_header(self):
        # El puerto se abre sin resetear la placa: el encabezado ya pasó.
        lg, out = make()
        lg.feed(ROW)
        lines = out.getvalue().splitlines()
        self.assertEqual(lines[0], "hora," + DEFAULT_HEADER)
        self.assertEqual(len(lines), 2)

    def test_messages_are_shown_not_saved(self):
        lg, out = make()
        self.assertEqual(lg.feed("# CAL seco=2800 mV  mojado=1200 mV"), "# CAL seco=2800 mV  mojado=1200 mV")
        self.assertEqual(out.getvalue(), "")

    def test_garbage_and_cut_lines_are_skipped(self):
        lg, out = make()
        for junk in ["", "   ", "ets Jun  8 2016 00:22:57", "rst:0x1 (POWERON_RESET)", "2105,43.2,24.1"]:
            self.assertIsNone(lg.feed(junk))
        self.assertEqual(out.getvalue(), "")

    def test_empty_cells_are_kept(self):
        lg, out = make()
        row = "22000,2100,2105,,,,23.8,1800,54.5,,,,,,,60,OK,SIN_DATO,SIN_DATO"  # DHT sin respuesta, sin calibrar y sin hora
        self.assertEqual(lg.feed(row), row)
        self.assertTrue(out.getvalue().endswith("," + row + "\n"))

    def test_repeated_header_is_written_once(self):
        lg, out = make()
        lg.feed(DEFAULT_HEADER)
        lg.feed(ROW)
        lg.feed(DEFAULT_HEADER)  # tecla 'h' o reinicio de la placa
        lg.feed(ROW)
        self.assertEqual(out.getvalue().count("hora,"), 1)
        self.assertEqual(len(out.getvalue().splitlines()), 3)


class HeaderMatchesFirmwareTest(unittest.TestCase):
    def test_default_header_matches_firmware(self):
        src = (pathlib.Path(__file__).resolve().parent.parent / "firmware/monitor/main.cpp").read_text()
        self.assertIn(f'CSV_HEADER = "{DEFAULT_HEADER}";', src)


if __name__ == "__main__":
    unittest.main()
