#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Check the bundle, its notices and the faces selected for reference tests."""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import tomllib
import unittest


ROOT = Path(__file__).resolve().parents[2]
FONTS = ROOT / "crates/support/margen-fonts/fonts"
EXTRA = ROOT / "tests/fonts/extra"
sys.path.insert(0, str(ROOT / "tests/fonts"))
import runner_fonts  # noqa: E402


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
        # The configuration the test runners write. A suite adds its own faces,
        # but the worker must never see the machine's catalogue.
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp)
            suite = out / "suite"
            suite.mkdir()
            env = runner_fonts.environment(out / "fonts.conf", out / "cache", [suite])

            def fontconfig(program, form, *pattern):
                return subprocess.check_output([program, "-f", form, *pattern], env=env, text=True)

            def catalogue():
                files = fontconfig("fc-list", "%{file}\\n")
                return {Path(name).resolve() for name in files.splitlines()}

            def match(pattern):
                return fontconfig("fc-match", "%{family}", pattern)

            test_faces = {*FONTS.iterdir(), *EXTRA.glob("*.ttf")}
            self.assertEqual(catalogue(), test_faces)
            inter = suite / "Inter.ttf"
            shutil.copyfile(
                ROOT / "crates/support/webleaf/tests/data/fonts/Inter.var.subset.ttf", inter
            )
            # Use a fresh cache, even on filesystems with coarse timestamps.
            env = runner_fonts.environment(out / "fonts.conf", out / "suite-cache", [suite])
            self.assertEqual(catalogue(), {*test_faces, inter.resolve()})
            # A hyphen in a family name is escaped: fontconfig reads the text after it as a size.
            for pattern, family in {
                "Inter": "Inter",
                "Ahem": "Ahem",
                "Poppins:style=Bold": "Poppins",
                "serif": "Noto Serif",
                "sans\\-serif": "Noto Sans",
                "sans": "Noto Sans",
                "system\\-ui": "Noto Sans",
                "monospace": "Noto Sans Mono",
                # Fallback: the engine names a character and no family.
                ":charset=41": "Noto Sans",
                ":charset=634": "Noto Sans Arabic",
                ":charset=5e9": "Noto Sans Hebrew",
                ":charset=915": "Noto Sans Devanagari",
                ":charset=6f22": "Noto Sans CJK SC",
                ":charset=1f600": "Noto Emoji",
            }.items():
                with self.subTest(pattern=pattern):
                    self.assertEqual(match(pattern), family)
            # A family that is not installed stays alone in the pattern, or the engine takes the
            # substitute for the family and never tries the rest of the page's list.
            families = subprocess.check_output(
                ["fc-pattern", "-c", "-f", "%{family}", "No Such Family"], env=env, text=True
            )
            self.assertEqual(set(families.split(",")), {"No Such Family"})


if __name__ == "__main__":
    unittest.main()
