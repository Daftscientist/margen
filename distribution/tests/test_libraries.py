# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Checks of the list of system libraries in release.json, and of the tool that holds libmargen against it.

    python3 -m unittest discover -s distribution/tests
"""
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import libraries  # noqa: E402


def linked(*left_out):
    """What `system_libraries` finds in a libmargen that links every library on the list, but for the files `left_out`."""
    return [{"soname": f"{file}.so.1", "path": f"/usr/lib/{file}.so.1.2.3", "package": entry["packages"][0]}
            for entry in libraries.LIBRARIES.values() for file in entry["files"] if file not in left_out]


class TheList(unittest.TestCase):
    def test_every_library_is_described(self):
        for name, entry in libraries.LIBRARIES.items():
            for key in ("licence", "files", "packages", "needed_by", "used_for"):
                self.assertTrue(entry[key], f"{name}: {key}")
            for user in entry["needed_by"]:
                self.assertTrue(user == "libmargen" or user in libraries.LIBRARIES, f"{name} is needed by {user}, which is not on the list")

    def test_a_file_is_found_by_its_exact_name(self):
        self.assertEqual(libraries.listed_as("libz.so.1.3"), "zlib")
        self.assertEqual(libraries.listed_as("libz-1a2b3c4d.so.1.3"), "zlib")       # as a package carries it
        self.assertEqual(libraries.listed_as("libglib-2.0.so.0.8000.0"), "glib")
        self.assertIsNone(libraries.listed_as("libzstd.so.1"))
        self.assertIsNone(libraries.listed_as("libxml2extra.so.1"))

    def test_the_packages_to_install_are_the_same_everywhere(self):
        """The clean images install these packages and nothing else of the engine's, so they prove what INSTALL.md says."""
        expected = libraries.packages_to_install()
        install = (libraries.ROOT / "docs/INSTALL.md").read_text()
        command, = re.findall(r"^sudo apt install (.+)$", install, re.MULTILINE)
        self.assertEqual(sorted(command.split()), expected, "docs/INSTALL.md")
        dockerfile = (libraries.ROOT / "docker/release.Dockerfile").read_text().replace("\\\n", " ")
        for stage in ("smoke-c", "smoke-rust"):
            text = dockerfile.split(f" AS {stage}\n", 1)[1]
            packages = text.split("--no-install-recommends", 1)[1].split("&&", 1)[0].split()
            self.assertEqual(sorted(p for p in packages if p.startswith("lib")), expected, f"docker/release.Dockerfile, {stage}")


class TheCheck(unittest.TestCase):
    def test_the_listed_libraries_pass(self):
        self.assertEqual(libraries.differences(linked()), [])

    def test_a_library_that_is_not_listed_is_refused(self):
        extra = {"soname": "libnew.so.4", "path": "/usr/lib/libnew.so.4.1", "package": "libnew4"}
        problem, = libraries.differences([*linked(), extra])
        self.assertIn("libnew (libnew.so.4, package libnew4) is linked, and release.json does not list it", problem)

    def test_a_listed_library_that_is_no_longer_linked_is_refused(self):
        problem, = libraries.differences(linked("libgraphite2"))
        self.assertIn("release.json lists libgraphite2 under graphite2, and it is not linked", problem)

    def test_a_library_from_another_package_is_refused(self):
        found = linked()
        found[0]["package"] = "somewhere-else"
        self.assertIn("comes from the package somewhere-else", libraries.differences(found)[0])

    @unittest.skipUnless(shutil.which("cc") and shutil.which("ldd") and shutil.which("readelf"), "needs a C compiler and Linux's tools")
    def test_the_command_fails_for_a_file_that_links_an_unlisted_library(self):
        with tempfile.TemporaryDirectory() as temporary:
            work = Path(temporary)
            (work / "unlisted.c").write_text("int unlisted(void) { return 1; }\n")
            (work / "engine.c").write_text("int unlisted(void); int engine(void) { return unlisted(); }\n")
            subprocess.run(["cc", "-shared", "-fPIC", "-o", "libunlisted.so", "unlisted.c"], cwd=work, check=True)
            subprocess.run(["cc", "-shared", "-fPIC", "-o", "libengine.so", "engine.c", "-L.", "-lunlisted", "-Wl,-rpath,$ORIGIN"], cwd=work, check=True)
            result = subprocess.run([sys.executable, libraries.__file__, "check", "--library", work / "libengine.so"], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("libunlisted (libunlisted.so, package unknown) is linked, and release.json does not list it", result.stderr)

    @unittest.skipUnless(shutil.which("cc") and shutil.which("ldd"), "needs a C compiler and Linux's tools")
    def test_a_library_that_is_not_installed_is_not_passed_over(self):
        with tempfile.TemporaryDirectory() as temporary:
            work = Path(temporary)
            (work / "gone.c").write_text("int gone(void) { return 1; }\n")
            (work / "engine.c").write_text("int gone(void); int engine(void) { return gone(); }\n")
            subprocess.run(["cc", "-shared", "-fPIC", "-o", "libgone.so", "gone.c"], cwd=work, check=True)
            subprocess.run(["cc", "-shared", "-fPIC", "-o", "libengine.so", "engine.c", "-L.", "-lgone"], cwd=work, check=True)
            with self.assertRaisesRegex(libraries.LibraryError, "needs libgone.so, which is not installed here"):
                libraries.system_libraries(work / "libengine.so")


class Notices(unittest.TestCase):
    def test_the_licence_texts_a_debian_notice_points_to_are_found(self):
        text = ("can be found in `/usr/share/common-licenses/GPL-3'.\n in /usr/share/common-licenses/LGPL-2.1.\n"
                "see \"/usr/share/common-licenses/Apache-2.0\". /usr/share/common-licenses/LGPL-2.\n")
        self.assertEqual(libraries.COMMON_LICENCE.findall(text), ["GPL-3", "LGPL-2.1", "Apache-2.0", "LGPL-2"])


if __name__ == "__main__":
    unittest.main()
