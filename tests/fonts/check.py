#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Check the bundle, its notices and the faces selected for reference tests."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import tomllib
import unittest
import xml.etree.ElementTree as ET


ROOT = Path(__file__).resolve().parents[2]
FONTS = ROOT / "crates/support/margen-fonts/fonts"


class Bundle(unittest.TestCase):
    def test_notices(self):
        reuse = tomllib.loads((ROOT / "REUSE.toml").read_text())
        for font in FONTS.iterdir():
            with self.subTest(font=font.name):
                expected = "CC0-1.0" if font.name == "Ahem.ttf" else "OFL-1.1"
                notices = []
                for entry in reuse["annotations"]:
                    paths = entry["path"]
                    if isinstance(paths, str):
                        paths = [paths]
                    if any(font.relative_to(ROOT).match(path) for path in paths):
                        notices.append(entry)
                self.assertTrue(any(
                    entry.get("SPDX-FileCopyrightText")
                    and entry.get("SPDX-License-Identifier") == expected
                    for entry in notices
                ))
                self.assertTrue((ROOT / "LICENSES" / f"{expected}.txt").is_file())

    def test_reference_faces(self):
        reference = ROOT / "examples/html-to-png/tests/fonts"
        for name in ("Ahem.ttf", "Poppins_400Regular.ttf", "Poppins_700Bold.ttf"):
            with self.subTest(font=name):
                self.assertEqual((FONTS / name).read_bytes(), (reference / name).read_bytes())

    def test_size_in_guide(self):
        size = sum(font.stat().st_size for font in FONTS.iterdir())
        self.assertIn(f"{size:,} bytes", (ROOT / "docs/FONTS.md").read_text())

    def test_reference_config(self):
        # Model both runners. The suite can install named test faces alongside
        # the bundle, but the worker must never see the machine's catalogue.
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp)
            extra = out / "suite"
            extra.mkdir()
            conf = out / "fonts.conf"
            root = ET.Element("fontconfig")
            ET.SubElement(root, "include").text = str(ROOT / "tests/fonts/fonts.conf")
            ET.SubElement(root, "dir").text = str(extra)
            ET.SubElement(root, "cachedir").text = str(out / "cache")
            ET.ElementTree(root).write(conf, encoding="utf-8")
            env = dict(os.environ, FONTCONFIG_FILE=str(conf), LC_ALL="C.UTF-8")

            def catalogue():
                files = subprocess.check_output(
                    ["fc-list", "-f", "%{file}\\n"], env=env, text=True
                )
                return {Path(name).resolve() for name in files.splitlines()}

            def match(pattern):
                return subprocess.check_output(
                    ["fc-match", "-f", "%{family}", pattern], env=env, text=True
                )

            self.assertEqual(catalogue(), set(FONTS.iterdir()))
            self.assertEqual(match("Inter"), "Noto Sans")
            inter = extra / "Inter.ttf"
            shutil.copyfile(
                ROOT / "crates/support/webleaf/tests/data/fonts/Inter.var.subset.ttf", inter
            )
            # Use a fresh cache, even on filesystems with coarse timestamps.
            root.find("cachedir").text = str(out / "suite-cache")
            ET.ElementTree(root).write(conf, encoding="utf-8")
            self.assertEqual(catalogue(), {*FONTS.iterdir(), inter.resolve()})
            for pattern, family in {
                "Inter": "Inter",
                "Ahem": "Ahem",
                "Poppins:style=Bold": "Poppins",
                "serif": "Noto Serif",
                "sans-serif": "Noto Sans",
                "monospace": "Noto Sans Mono",
                "system-ui": "Noto Sans",
                "sans-serif:charset=634": "Noto Sans Arabic",
                "sans-serif:charset=5e9": "Noto Sans Hebrew",
                "sans-serif:charset=915": "Noto Sans Devanagari",
                "sans-serif:charset=6f22": "Noto Sans CJK SC",
                "sans-serif:charset=1f600": "Noto Emoji",
            }.items():
                with self.subTest(pattern=pattern):
                    self.assertEqual(match(pattern), family)


if __name__ == "__main__":
    unittest.main()
