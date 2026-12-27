"""Tests de tools/bajar_csv.py sin placa ni red."""
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "tools"))
from bajar_csv import merge  # noqa: E402

H = "ms,soil_mv,hora_esp"


class MergeTest(unittest.TestCase):
    def test_first_download(self):
        self.assertEqual(merge([], [H, "1,900,a"]), ([H, "1,900,a"], 1))

    def test_only_new_rows_are_added_and_old_ones_kept(self):
        # La placa ya borró la fila 1, pero en la PC se conserva.
        out, added = merge([H, "1,900,a", "2,901,b"], [H, "2,901,b", "3,902,c"])
        self.assertEqual((out, added), ([H, "1,900,a", "2,901,b", "3,902,c"], 1))

    def test_cut_rows_are_skipped(self):
        self.assertEqual(merge([], [H, "1,9", "2,901,b"])[0], [H, "2,901,b"])

    def test_bad_answers_are_rejected(self):
        with self.assertRaises(ValueError):
            merge([], ["<html>"])
        with self.assertRaises(ValueError):
            merge([H], ["ms,otra", "1,2"])


if __name__ == "__main__":
    unittest.main()
