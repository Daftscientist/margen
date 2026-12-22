# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Tests of how scripts/run-reftests.py turns comparison results into test results (evaluate()).

Run: python3 -I tests/reftests/test_run_reftests.py
The graphs are synthetic: each file lists its references, and each comparison is given as passing or failing,
as the renderer would have reported it.
"""
import importlib.util
import itertools
import os
import sys
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
spec = importlib.util.spec_from_file_location("run_reftests", os.path.join(ROOT, "scripts", "run-reftests.py"))
run_reftests = importlib.util.module_from_spec(spec)
spec.loader.exec_module(run_reftests)


def evaluate(graph, failing=(), tests=None):
    """graph: {file: [(relation, reference)]}; failing: comparisons (relation, file, reference) that differ."""
    nodes = {path: {"path": path, "refs": [{"rel": rel, "ref": ref, "fuzzy": None} for rel, ref in refs]}
             for path, refs in graph.items()}
    index, status = {}, {}
    for path, refs in graph.items():
        for rel, ref in refs:
            index[(rel, path, ref)] = len(index)
            status[index[(rel, path, ref)]] = ("FAIL" if (rel, path, ref) in failing else "PASS", "")
    return run_reftests.evaluate(tests if tests is not None else sorted(graph), nodes, index, status)


class ChainTest(unittest.TestCase):
    def test_single_match(self):
        self.assertEqual(evaluate({"t": [("match", "r")], "r": []}, tests=["t"]), {"t": "PASS"})
        self.assertEqual(evaluate({"t": [("match", "r")], "r": []}, [("match", "t", "r")], tests=["t"]), {"t": "FAIL"})

    def test_one_equal_match_is_enough(self):
        graph = {"t": [("match", "a"), ("match", "b")], "a": [], "b": []}
        self.assertEqual(evaluate(graph, [("match", "t", "a")], tests=["t"]), {"t": "PASS"})
        self.assertEqual(evaluate(graph, [("match", "t", "a"), ("match", "t", "b")], tests=["t"]), {"t": "FAIL"})

    def test_every_mismatch_must_differ(self):
        graph = {"t": [("match", "a"), ("mismatch", "b")], "a": [], "b": []}
        self.assertEqual(evaluate(graph, tests=["t"]), {"t": "PASS"})
        self.assertEqual(evaluate(graph, [("mismatch", "t", "b")], tests=["t"]), {"t": "FAIL"})

    def test_chain_needs_every_link(self):
        graph = {"t": [("match", "a")], "a": [("match", "b")], "b": []}
        self.assertEqual(evaluate(graph, tests=["t"]), {"t": "PASS"})
        self.assertEqual(evaluate(graph, [("match", "a", "b")], tests=["t"]), {"t": "FAIL"})

    def test_status_of_an_unusable_comparison_is_kept(self):
        nodes = {"t": {"path": "t", "refs": [{"rel": "match", "ref": "r", "fuzzy": None}]}, "r": {"path": "r", "refs": []}}
        got = run_reftests.evaluate(["t"], nodes, {("match", "t", "r"): 0}, {0: ("TIMEOUT", "")})
        self.assertEqual(got, {"t": "TIMEOUT"})


class CycleTest(unittest.TestCase):
    """The shape of css/CSS2/text/text-indent-115*.xht: the reference's reference points back."""

    def test_two_files_pointing_at_each_other_pass_when_equal(self):
        graph = {"a": [("match", "b")], "b": [("match", "a")]}
        self.assertEqual(evaluate(graph), {"a": "PASS", "b": "PASS"})

    def test_test_with_a_looping_reference_chain(self):
        graph = {"t": [("match", "a")], "a": [("match", "b")], "b": [("match", "a")]}
        self.assertEqual(evaluate(graph), {"t": "PASS", "a": "PASS", "b": "PASS"})

    def test_longer_loop_and_a_loop_through_the_test(self):
        graph = {"t": [("match", "a")], "a": [("match", "b")], "b": [("match", "c")], "c": [("match", "t")]}
        self.assertEqual(set(evaluate(graph).values()), {"PASS"})

    def test_a_file_that_matches_itself(self):
        self.assertEqual(evaluate({"a": [("match", "a")]}), {"a": "PASS"})

    def test_a_differing_comparison_in_the_loop_fails_it(self):
        graph = {"t": [("match", "a")], "a": [("match", "b")], "b": [("match", "a")]}
        for failing in ("t:a", "a:b", "b:a"):
            x, y = failing.split(":")
            got = evaluate(graph, [("match", x, y)], tests=["t"])
            self.assertEqual(got, {"t": "FAIL"}, failing)

    def test_a_failing_mismatch_in_the_loop_fails_the_test(self):
        graph = {"t": [("match", "a")], "a": [("match", "b")], "b": [("match", "a"), ("mismatch", "x")], "x": []}
        self.assertEqual(evaluate(graph, tests=["t"]), {"t": "PASS"})
        self.assertEqual(evaluate(graph, [("mismatch", "b", "x")], tests=["t"]), {"t": "FAIL"})

    def test_a_failing_mismatch_of_the_file_that_closes_the_loop(self):
        # a closes the loop at t. t's own mismatch is checked where the chain started, and it fails there.
        graph = {"t": [("match", "a"), ("mismatch", "x")], "a": [("match", "t")], "x": []}
        got = evaluate(graph, [("mismatch", "t", "x")], tests=["t", "a"])
        self.assertEqual(got, {"t": "FAIL", "a": "FAIL"})

    def test_another_match_can_still_pass_when_the_loop_fails(self):
        graph = {"t": [("match", "a"), ("match", "ok")], "a": [("match", "t")], "ok": []}
        self.assertEqual(evaluate(graph, [("match", "a", "t")], tests=["t"]), {"t": "PASS"})

    def test_result_does_not_depend_on_the_order_the_tests_are_listed(self):
        # a and b loop; b has a mismatch that fails, so every file that reaches the loop through a match fails.
        graph = {"t": [("match", "a")], "a": [("match", "b")], "b": [("match", "a"), ("mismatch", "x")],
                 "u": [("match", "b")], "x": []}
        failing = [("mismatch", "b", "x")]
        names = ["t", "a", "b", "u"]
        for order in itertools.permutations(names):
            self.assertEqual(evaluate(graph, failing, tests=list(order)), {n: "FAIL" for n in names}, order)

    def test_passing_loop_gives_the_same_result_in_any_order(self):
        graph = {"t": [("match", "a")], "a": [("match", "b")], "b": [("match", "c")], "c": [("match", "b")], "u": [("match", "c")]}
        names = sorted(graph)
        for order in itertools.permutations(names):
            self.assertEqual(evaluate(graph, tests=list(order)), {n: "PASS" for n in names}, order)


if __name__ == "__main__":
    unittest.main(verbosity=2)
