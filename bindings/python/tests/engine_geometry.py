"""Runs the shared geometry cases (bindings/conformance/geometry.json) through the Python package, against the engine.

The test double has no layout, so this file is not one of the `test_*.py` that run against it. bindings/conformance/run-engine.sh
runs it, with MARGEN_LIBRARY naming libmargen.
"""

import json
import os
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "src"))

import margen  # noqa: E402

CASES = json.loads((HERE.parents[1] / "conformance" / "geometry.json").read_text(encoding="utf-8"))["cases"]
ENGINES = {"Style": margen.Style, "Layout": margen.Layout}


def find(document, selector):
    element = document.query_selector(selector)
    assert element is not None, f"no element matches {selector}"
    return margen.HTMLElement.downcast(element)


def numbers(rect):
    return [rect.x, rect.y, rect.width, rect.height]


class Geometry(unittest.TestCase):
    maxDiff = None

    def check(self, document, elements):
        for want in elements:
            e = find(document, want["selector"])
            parent = e.offset_parent
            got = {
                "selector": want["selector"],
                "boundingClientRect": numbers(e.get_bounding_client_rect()),
                "clientRects": [numbers(rect) for rect in e.get_client_rects()],
                "offset": [e.offset_left, e.offset_top, e.offset_width, e.offset_height],
                "client": [e.client_left, e.client_top, e.client_width, e.client_height],
                "scroll": [e.scroll_left, e.scroll_top, e.scroll_width, e.scroll_height],
            }
            self.assertEqual(got, {key: value for key, value in want.items() if key != "offsetParent"})
            expected = want["offsetParent"] and find(document, want["offsetParent"])
            self.assertEqual(parent, expected, f"offsetParent of {want['selector']}")

    def test_the_shared_cases(self):
        self.assertTrue(CASES)
        for case in CASES:
            with self.subTest(case["id"]):
                engines = [ENGINES[name]() for name in case.get("engines", ["Style", "Layout"])]
                window = margen.Window(html=case["html"], width=case["width"], height=case["height"], engines=engines)
                document = window.document
                self.check(document, case["elements"])
                if "change" in case:
                    change = case["change"]
                    find(document, change["selector"]).set_attribute(change["attribute"], change["value"])
                    self.check(document, case["after"])
                if "error" in case:
                    want = case["error"]
                    with self.assertRaises(margen.DomException) as raised:
                        find(document, want["selector"]).get_bounding_client_rect()
                    self.assertEqual(raised.exception.name, want["name"])
                    for part in want["says"]:
                        self.assertIn(part, raised.exception.message)

    def test_a_list_of_rects_is_a_sequence(self):
        window = margen.Window(html="<!doctype html><body style='margin: 0'><p style='margin: 0; height: 5px'>", engines=[margen.Style(), margen.Layout()])
        rects = window.document.query_selector("p").get_client_rects()
        self.assertEqual((len(rects), rects[0].height, rects[-1].height), (1, 5, 5))
        with self.assertRaises(IndexError):
            rects[1]
        self.assertEqual(repr(rects[0]), "DOMRect(x=0, y=0, width=1280, height=5)")


if __name__ == "__main__":
    if not os.environ.get("MARGEN_LIBRARY"):
        sys.exit("set MARGEN_LIBRARY to libmargen: the test double has no layout")
    unittest.main()
