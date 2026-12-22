"""The ctypes structs of the generated modules match the C headers in size and member offsets (bindings/layout/check.py)."""

import importlib.util
import unittest
from pathlib import Path

CHECK = Path(__file__).resolve().parents[2] / "layout" / "check.py"


class StructLayoutTests(unittest.TestCase):
    def test_structs_match_the_c_headers(self):
        spec = importlib.util.spec_from_file_location("margen_layout_check", CHECK)
        check = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(check)
        self.assertEqual(check.main(["--languages", "python"]), 0)


if __name__ == "__main__":
    unittest.main()
