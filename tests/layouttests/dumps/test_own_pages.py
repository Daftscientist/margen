# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Margen's own layout tests: the pages in own/, each compared with its render tree dump next to it (README.md, "Our own pages").

test_runner.py runs them with the runner's own tests, in the layouttests step of the engine job. The job says where the engine
is in BUILD_DIR. Without that variable the pages are skipped, because there is nothing to lay them out with.
"""
import difflib
import os
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
OWN = os.path.join(HERE, "own")
sys.path.insert(0, os.path.join(ROOT, "scripts", "verify"))
import layouttest_dumps as dumps  # noqa: E402


@unittest.skipUnless(os.environ.get("BUILD_DIR"), "BUILD_DIR names no build of the engine")
class OwnPagesTest(unittest.TestCase):
    maxDiff = None

    def test_pages(self):
        program = os.path.join(ROOT, os.environ["BUILD_DIR"], "bin", "margen_treedump")
        self.assertTrue(os.path.exists(program), "there is no program %s" % program)
        pages = sorted(name for name in os.listdir(OWN) if name.endswith(".html"))
        self.assertTrue(pages, "own/ has no page")
        rows = [{"index": index, "input": page} for index, page in enumerate(pages)]
        answers = dumps.run_batch(rows, [program, "--root", OWN], dict(os.environ), subprocess.DEVNULL, dumps.PAGE_TIMEOUT)
        for index, page in enumerate(pages):
            with self.subTest(page=page):
                status, detail = answers.get(index, ("MISSING", ""))
                self.assertEqual(status, "DUMP", detail)
                expected_file = os.path.join(OWN, page[:-len(".html")] + "-expected.txt")
                expected = dumps.read(expected_file) if os.path.exists(expected_file) else ""
                want, got = (dumps.normalized(text).split("\n") for text in (expected, dumps.unescape(detail)))
                difference = "\n".join(difflib.unified_diff(want, got, "expected", "actual", lineterm=""))
                self.assertEqual(difference, "", "the render tree of %s is not the expected one:\n%s" % (page, difference))
