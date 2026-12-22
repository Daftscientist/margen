#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Run WPT reftests through margen_reftest and write pass lists.

Contract (docs/PHASE1-GOAL.md): viewport 800x600, device pixel ratio 1, scripting off, exact RGBA
comparison unless the test declares <meta name=fuzzy>, rel=match / rel=mismatch chains. Semantics used:
a test passes when at least one rel=match reference is satisfied (the comparison holds and, if that
reference has references of its own, they hold too) and every rel=mismatch reference is satisfied.

A worker crash or hang marks only the comparison that was running (CRASH / TIMEOUT) and the run resumes
after it. Outputs go to build/reftests/runs/<name>/:
  edges.tsv    id, relation, test, reference, status, detail
  results.tsv  test, status        (PASS FAIL ERROR CRASH TIMEOUT)
  pass.txt     sorted passing tests

Usage: run-reftests.py --tier quick|full [--workers 2] [--repeat 1] [--limit N] [--name NAME]
"""
import argparse
import collections
import json
import os
import select
import shutil
import subprocess
import sys
import threading
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
WPT = os.path.join(ROOT, "third_party", "wpt")
# BUILD_DIR (absolute, or relative to the project root) selects the build tree; default build/htmlcss.
BUILD_DIR = os.path.join(ROOT, os.environ.get("BUILD_DIR") or os.path.join("build", "htmlcss"))
BIN = os.path.join(BUILD_DIR, "bin", "margen_reftest")
CHUNK = 250
EDGE_TIMEOUT = 40.0
NO_LOOP = float("inf")  # evaluate(): a pass that closed no loop


def load_nodes():
    nodes = {}
    with open(os.path.join(ROOT, "build", "reftests", "manifest.jsonl")) as f:
        for line in f:
            node = json.loads(line)
            nodes[node["path"]] = node
    return nodes


def select_tests(tier):
    path = os.path.join(ROOT, "tests", "reftests", "quick.txt") if tier == "quick" \
        else os.path.join(ROOT, "build", "reftests", "selected.txt")
    with open(path) as f:
        return [line.strip() for line in f if line.strip()]


def collect_edges(tests, nodes):
    """Unique comparisons needed for the tests: (relation, a, b, fuzzy) -> id."""
    edges, index = [], {}
    stack = list(tests)
    seen = set()
    while stack:
        path = stack.pop()
        if path in seen:
            continue
        seen.add(path)
        for ref in nodes[path]["refs"]:
            key = (ref["rel"], path, ref["ref"])
            if key not in index:
                index[key] = len(edges)
                fuzzy = ref["fuzzy"]
                edges.append({"id": len(edges), "rel": ref["rel"], "a": path, "b": ref["ref"],
                              "fuzzy": ",".join(map(str, fuzzy)) if fuzzy else "-"})
            stack.append(ref["ref"])
    return edges, index


def worker_env(out_dir):
    conf = os.path.join(out_dir, "fonts.conf")
    cache = os.path.join(ROOT, "build", "reftests", "fc-cache")
    os.makedirs(cache, exist_ok=True)
    # Install only Ahem.ttf on top of the system fonts, as the tests assume. WPT's whole fonts/ directory also
    # holds AHEM_serif.TTF and similar files that make Ahem the default serif and sans-serif font, which turns
    # every default-font page into solid blocks and hides shaping and glyph-painting regressions.
    ahem_dir = os.path.join(ROOT, "build", "reftests", "fonts")
    os.makedirs(ahem_dir, exist_ok=True)
    shutil.copyfile(os.path.join(WPT, "fonts", "Ahem.ttf"), os.path.join(ahem_dir, "Ahem.ttf"))
    # The CSS Fonts tests ("CSSTest Verify", "CSSTest Fallback" ...) assume the CSSTest fonts are installed
    # ("Test fonts must be installed for this test"). Their family names are unique, so they cannot take over
    # a generic family the way the ahem-extra/AHEM_*.TTF files do.
    shutil.copytree(os.path.join(WPT, "fonts", "CSSTest"), os.path.join(ahem_dir, "CSSTest"), dirs_exist_ok=True)
    # CSS2 font-family tests need "White Space", "Ahem!", "SmallCaps" and friends (AHEM_<family>.TTF). The five
    # files named after a CSS generic family (serif, sans-serif, monospace, cursive, fantasy) stay out: they
    # would make Ahem the generic again.
    extra = os.path.join(ahem_dir, "ahem-extra")
    os.makedirs(extra, exist_ok=True)
    for name in os.listdir(os.path.join(WPT, "fonts", "ahem-extra")):
        if name.lower() not in ("ahem_serif.ttf", "ahem_sans-serif.ttf", "ahem_monospace.ttf", "ahem_cursive.ttf", "ahem_fantasy.ttf"):
            shutil.copyfile(os.path.join(WPT, "fonts", "ahem-extra", name), os.path.join(extra, name))
    with open(conf, "w") as f:
        f.write('<?xml version="1.0"?>\n<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">\n<fontconfig>\n'
                '  <include ignore_missing="yes">/etc/fonts/fonts.conf</include>\n'
                "  <dir>%s</dir>\n  <cachedir>%s</cachedir>\n</fontconfig>\n"
                % (ahem_dir, cache))
    env = dict(os.environ)
    env.update({"FONTCONFIG_FILE": conf, "GSETTINGS_BACKEND": "memory", "LC_ALL": "C.UTF-8"})
    return env


# Pages with a known appearance. Two blank pages compare equal, so a broken render path would pass
# every test; the run aborts if any canary renders unexpectedly.
CANARIES = [
    ("css/reference/ref-filled-green-100px-square.xht", False),
    ("css/reference/ref-filled-green-100px-square-only.html", False),
    ("css/reference/blank.html", True),
    ("css/CSS2/abspos/abspos-containing-block-initial-004a.xht", False),
]


def check_canaries(env):
    payload = "".join("probe\tc%d\t%s\n" % (i, path) for i, (path, _) in enumerate(CANARIES))
    proc = subprocess.run([BIN, "--root", WPT, "--size", "800x600"], input=payload.encode(),
                          stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=env, timeout=120)
    seen = {}
    for line in proc.stdout.decode(errors="replace").splitlines():
        fields = line.split("\t", 2)
        if len(fields) == 3 and fields[1] == "PROBE":
            kv = dict(item.split("=", 1) for item in fields[2].split())
            seen[fields[0]] = (kv["uniform"] == "1", int(kv["nonwhite"]))
    for i, (path, expect_blank) in enumerate(CANARIES):
        got = seen.get("c%d" % i)
        ok = got is not None and (got[0] if expect_blank else (not got[0] and got[1] > 5000))
        print("canary %-62s %s" % (path, "ok" if ok else "FAILED %r" % (got,)))
        if not ok:
            sys.exit("canary failed: refusing to run reftests against a broken render path")


def run_chunk(chunk, env, stderr_log):
    """Run one worker over a list of edges; returns {edge id: (status, detail)}."""
    results = {}
    remaining = list(chunk)
    while remaining:
        proc = subprocess.Popen([BIN, "--root", WPT, "--size", "800x600"], stdin=subprocess.PIPE,
                                stdout=subprocess.PIPE, stderr=stderr_log, env=env)
        payload = "".join("%d\t%s\t%s\t%s\t%s\n" % (e["id"], e["rel"], e["a"], e["b"], e["fuzzy"]) for e in remaining)

        def feed():
            try:
                proc.stdin.write(payload.encode())
                proc.stdin.close()
            except (BrokenPipeError, OSError):
                pass
        threading.Thread(target=feed, daemon=True).start()

        done, buffer, timed_out = 0, b"", False
        fd = proc.stdout.fileno()
        while True:
            ready, _, _ = select.select([fd], [], [], EDGE_TIMEOUT)
            if not ready:
                timed_out = True
                proc.kill()
                break
            data = os.read(fd, 65536)
            if not data:
                break
            buffer += data
            while b"\n" in buffer:
                line, buffer = buffer.split(b"\n", 1)
                fields = line.decode(errors="replace").split("\t", 2)
                if len(fields) >= 2 and fields[0].isdigit():
                    results[int(fields[0])] = (fields[1], fields[2] if len(fields) > 2 else "")
                    done += 1
        proc.wait()
        if done >= len(remaining):
            break
        culprit = remaining[done]
        results[culprit["id"]] = ("TIMEOUT" if timed_out else "CRASH", "exit=%s" % proc.returncode)
        remaining = remaining[done + 1:]
    return results


def evaluate(tests, nodes, edge_index, edge_status):
    """Result of every test from the status of its comparisons: {test: PASS | FAIL | ERROR | CRASH | TIMEOUT}.

    A test passes when every rel=mismatch reference differs and at least one rel=match reference is equal and,
    if that reference has references of its own, they hold too (a chain).

    A chain may loop back to a file already on it: the reference of a test names a sibling as its own match, and
    the sibling names the first one back (css/CSS2/text/text-indent-115*.xht). Reaching a file again closes the
    chain. The comparison that led back to it was already made, and the file's own conditions are checked where
    the chain first reached it, so the loop passes exactly when every comparison in it passes. A mismatch that
    fails inside a loop still fails the test."""
    def edge_ok(rel, a, b):
        return edge_status.get(edge_index[(rel, a, b)], ("MISSING", ""))[0] == "PASS"

    # Only final results are kept. A failure is final. A pass is final unless it relied on closing a loop at a
    # file that is still being checked further up the chain: that file may yet fail, and then the pass is wrong.
    memo = {}
    on_chain = {}  # file being checked -> its depth in the chain

    def passes(path, depth):
        """(ok, shallowest): shallowest is the smallest chain depth of a file where a pass closed a loop (NO_LOOP if none)."""
        if path in memo:
            return memo[path], NO_LOOP
        if path in on_chain:
            return True, on_chain[path]
        on_chain[path] = depth
        refs = nodes[path]["refs"]
        matches = [r for r in refs if r["rel"] == "match"]
        mismatches = [r for r in refs if r["rel"] == "mismatch"]
        ok = all(edge_ok("mismatch", path, r["ref"]) for r in mismatches)
        shallowest = NO_LOOP
        if ok and matches:
            ok = False
            for r in matches:
                if not edge_ok("match", path, r["ref"]):
                    continue
                if not nodes[r["ref"]]["refs"]:
                    ok = True
                    break
                sub_ok, sub_shallowest = passes(r["ref"], depth + 1)
                if sub_ok:
                    ok, shallowest = True, sub_shallowest
                    break
        del on_chain[path]
        if not ok or shallowest >= depth:
            memo[path] = ok
        return ok, shallowest

    results = {}
    for path in tests:
        if passes(path, 0)[0]:
            results[path] = "PASS"
            continue
        statuses = [edge_status.get(edge_index[(r["rel"], path, r["ref"])], ("MISSING", ""))[0] for r in nodes[path]["refs"]]
        bad = [s for s in statuses if s in ("CRASH", "TIMEOUT", "ERROR")]
        results[path] = bad[0] if bad else "FAIL"
    return results


def run_once(tests, nodes, workers, out_dir, label):
    os.makedirs(out_dir, exist_ok=True)
    edges, index = collect_edges(tests, nodes)
    env = worker_env(out_dir)
    chunks = [edges[i:i + CHUNK] for i in range(0, len(edges), CHUNK)]
    edge_status, lock, finished = {}, threading.Lock(), [0]
    start = time.time()
    stderr_log = open(os.path.join(out_dir, "worker-stderr.log"), "ab")

    def work(my_chunks):
        for chunk in my_chunks:
            part = run_chunk(chunk, env, stderr_log)
            with lock:
                edge_status.update(part)
                finished[0] += len(chunk)
                if finished[0] % 1000 < len(chunk):
                    print("[%s] %d/%d comparisons, %.0fs" % (label, finished[0], len(edges), time.time() - start), flush=True)

    threads = [threading.Thread(target=work, args=(chunks[i::workers],)) for i in range(workers)]
    for t in threads:
        t.start()
    for t in threads:
        t.join()

    results = evaluate(tests, nodes, index, edge_status)
    with open(os.path.join(out_dir, "edges.tsv"), "w") as f:
        for e in edges:
            status, detail = edge_status.get(e["id"], ("MISSING", ""))
            f.write("%d\t%s\t%s\t%s\t%s\t%s\n" % (e["id"], e["rel"], e["a"], e["b"], status, detail))
    with open(os.path.join(out_dir, "results.tsv"), "w") as f:
        for path in sorted(results):
            f.write("%s\t%s\n" % (path, results[path]))
    passing = sorted(p for p, s in results.items() if s == "PASS")
    with open(os.path.join(out_dir, "pass.txt"), "w") as f:
        f.write("\n".join(passing) + "\n")
    # Passes where every comparison was blank-versus-blank (legitimate for tests that expect nothing,
    # but a large number would point at a broken render path).
    blank = []
    for path in passing:
        details = [edge_status[index[(r["rel"], path, r["ref"])]][1] for r in nodes[path]["refs"]
                   if index[(r["rel"], path, r["ref"])] in edge_status]
        if details and all("blank=1" in d for d in details):
            blank.append(path)
    with open(os.path.join(out_dir, "blank-pass.txt"), "w") as f:
        f.write("\n".join(sorted(blank)) + "\n")
    print("[%s] passes that are blank-versus-blank: %d of %d" % (label, len(blank), len(passing)), flush=True)
    return results, time.time() - start


def summarize(results, seconds, label):
    counts = collections.Counter(results.values())
    print("%s: %d tests in %.0fs: %s" % (label, len(results), seconds, ", ".join("%s=%d" % kv for kv in sorted(counts.items()))))
    by_dir = collections.defaultdict(collections.Counter)
    for path, status in results.items():
        by_dir["/".join(path.split("/")[:2])][status] += 1
    for d, c in sorted(by_dir.items(), key=lambda kv: -sum(kv[1].values()))[:14]:
        print("  %-28s %5d tests, %5.1f%% pass" % (d, sum(c.values()), 100.0 * c["PASS"] / sum(c.values())))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tier", choices=["quick", "full"], required=True)
    ap.add_argument("--workers", type=int, default=2)
    ap.add_argument("--repeat", type=int, default=1)
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--tests", default=None, help="file with one test id per line (overrides --tier's list)")
    ap.add_argument("--name", default=None)
    args = ap.parse_args()

    if not os.path.exists(BIN):
        sys.exit("missing %s: build margen_reftest first (scripts/build.sh margen_reftest)" % BIN)
    nodes = load_nodes()
    tests = select_tests(args.tier)
    if args.tests:
        with open(args.tests) as f:
            tests = [line.strip() for line in f if line.strip()]
    if args.limit:
        tests = tests[:args.limit]
    name = args.name or time.strftime("%Y%m%d-%H%M%S")
    base = os.path.join(ROOT, "build", "reftests", "runs", "%s-%s" % (args.tier, name))

    os.makedirs(os.path.dirname(base), exist_ok=True)
    check_canaries(worker_env(os.path.dirname(base)))

    runs = []
    for i in range(args.repeat):
        label = "run %d/%d" % (i + 1, args.repeat)
        results, seconds = run_once(tests, nodes, args.workers, "%s-%d" % (base, i + 1) if args.repeat > 1 else base, label)
        summarize(results, seconds, label)
        runs.append(results)

    if args.repeat > 1:
        stable = [t for t in tests if all(r[t] == "PASS" for r in runs)]
        unstable = [t for t in tests if len({r[t] for r in runs}) > 1]
        with open(base + "-stable-pass.txt", "w") as f:
            f.write("\n".join(sorted(stable)) + "\n")
        with open(base + "-unstable.txt", "w") as f:
            f.write("\n".join(sorted(unstable)) + "\n")
        print("determinism: %d tests, passing in all %d runs: %d, differing between runs: %d"
              % (len(tests), args.repeat, len(stable), len(unstable)))
        print("wrote %s-stable-pass.txt and %s-unstable.txt" % (base, base))


if __name__ == "__main__":
    main()
