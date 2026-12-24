#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Tests of the runner of the render tree dump tests (scripts/verify/layouttest_dumps.py): a wrong dump, a crash, a hang and
an empty list must not look like a pass. The engine is replaced by a small program, so this needs no build and no checkout.
Where BUILD_DIR names a build of the engine, as in the engine job, it also runs our own pages (test_own_pages.py).

Run by the layouttests step of the engine job, or by hand: tests/layouttests/dumps/test_runner.py
"""
import contextlib
import io
import os
import sys
import tempfile
import unittest
from unittest import mock

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts", "verify"))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import layouttest_dumps as dumps  # noqa: E402
from test_own_pages import OwnPagesTest  # noqa: E402, F401

DUMP = """layer at (0,0) size 800x600
  RenderView at (0,0) size 800x600
layer at (0,0) size 800x34
  RenderBlock {HTML} at (0,0) size 800x34
    RenderBody {BODY} at (8,8) size 784x18
      RenderText {#text} at (0,0) size 27x18
        text run at (0,0) width 27: "Text"
"""

# Answers a page by the content of its file: the word crash or hang, or the dump to print.
FAKE_ENGINE = """#!%s
import os, sys, time
root = sys.argv[sys.argv.index("--root") + 1]
for line in sys.stdin:
    index, path = line.rstrip("\\n").split("\\t")
    content = open(os.path.join(root, path)).read()
    if content == "crash":
        os.abort()
    if content == "hang":
        time.sleep(60)
    print(index, "DUMP", content.replace("\\\\", "\\\\\\\\").replace("\\n", "\\\\n"), sep="\\t", flush=True)
""" % sys.executable


class RunnerTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.pages, self.data, self.out = (os.path.join(temporary.name, d) for d in ("pages", "data", "out"))
        os.mkdir(self.pages)
        os.mkdir(self.data)
        self.program = os.path.join(temporary.name, "engine")
        self.write(self.program, FAKE_ENGINE)
        os.chmod(self.program, 0o755)
        for name, value in (("LAYOUT_TESTS", self.pages), ("DATA", self.data), ("PAGE_TIMEOUT", 5.0),
                            ("fetch_expected_results", lambda directories: None),
                            ("webkit_font_env", lambda out: dict(os.environ))):
            patch = mock.patch.object(dumps, name, value)
            patch.start()
            self.addCleanup(patch.stop)

    @staticmethod
    def write(path, text):
        with open(path, "w") as f:
            f.write(text)

    def run_suite(self, pages, passing=(), same_tree=(), update=False):
        """Runs pages {name: what the engine makes of it}, all expected to be DUMP. Returns (exit status, last line, log)."""
        for name, content in pages.items():
            self.write(os.path.join(self.pages, name + ".html"), content)
            self.write(os.path.join(self.pages, name + "-expected.txt"), DUMP)
        self.write(os.path.join(self.data, "tests.tsv"),
                   "# a comment\n" + "".join("%s.html\t%s-expected.txt\t-\n" % (n, n) for n in pages))
        self.write(os.path.join(self.data, "pass.txt"), "".join(n + ".html\n" for n in passing))
        self.write(os.path.join(self.data, "same-tree.txt"), "".join(n + ".html\n" for n in same_tree))
        log = io.StringIO()
        with contextlib.redirect_stdout(log):
            status, line = dumps.run(self.program, [], self.out, 2, update)
        return status, line, log.getvalue()

    def statuses(self):
        with open(os.path.join(self.out, "results.tsv")) as f:
            return {line.split("\t")[0][:-len(".html")]: line.split("\t")[1] for line in f}

    def test_equal_dump_passes(self):
        status, line, _ = self.run_suite({"a": DUMP, "b": DUMP}, passing=["a", "b"])
        self.assertEqual(status, 0)
        self.assertIn("2 of 2 exact", line)

    def test_wrong_expectation_fails(self):
        wrong = DUMP.replace("RenderBody {BODY}", "RenderBlock {DIV}")
        status, line, log = self.run_suite({"a": DUMP, "b": wrong}, passing=["a", "b"])
        self.assertEqual(status, 1)
        self.assertEqual(self.statuses(), {"a": "PASS", "b": "FAIL"})
        self.assertIn("REGRESSION b.html: FAIL", log)
        self.assertIn("1 of 2 exact, 0 with the same tree only, 1 failed; REGRESSED", line)

    def test_one_pixel_is_not_a_pass(self):
        status, line, log = self.run_suite({"a": DUMP.replace("width 27", "width 28")}, passing=["a"])
        self.assertEqual(status, 1)
        self.assertIn("REGRESSION a.html: SAME-TREE", log)
        self.assertIn("0 of 1 exact, 1 with the same tree only, 0 failed", line)

    def test_same_tree_that_becomes_a_failure_is_a_regression(self):
        status, _, log = self.run_suite({"a": DUMP.replace("RenderText", "RenderInline")}, same_tree=["a"])
        self.assertEqual(status, 1)
        self.assertIn("REGRESSION a.html: FAIL", log)

    def test_crash_fails_and_the_next_pages_still_run(self):
        # No page is in a baseline: a crash fails the run all the same.
        status, line, log = self.run_suite({"a": DUMP, "b": "crash", "c": DUMP})
        self.assertEqual(status, 1)
        self.assertEqual(self.statuses(), {"a": "PASS", "b": "CRASH", "c": "PASS"})
        self.assertIn("NO DUMP b.html: CRASH", log)
        self.assertIn("1 failed; PAGES WITHOUT A DUMP", line)

    def test_hang_fails_and_the_next_pages_still_run(self):
        status, _, log = self.run_suite({"a": DUMP, "b": "hang", "c": DUMP})
        self.assertEqual(status, 1)
        self.assertEqual(self.statuses(), {"a": "PASS", "b": "TIMEOUT", "c": "PASS"})
        self.assertIn("NO DUMP b.html: TIMEOUT", log)

    def test_empty_list_is_an_error(self):
        status, line, _ = self.run_suite({})
        self.assertEqual(status, 1)
        self.assertIn("lists no test", line)

    def test_empty_selection_is_an_error(self):
        # A checkout without a dump test, for example after the directories have moved.
        with mock.patch.object(dumps, "add_to_checkout", lambda paths: None), self.assertRaises(SystemExit) as raised:
            dumps.select_tests(["fast/block"])
        self.assertIn("no render tree dump test found", str(raised.exception))

    def test_missing_program_is_an_error(self):
        os.remove(self.program)
        status, line, _ = self.run_suite({"a": DUMP})
        self.assertEqual(status, 1)
        self.assertIn("there is no program", line)

    def test_test_that_left_the_list_is_a_regression(self):
        status, _, log = self.run_suite({"a": DUMP}, passing=["a", "gone"])
        self.assertEqual(status, 1)
        self.assertIn("REGRESSION gone.html: MISSING", log)

    def test_accept_keeps_same_tree_apart_from_passes(self):
        self.run_suite({"a": DUMP, "b": DUMP.replace("width 27", "width 28"), "c": DUMP.replace("RenderText", "RenderInline")},
                       same_tree=["a"], update=True)
        self.assertEqual(dumps.load_baseline("pass.txt"), ["a.html"])
        self.assertEqual(dumps.load_baseline("same-tree.txt"), ["b.html"])

    def test_dump_text_survives_the_pipe(self):
        text = 'text run: "a\\\\n b\\x{A0}"\nnext'
        self.assertEqual(dumps.unescape(dumps.escape(text)), text)


if __name__ == "__main__":
    unittest.main()
