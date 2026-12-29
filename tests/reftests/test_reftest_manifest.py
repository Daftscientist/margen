# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Tests of the exclusion list of scripts/reftest-manifest.py (tests/reftests/needs-script.tsv).

Run: python3 -I tests/reftests/test_reftest_manifest.py
"""
import importlib.util
import os
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
spec = importlib.util.spec_from_file_location("reftest_manifest", os.path.join(ROOT, "scripts", "reftest-manifest.py"))
manifest = importlib.util.module_from_spec(spec)
spec.loader.exec_module(manifest)


def read_excluded():
    with open(os.path.join(ROOT, "tests", "reftests", "excluded.tsv")) as f:
        return dict(line.rstrip("\n").split("\t", 1) for line in f if line.strip())


class ScanDirectoriesTest(unittest.TestCase):
    def test_a_css_module_is_scanned_only_when_named(self):
        # The checkout has more of css/ than the reftests use (scripts/fetch-wpt.sh).
        self.assertNotIn("css", manifest.SCAN_DIRS)
        self.assertNotIn("css/css-view-transitions", manifest.SCAN_DIRS)

    def test_the_committed_lists_are_of_the_scanned_directories(self):
        with open(os.path.join(ROOT, "tests", "reftests", "quick.txt")) as f:
            tests = [line.strip() for line in f if line.strip()] + list(read_excluded())
        prefixes = tuple(d + "/" for d in manifest.SCAN_DIRS)
        self.assertEqual([t for t in tests if not t.startswith(prefixes)], [])


class ToleranceTest(unittest.TestCase):
    def test_the_meta_element_may_have_a_prefix(self):
        # As in svg/shapes/rect-03.svg.
        for text in ('<meta name="fuzzy" content="0-54;0-100"/>', '<html:meta name="fuzzy" content="0-54;0-100"/>', '<h:meta content="0-54;0-100" name="fuzzy"/>'):
            match = manifest.META_FUZZY.search(text) or manifest.META_FUZZY_REV.search(text)
            self.assertEqual(match and match.group(1), "0-54;0-100", text)


class NeedsScriptListTest(unittest.TestCase):
    def test_the_two_tests_of_the_gap_are_listed(self):
        listed = manifest.load_needs_script()
        self.assertIn("css/CSS2/text/letter-spacing-102.xht", listed)
        self.assertIn("css/selectors/invalidation/any-link-attribute-removal.html", listed)

    def test_every_entry_says_what_the_handler_does(self):
        for test, note in manifest.load_needs_script().items():
            self.assertTrue(note.strip(), test)

    def test_the_list_is_sorted_and_has_no_duplicates(self):
        with open(os.path.join(ROOT, "tests", "reftests", "needs-script.tsv")) as f:
            tests = [line.split("\t")[0] for line in f if line.strip() and not line.startswith("#")]
        self.assertEqual(tests, sorted(set(tests)))

    def test_the_committed_exclusion_list_has_every_entry(self):
        excluded = read_excluded()
        for test in manifest.load_needs_script():
            self.assertIn(excluded.get(test), ("needs-script", "script"), test)

    def test_the_script_rule_does_not_see_an_inline_handler(self):
        # Why the list exists: letter-spacing-102.xht has no <script> element, only onload="...".
        page = '<body onload="document.getElementById(\'alter\').style.letterSpacing = \'7em\'"><p>x</p></body>'
        self.assertEqual([name for name, rx in manifest.RULES if rx.search(page)], [])


if __name__ == "__main__":
    unittest.main(verbosity=2)
