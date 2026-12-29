#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Build the reftest manifest from the pinned WPT checkout.

Finds every reftest (a file with <link rel=match|mismatch>), resolves its reference graph, and applies
the mechanical exclusion rules from docs/PHASE1-GOAL.md, and the tests listed in tests/reftests/needs-script.tsv
(pages that only reach their final state when an inline event handler runs; see docs/TESTING.md). Rules look only
at file text and names, never at results. Output is deterministic for a given WPT revision.

Writes:
  tests/reftests/excluded.tsv          test <TAB> reason   (committed)
  tests/reftests/quick.txt             fixed sample of selected tests (committed); kept as it is when it exists,
                                       minus the tests that are no longer selected (--resample-quick draws it anew)
  build/reftests/manifest.jsonl        one node per line: {"path", "refs":[{"rel","ref","fuzzy"}]} (generated)
  build/reftests/selected.txt          selected test paths, sorted (generated)

Usage: scripts/reftest-manifest.py [--quick-size 600] [--resample-quick]
"""
import argparse
import json
import os
import re
import sys
from collections import Counter

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
WPT = os.path.join(ROOT, "third_party", "wpt")
# The CSS modules of the full reftest tier, by name: the checkout has more of css/ (scripts/fetch-wpt.sh fetches every directory in
# the scope of the web-platform-tests subset, for its script tests), and a directory joins the reftests by being added here.
CSS_DIRS = """CSS2 compositing css-align css-animations css-backgrounds css-borders css-box css-cascade css-color css-conditional
css-contain css-content css-counter-styles css-display css-flexbox css-fonts css-grid css-images css-lists css-logical css-masking
css-multicol css-overflow css-position css-pseudo css-shapes css-sizing css-tables css-text css-transforms css-transitions css-ui
css-values css-variables css-writing-modes cssom filter-effects mediaqueries selectors""".split()
SCAN_DIRS = ["css/" + d for d in CSS_DIRS] + ["html/rendering", "svg", "web-animations"]
EXTS = (".html", ".htm", ".xht", ".xhtml", ".svg")
SKIP_DIRS = {"support", "resources", "reference", "references", "tools", "work-in-progress", "tests-support"}
SKIP_NAME = re.compile(r"(-|_)(ref|notref|manual)\d*\.[a-z]+$|^ref-", re.I)

LINK_TAG = re.compile(r"<(?:\w+:)?link\b[^>]*>", re.I)
ATTR = re.compile(r"""([\w:-]+)\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s>"']+))""")
# The attribute value of name may be unquoted (<meta name=fuzzy content="0-5;0-150">, as in the image-orientation tests), and in SVG
# the element has a prefix (<html:meta>, <h:meta>).
META_FUZZY = re.compile(r"""<(?:\w+:)?meta\b[^>]*name\s*=\s*["']?fuzzy\b["']?[^>]*content\s*=\s*["']([^"']+)["']""", re.I)
META_FUZZY_REV = re.compile(r"""<(?:\w+:)?meta\b[^>]*content\s*=\s*["']([^"']+)["'][^>]*name\s*=\s*["']?fuzzy\b["']?""", re.I)

# Mechanical exclusion rules, evaluated on the test and on every file in its reference closure.
TAG = lambda names: re.compile(r"<(?:\w+:)?(?:%s)\b" % names, re.I)
RULES = [
    ("script", re.compile(r"<(?:\w+:)?script\b", re.I)),
    ("reftest-wait", re.compile(r"reftest-wait", re.I)),
    ("testharness", re.compile(r"testharness", re.I)),
    ("iframe", TAG("iframe")),
    ("object", TAG("object")),
    ("embed", TAG("embed")),
    ("video", TAG("video")),
    ("audio", TAG("audio")),
    ("canvas", TAG("canvas")),
    ("remote-url", re.compile(
        r"""url\(\s*["']?https?://"""
        r"""|<(?:\w+:)?(?:img|source|image|use|feImage|input|link\b[^>]*rel\s*=\s*["']?stylesheet)\b[^>]*\b(?:src|href|xlink:href)\s*=\s*["']?https?://""",
        re.I)),
]


def load_needs_script():
    """{test: what its handler does} from tests/reftests/needs-script.tsv (test <TAB> note; # starts a comment)."""
    listed = {}
    with open(os.path.join(ROOT, "tests", "reftests", "needs-script.tsv")) as f:
        for line in f:
            if line.strip() and not line.startswith("#"):
                test, _, note = line.rstrip("\n").partition("\t")
                listed[test] = note
    return listed


def parse_fuzzy(value):
    """'maxDifference=0-2;totalPixels=0-100' -> [maxMin, maxMax, totMin, totMax].
    A single number N is read as the range 0-N (WPT: a bare value is the allowed maximum).
    The WPT shorthand without names ('0-5;0-150') is positional: maxDifference first, totalPixels second (KI-3:
    eight image-orientation tests carry it, and ignoring it made the harness demand an exact match)."""
    out = {}
    positional = ["maxDifference", "totalPixels"]
    for index, part in enumerate(value.split(";")):
        if not part.strip():
            continue
        if "=" in part:
            key, rng = part.split("=", 1)
            key = key.strip().split(":")[-1]
        elif index < len(positional):
            key, rng = positional[index], part
        else:
            return None
        if "-" in rng:
            lo, hi = rng.split("-", 1)
        else:
            lo, hi = "0", rng
        try:
            out[key] = (int(lo), int(hi))
        except ValueError:
            return None
    if "maxDifference" not in out or "totalPixels" not in out:
        return None
    return [out["maxDifference"][0], out["maxDifference"][1], out["totalPixels"][0], out["totalPixels"][1]]


def read(path):
    try:
        with open(path, "rb") as f:
            return f.read().decode("utf-8", errors="ignore")
    except OSError:
        return None


def resolve(test_rel, href):
    href = href.split("#")[0].split("?")[0]
    if re.match(r"^[a-z][a-z0-9+.-]*:", href, re.I):
        return None
    if href.startswith("/"):
        rel = href.lstrip("/")
    else:
        rel = os.path.normpath(os.path.join(os.path.dirname(test_rel), href))
    return rel.replace(os.sep, "/")


def parse_node(rel, text):
    refs = []
    fuzzy_all = None
    fuzzy_by_ref = {}
    for m in list(META_FUZZY.finditer(text)) + list(META_FUZZY_REV.finditer(text)):
        content = m.group(1).strip()
        if ":" in content.split(";")[0].split("=")[0]:
            ref_name, spec = content.split(":", 1)
            f = parse_fuzzy(spec)
            if f:
                fuzzy_by_ref[ref_name.strip()] = f
        else:
            fuzzy_all = parse_fuzzy(content)
    for tag in LINK_TAG.findall(text):
        attrs = {k.lower(): (a or b or c) for k, a, b, c in ATTR.findall(tag)}
        relation = attrs.get("rel", "").lower()
        if relation not in ("match", "mismatch") or "href" not in attrs:
            continue
        target = resolve(rel, attrs["href"])
        if target is None:
            refs.append({"rel": relation, "ref": None, "fuzzy": None, "href": attrs["href"]})
            continue
        fz = fuzzy_by_ref.get(attrs["href"]) or fuzzy_by_ref.get(os.path.basename(attrs["href"])) or fuzzy_all
        refs.append({"rel": relation, "ref": target, "fuzzy": fz})
    return refs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--quick-size", type=int, default=600)
    ap.add_argument("--resample-quick", action="store_true",
                    help="draw tests/reftests/quick.txt anew (every Nth selected test) instead of keeping it")
    args = ap.parse_args()

    if not os.path.isdir(WPT):
        sys.exit("third_party/wpt missing: run scripts/fetch-wpt.sh")

    texts = {}
    nodes = {}

    def load(rel):
        if rel in nodes:
            return nodes[rel]
        text = read(os.path.join(WPT, rel))
        if text is None:
            nodes[rel] = None
            return None
        texts[rel] = text
        nodes[rel] = {"path": rel, "refs": parse_node(rel, text)}
        return nodes[rel]

    candidates = []
    for scan in SCAN_DIRS:
        base = os.path.join(WPT, scan)
        for dirpath, dirnames, filenames in os.walk(base):
            dirnames[:] = sorted(d for d in dirnames if d not in SKIP_DIRS)
            for name in sorted(filenames):
                if not name.lower().endswith(EXTS) or SKIP_NAME.search(name):
                    continue
                rel = os.path.relpath(os.path.join(dirpath, name), WPT).replace(os.sep, "/")
                candidates.append(rel)

    tests = []
    for rel in sorted(candidates):
        node = load(rel)
        if node and node["refs"]:
            tests.append(rel)

    def closure(rel):
        seen, order, stack = set(), [], [rel]
        while stack:
            cur = stack.pop()
            if cur in seen:
                continue
            seen.add(cur)
            order.append(cur)
            node = load(cur)
            if node:
                stack.extend(r["ref"] for r in node["refs"] if r["ref"])
        return order

    needs_script = load_needs_script()
    unknown = sorted(set(needs_script) - set(tests))
    if unknown:
        sys.exit("tests/reftests/needs-script.tsv lists files that are not reftests of this WPT revision: " + ", ".join(unknown))

    excluded, selected = [], []
    for rel in tests:
        reason = None
        if re.search(r"-print\.[a-z]+$", rel):
            reason = "print"
        files = closure(rel)
        if not reason:
            for f in files:
                node = load(f)
                if node is None:
                    reason = "missing-ref:" + f
                    break
                if any(r["ref"] is None for r in node["refs"]):
                    reason = "remote-ref"
                    break
        if not reason:
            for f in files:
                for name, rx in RULES:
                    if rx.search(texts[f]):
                        reason = name if f == rel else "ref:" + name
                        break
                if reason:
                    break
        if not reason and rel in needs_script:
            reason = "needs-script"
        (excluded if reason else selected).append((rel, reason))

    os.makedirs(os.path.join(ROOT, "build", "reftests"), exist_ok=True)
    os.makedirs(os.path.join(ROOT, "tests", "reftests"), exist_ok=True)

    with open(os.path.join(ROOT, "tests", "reftests", "excluded.tsv"), "w") as f:
        for rel, reason in excluded:
            f.write("%s\t%s\n" % (rel, reason))

    sel_paths = [rel for rel, _ in selected]
    with open(os.path.join(ROOT, "build", "reftests", "selected.txt"), "w") as f:
        f.write("\n".join(sel_paths) + "\n")

    needed = set()
    for rel in sel_paths:
        needed.update(closure(rel))
    with open(os.path.join(ROOT, "build", "reftests", "manifest.jsonl"), "w") as f:
        for rel in sorted(needed):
            f.write(json.dumps(nodes[rel], sort_keys=True) + "\n")

    quick_path = os.path.join(ROOT, "tests", "reftests", "quick.txt")
    step = max(1, -(-len(sel_paths) // args.quick_size))
    if os.path.exists(quick_path) and not args.resample_quick:
        # The quick sample is fixed (docs/PHASE1-GOAL.md): a rule that excludes a test must not move every
        # later sample point, so keep the earlier sample and drop only what is no longer selected.
        selected_set = set(sel_paths)
        with open(quick_path) as f:
            quick = [line.strip() for line in f if line.strip() in selected_set]
        step = None
    else:
        quick = sel_paths[::step]
    with open(quick_path, "w") as f:
        f.write("\n".join(quick) + "\n")

    by_dir = Counter("/".join(p.split("/")[:2]) for p in sel_paths)
    print("reftests found: %d   selected: %d   excluded: %d   quick sample: %d (%s)"
          % (len(tests), len(sel_paths), len(excluded), len(quick),
             "kept from the committed list" if step is None else "every %dth" % step))
    print("excluded by reason:")
    for reason, n in Counter(r.split(":")[0] if r.startswith("ref:") is False else r for _, r in excluded).most_common():
        print("  %6d  %s" % (n, reason))
    print("selected by directory (top 12):")
    for d, n in by_dir.most_common(12):
        print("  %6d  %s" % (n, d))


if __name__ == "__main__":
    main()
