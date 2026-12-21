#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Carry WebKit's upstream changes, above all its security fixes, into Margen's crates.

Margen's engine code is WebKit's, split over the crates (`crates/*/native/`) and `webkit/`. A fix that WebKit
makes to one of those files does not reach Margen by itself, and the files no longer sit where WebKit keeps
them. This tool takes a range of WebKit commits, finds where each changed file lives in Margen, and either
reports whether the change applies there or applies it.

    scripts/upstream-sync.py --upstream ~/src/WebKit A..B               report on the whole range
    scripts/upstream-sync.py --upstream ~/src/WebKit A..B --by-commit    one report per commit
    scripts/upstream-sync.py --upstream ~/src/WebKit A..B --security-only --apply
                                                          apply the security fixes that apply cleanly
    scripts/upstream-sync.py --where Source/WebCore/css/CSSRule.h        which Margen file is this?
    scripts/upstream-sync.py --selftest                                  prove the tool on a small fixture

Where a file lives is read from the tree itself. Under `crates/*/native/Source/...` and `webkit/Source/...` a
file has the path it has in WebKit (`native/Source/WebCore/css/CSSRule.h` is WebKit's
`Source/WebCore/css/CSSRule.h`), except for files the crates moved to another directory: for those the crate's
`native/PROVENANCE.tsv` names the file's original WebKit path (`pristine_path`). Files that Margen added, and
generated files, have no WebKit original and are never touched. `scripts/check-one-owner.py` guarantees that
each file is in one place, so the mapping is unambiguous.

What is reported for a changed WebKit file:

    clean         the change applies as it is
    shifted       the change applies when the context lines are ignored (-C1): the code around it differs, so read it
    conflict      the change does not apply: Margen changed the same code. The patch is written to --out for a person
    not-present   Margen has no such file (the code was cut from the engine, or never imported): nothing to do
    new-upstream  WebKit added the file in this range and Margen has none: the report says which crate owns its directory
    renamed       WebKit renamed or moved the file: the content change is reported, the file stays where Margen has it
    binary        a binary file changed: not handled, replace it by hand

With --apply, `clean` and `shifted` changes are applied to the working tree (not committed), commit by commit, so a
later change sees the earlier ones. The `conflict` patches are not applied; --reject applies their parts that fit
and leaves `.rej` files. Commit the result yourself after building and testing the crates concerned.

A commit counts as a security fix when its message names a CVE, a sanitizer finding or a memory-safety bug class
(see SECURITY_PATTERNS). --security-only keeps those commits. It is a filter on wording, not a verdict: read
what it selects, and also read the commits it does not.

Exit status: 0 after a report or a successful --apply; 1 with --strict when any change conflicts or is shifted;
2 for a usage error.
"""

import argparse
import csv
import json
import os
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

# Words in a commit message that mark a security fix. Matched case-insensitively on the whole message.
SECURITY_PATTERNS = [
    r"\bCVE-\d{4}-\d+",
    r"\bsecurity\b",
    r"\bvulnerab",
    r"\buse[- ]after[- ]free\b",
    r"\bUAF\b",
    r"\bheap[- ](?:buffer[- ])?overflow\b",
    r"\bstack[- ](?:buffer[- ])?overflow\b",
    r"\bbuffer overflow\b",
    r"\bout[- ]of[- ]bounds\b",
    r"\bOOB\b",
    r"\binteger (?:overflow|underflow)\b",
    r"\btype confusion\b",
    r"\bnull (?:pointer )?dereference\b",
    r"\bdouble[- ]free\b",
    r"\buninitialized\b",
    r"\bASan\b|\bAddressSanitizer\b|\bUBSan\b|\bMSan\b",
    r"\boss-fuzz\b|\bclusterfuzz\b|\bfuzzer\b|\bfuzzing\b",
    r"\bcrash(?:es)? (?:in|when|on|with|if)\b",
    r"\bRELEASE_ASSERT\b",
    r"\bsandbox escape\b",
]
SECURITY_RE = re.compile("|".join(SECURITY_PATTERNS), re.IGNORECASE)

# Statuses in PROVENANCE.tsv whose files have no WebKit original.
NO_UPSTREAM_STATUSES = {"added", "new", "margen", "generated"}
# Statuses whose WebKit original is at `pristine_path`, not at the file's own path.
MOVED_STATUSES = {"moved", "moved-modified"}


def git(args, cwd, check=True, input_text=None):
    """Run git and return its stdout as text (bytes decoded as UTF-8, undecodable bytes replaced)."""
    result = subprocess.run(["git", *args], cwd=cwd, capture_output=True, input=input_text.encode() if input_text else None)
    if check and result.returncode != 0:
        raise RuntimeError(f"git {' '.join(args)} failed in {cwd}: {result.stderr.decode(errors='replace').strip()}")
    return result.stdout.decode(errors="replace") if check else result


# ---------------------------------------------------------------------------------------------------------------
# Mapping WebKit paths to Margen paths
# ---------------------------------------------------------------------------------------------------------------

@dataclass
class Local:
    """A file of this repository that has a WebKit original."""
    path: str            # repository-relative path of the file in Margen
    owner: str           # the crate directory (crates/cssparse) or "webkit" for unclaimed code
    modified: bool       # PROVENANCE says Margen had already changed it when the crates became the source


def read_provenance(repo: Path):
    """Rows of every crate's native/PROVENANCE.tsv: {repo-relative path of the file: (status, pristine_path or None)}."""
    rows = {}
    for tsv in sorted(repo.glob("crates/**/native/PROVENANCE.tsv")):
        crate_dir = tsv.parent.parent.relative_to(repo).as_posix()
        with open(tsv, encoding="utf-8", newline="") as handle:
            reader = csv.reader(handle, delimiter="\t", quoting=csv.QUOTE_NONE)
            header = next(reader, None)
            if not header or header[0] != "file":
                continue
            for row in reader:
                if len(row) < 4:
                    continue
                file, _moved_from, status, pristine = row[0], row[1], row[2], row[3]
                rows[f"{crate_dir}/{file}"] = (status, None if pristine in ("", "-") else pristine)
    return rows


def strip_webkit_prefix(path: str) -> str:
    return path[len("webkit/"):] if path.startswith("webkit/") else path


def owner_of(path: str) -> str:
    """`crates/cssparse/native/Source/...` -> `crates/cssparse`; `webkit/...` -> `webkit`."""
    if path.startswith("webkit/"):
        return "webkit"
    return path.split("/native/", 1)[0] if "/native/" in path else path.split("/", 1)[0]


def build_map(repo: Path):
    """{WebKit path: [Local, ...]} for every file of the repository that has a WebKit original."""
    provenance = read_provenance(repo)
    tracked = git(["ls-files", "-z", "--", "crates", "webkit"], repo).split("\0")
    mapping = {}
    for path in tracked:
        if not path:
            continue
        if path.startswith("webkit/"):
            upstream = strip_webkit_prefix(path)
            status = None
        elif "/native/Source/" in path:
            upstream = "Source/" + path.split("/native/Source/", 1)[1]
            status, pristine = provenance.get(path, (None, None))
            if status in NO_UPSTREAM_STATUSES:
                continue
            if status in MOVED_STATUSES and pristine:
                upstream = strip_webkit_prefix(pristine)
        else:
            continue  # generated files, config, sources.txt, Rust: not WebKit's
        mapping.setdefault(upstream, []).append(Local(path, owner_of(path), status in ("modified", "moved-modified")))
    return mapping


def directory_owner(mapping, upstream_path: str):
    """The crate that holds most files of the nearest WebKit directory that Margen has files of (for new files)."""
    directory = os.path.dirname(upstream_path)
    while directory:
        votes = {}
        for known, locals_ in mapping.items():
            if os.path.dirname(known) == directory:
                for local in locals_:
                    votes[local.owner] = votes.get(local.owner, 0) + 1
        if votes:
            return max(votes, key=votes.get), directory
        directory = os.path.dirname(directory)
    return None, None


# ---------------------------------------------------------------------------------------------------------------
# Reading the WebKit side
# ---------------------------------------------------------------------------------------------------------------

@dataclass
class Change:
    status: str                  # A, M, D, R (WebKit's own status letters)
    path: str                    # path after the change (path before it for D)
    old_path: str = None         # for R
    patch: str = ""              # hunks only, filled in later


@dataclass
class Commit:
    sha: str
    subject: str
    body: str
    security: bool
    changes: list = field(default_factory=list)


def list_commits(upstream: Path, rev_range: str):
    out = git(["log", "--reverse", "--no-merges", "--format=%H%x00%s%x00%b%x01", rev_range], upstream)
    commits = []
    for record in out.split("\x01"):
        record = record.strip("\n")
        if not record:
            continue
        sha, subject, body = (record.split("\x00") + ["", ""])[:3]
        if subject.startswith("Cherry-pick"):
            # WebKit's stable branches cherry-pick with a message that names only the original commit: the title is the next line.
            title = next((line.strip() for line in body.splitlines() if line.strip() and not line.startswith("Cherry-pick")), "")
            subject = f"{title} ({subject.split(' (')[0]})" if title else subject
        commits.append(Commit(sha, subject, body, bool(SECURITY_RE.search(subject + "\n" + body))))
    return commits


def commit_changes(upstream: Path, base: str, head: str):
    """Changes between two WebKit revisions, with renames detected."""
    out = git(["diff", "--name-status", "-M", "-z", "--no-color", base, head], upstream)
    parts = out.split("\0")
    changes, i = [], 0
    while i < len(parts) and parts[i]:
        status = parts[i][0]
        if status == "R":
            changes.append(Change("R", parts[i + 2], old_path=parts[i + 1]))
            i += 3
        elif status == "C":
            changes.append(Change("A", parts[i + 2]))
            i += 3
        else:
            changes.append(Change(status if status in "ADM" else "M", parts[i + 1]))
            i += 2
    return changes


def content_hunks(upstream: Path, base: str, head: str, change: Change):
    """The hunks of the content change as a string without file headers, or None for a binary change or no change."""
    old_path = change.old_path or change.path
    result = git(["diff", "--no-color", "--text", "-U3", f"{base}:{old_path}", f"{head}:{change.path}"], upstream, check=False)
    text = result.stdout.decode(errors="replace")
    if "Binary files" in text:
        return None
    start = text.find("\n@@")
    return text[start + 1:] if start >= 0 else ""


# ---------------------------------------------------------------------------------------------------------------
# Applying to this repository
# ---------------------------------------------------------------------------------------------------------------

def make_patch(local_path: str, hunks: str) -> str:
    return f"diff --git a/{local_path} b/{local_path}\n--- a/{local_path}\n+++ b/{local_path}\n{hunks}"


def check_patch(repo: Path, patch: str):
    """'clean', 'shifted' or 'conflict' for applying `patch` to the working tree."""
    for flags, verdict in (([], "clean"), (["-C1"], "shifted")):
        result = subprocess.run(["git", "apply", "--check", "--recount", *flags, "-"], cwd=repo, input=patch.encode(), capture_output=True)
        if result.returncode == 0:
            return verdict
    return "conflict"


def apply_patch(repo: Path, patch: str, shifted: bool, reject: bool = False):
    flags = ["-C1"] if shifted else []
    if reject:
        flags.append("--reject")
    result = subprocess.run(["git", "apply", "--recount", *flags, "-"], cwd=repo, input=patch.encode(), capture_output=True)
    return result.returncode == 0


@dataclass
class Finding:
    commit: str
    subject: str
    security: bool
    upstream_path: str
    verdict: str
    local_path: str = None
    owner: str = None
    note: str = ""
    patch: str = ""
    applied: bool = False


def process_range(repo, upstream, base, head, commit, mapping, args, findings):
    """Examine (and with --apply apply) the changes between two WebKit revisions."""
    for change in commit_changes(upstream, base, head):
        path = change.old_path or change.path
        if args.only and args.only not in path and args.only not in change.path:
            continue
        sha, subject, security = (commit.sha, commit.subject, commit.security) if commit else (f"{base[:12]}..{head[:12]}", "(whole range)", False)
        locals_ = mapping.get(path)
        if change.status == "A":
            if mapping.get(change.path):
                locals_ = mapping[change.path]
            else:
                owner, directory = directory_owner(mapping, change.path)
                if owner is None:
                    # Nothing of Margen is in this part of WebKit's tree (tests, other ports): not a new file for Margen.
                    findings.append(Finding(sha, subject, security, change.path, "not-present", note="Margen has nothing in this directory"))
                else:
                    findings.append(Finding(sha, subject, security, change.path, "new-upstream", owner=owner,
                                            note=f"directory {directory} is held by {owner}"))
                continue
        if not locals_:
            findings.append(Finding(sha, subject, security, path, "not-present", note="Margen has no such file"))
            continue
        if change.status == "D":
            for local in locals_:
                findings.append(Finding(sha, subject, security, path, "deleted-upstream", local.path, local.owner,
                                        "WebKit deleted the file; Margen still has it: decide whether it goes too"))
            continue
        hunks = content_hunks(upstream, base, head, change)
        if hunks is None:
            for local in locals_:
                findings.append(Finding(sha, subject, security, path, "binary", local.path, local.owner, "binary file changed"))
            continue
        if hunks == "":
            if change.status == "R":  # renamed without a content change: nothing to apply, but Margen's file may need the same move
                for local in locals_:
                    findings.append(Finding(sha, subject, security, path, "renamed", local.path, local.owner, f"WebKit renamed it to {change.path}; no content change"))
            continue  # otherwise a mode change
        for local in locals_:
            patch = make_patch(local.path, hunks)
            verdict = check_patch(repo, patch)
            note = "Margen changed this file when the crates became the source" if local.modified and verdict != "clean" else ""
            if change.status == "R":
                note = f"WebKit renamed it from {change.old_path} to {change.path}" + (f"; {note}" if note else "")
            finding = Finding(sha, subject, security, path, verdict, local.path, local.owner, note, patch)
            if change.status == "R" and verdict == "clean":
                finding.verdict = "renamed"
            findings.append(finding)
            if args.apply and verdict in ("clean", "shifted"):
                finding.applied = apply_patch(repo, patch, verdict == "shifted")
            elif args.apply and args.reject and verdict == "conflict":
                finding.applied = apply_patch(repo, patch, False, reject=True)


def run(args) -> int:
    repo = Path(args.repo).resolve()
    upstream = Path(args.upstream).resolve()
    mapping = build_map(repo)
    if args.apply and git(["status", "--porcelain", "--untracked-files=no"], repo).strip() and not args.allow_dirty:
        print("upstream-sync: the working tree has uncommitted changes; commit or stash them first (or --allow-dirty)", file=sys.stderr)
        return 2
    base, _, head = args.range.partition("..")
    if not head:
        print("upstream-sync: the range must be BASE..HEAD, two WebKit revisions", file=sys.stderr)
        return 2
    base_sha = git(["rev-parse", "--verify", base + "^{commit}"], upstream).strip()
    head_sha = git(["rev-parse", "--verify", head + "^{commit}"], upstream).strip()

    findings = []
    commits = list_commits(upstream, f"{base_sha}..{head_sha}")
    if args.by_commit or args.security_only:
        selected = [c for c in commits if c.security or not args.security_only]
        for commit in selected:
            process_range(repo, upstream, commit.sha + "^", commit.sha, commit, mapping, args, findings)
        scope = f"{len(selected)} of {len(commits)} commit(s)" + (" (security fixes by wording)" if args.security_only else "")
    else:
        process_range(repo, upstream, base_sha, head_sha, None, mapping, args, findings)
        scope = f"the whole range ({len(commits)} commit(s), {sum(c.security for c in commits)} named as security fixes)"
    return report(args, repo, scope, findings)


def report(args, repo, scope, findings) -> int:
    counts = {}
    for finding in findings:
        counts[finding.verdict] = counts.get(finding.verdict, 0) + 1
    out_dir = Path(args.out).resolve() if args.out else None
    if out_dir:
        out_dir.mkdir(parents=True, exist_ok=True)
    if args.json:
        payload = [{k: v for k, v in f.__dict__.items() if k != "patch"} for f in findings]
        Path(args.json).write_text(json.dumps({"scope": scope, "counts": counts, "findings": payload}, indent=1) + "\n")
    print(f"upstream-sync: {scope}")
    shown = [f for f in findings if f.verdict != "not-present" or args.verbose]
    last = None
    for number, finding in enumerate(shown):
        if finding.commit != last:
            last = finding.commit
            mark = " [security]" if finding.security else ""
            print(f"\n{finding.commit[:12]} {finding.subject}{mark}")
        target = f" -> {finding.local_path}" if finding.local_path else ""
        applied = " (applied)" if finding.applied else ""
        print(f"  {finding.verdict:<16}{finding.upstream_path}{target}{applied}")
        if finding.note:
            print(f"                  {finding.note}")
        if out_dir and finding.patch and finding.verdict in ("conflict", "shifted"):
            name = f"{number:04d}-{finding.commit[:8]}-{Path(finding.local_path).name}.patch"
            (out_dir / name).write_text(finding.patch)
            print(f"                  patch: {out_dir / name}")
    print("\nsummary: " + (", ".join(f"{n} {v}" for v, n in sorted(counts.items())) if counts else "no change touches a file of Margen"))
    if args.apply:
        print(f"applied {sum(f.applied for f in findings)} change(s) to the working tree; not committed")
    return 1 if args.strict and any(f.verdict in ("conflict", "shifted") for f in findings) else 0


# ---------------------------------------------------------------------------------------------------------------
# Self-test
# ---------------------------------------------------------------------------------------------------------------

def selftest() -> int:
    """Builds a small WebKit-like repository and a Margen-like one and checks every verdict."""
    failures = []

    def expect(name, condition):
        if not condition:
            failures.append(name)
            print(f"selftest FAILED: {name}")

    def commit(cwd, message, files=None, remove=(), rename=()):
        for old, new in rename:
            (cwd / new).parent.mkdir(parents=True, exist_ok=True)
            git(["mv", old, new], cwd)
        for path, content in (files or {}).items():
            (cwd / path).parent.mkdir(parents=True, exist_ok=True)
            (cwd / path).write_text(content)
            git(["add", path], cwd)
        for path in remove:
            git(["rm", "-q", path], cwd)
        git(["-c", "user.name=t", "-c", "user.email=t@example.test", "commit", "-q", "--allow-empty", "-m", message], cwd)
        return git(["rev-parse", "HEAD"], cwd).strip()

    def lines(prefix, n=30):
        return "".join(f"{prefix} line {i}\n" for i in range(n))

    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        up, mine = tmp / "webkit-upstream", tmp / "margen"
        for directory in (up, mine):
            directory.mkdir()
            git(["init", "-q", "-b", "main"], directory)

        a_h, b_cpp, c_cpp, d_cpp, e_h, bin_dat = "Source/WebCore/css/A.h", "Source/WebCore/svg/B.cpp", "Source/WebKit/C.cpp", "Source/WebCore/css/D.cpp", "Source/WebCore/css/E.h", "Source/WebCore/css/F.dat"
        base = commit(up, "import", {a_h: lines("a"), b_cpp: lines("b"), c_cpp: lines("c"), d_cpp: lines("d"), e_h: lines("e"), bin_dat: "x"})

        # Margen: A.h identical in crate one; B.cpp moved to another directory in crate two; C.cpp still in webkit/ and edited by
        # Margen; D.cpp not imported; E.h a Margen-added file with the same name as a WebKit file that must not be touched.
        crate_one, crate_two = "crates/one/native", "crates/two/native"
        moved_b = f"{crate_two}/Source/WebCore/css/values/B.cpp"
        local_c = lines("c").replace("c line 20\n", "c line 20 (Margen edit)\n")
        commit(mine, "flip", {
            f"{crate_one}/{a_h}": lines("a"),
            moved_b: lines("b"),
            f"webkit/{c_cpp}": local_c,
            f"{crate_one}/{e_h}": "margen only\n",
            f"{crate_one}/PROVENANCE.tsv": "file\tmoved_from\twebkitgtk_2_54_3\tpristine_path\tmargen_commits\n"
                                           f"native/{a_h}\twebkit/{a_h}\tidentical\t-\t-\n"
                                           f"native/{e_h}\t-\tadded\t-\t-\n",
            f"{crate_two}/PROVENANCE.tsv": "file\tmoved_from\twebkitgtk_2_54_3\tpristine_path\tmargen_commits\n"
                                           f"native/Source/WebCore/css/values/B.cpp\twebkit/Source/WebCore/css/values/B.cpp\tmoved\twebkit/{b_cpp}\t-\n",
        })

        # WebKit commits: a clean change, a change to the moved file, a security fix next to Margen's edit, a security
        # fix that shifts, a new file, a binary change, a rename, a change to the Margen-added name.
        a2 = lines("a").replace("a line 5\n", "a line 5 (fixed)\n")
        commit(up, "Fix a thing", {a_h: a2})
        commit(up, "Tidy B", {b_cpp: lines("b").replace("b line 10\n", "b line 10 (tidied)\n")})
        c_fix = lines("c").replace("c line 20\n", "c line 20 (CVE-2026-0001 fix)\n")
        sec = commit(up, "Fix heap-use-after-free in C (CVE-2026-0001)", {c_cpp: c_fix})
        commit(up, "Add G", {"Source/WebCore/css/G.h": lines("g")})
        commit(up, "Binary change", {bin_dat: "\x00\x01 changed\x00"})
        commit(up, "Touch E", {e_h: lines("e").replace("e line 1\n", "e line 1 changed\n")})
        head = commit(up, "Rename A", rename=[(a_h, "Source/WebCore/css/values/A2.h")])

        class Args:
            repo = str(mine); upstream = str(up); only = None; apply = False; reject = False; allow_dirty = False
            by_commit = True; security_only = False; strict = False; json = None; out = str(tmp / "out"); verbose = True
            range = f"{base}..{head}"

        findings = []
        mapping = build_map(mine)
        expect("direct file maps", [l.path for l in mapping.get(a_h, [])] == [f"{crate_one}/{a_h}"])
        expect("moved file maps through pristine_path", [l.path for l in mapping.get(b_cpp, [])] == [moved_b])
        expect("unclaimed file maps to webkit/", [l.path for l in mapping.get(c_cpp, [])] == [f"webkit/{c_cpp}"])
        expect("Margen-added file has no WebKit original", e_h not in mapping)

        for c in list_commits(up, f"{base}..{head}"):
            process_range(mine, up, c.sha + "^", c.sha, c, mapping, Args, findings)
        verdicts = {(f.subject, f.verdict) for f in findings}
        expect("clean change", ("Fix a thing", "clean") in verdicts)
        expect("moved file change is clean", ("Tidy B", "clean") in verdicts)
        expect("edit next to Margen's edit is a conflict or shifted", ("Fix heap-use-after-free in C (CVE-2026-0001)", "conflict") in verdicts)
        expect("new upstream file is reported with its directory's owner", any(f.verdict == "new-upstream" and f.owner == "crates/one" for f in findings))
        expect("binary change is reported", ("Binary change", "not-present") in verdicts or ("Binary change", "binary") in verdicts)
        expect("change to a name Margen added is not applied", ("Touch E", "not-present") in verdicts)
        expect("a rename without content change is reported", ("Rename A", "renamed") in verdicts)
        expect("security wording detected", any(f.security for f in findings if "CVE" in f.subject) and not any(f.security for f in findings if f.subject == "Fix a thing"))

        # --apply changes the working tree for clean changes only, and refuses a dirty tree.
        Args.apply = True
        findings = []
        for c in list_commits(up, f"{base}..{head}"):
            process_range(mine, up, c.sha + "^", c.sha, c, mapping, Args, findings)
        expect("--apply applied the clean change", "a line 5 (fixed)" in (mine / crate_one / a_h).read_text())
        expect("--apply applied the change to the moved file", "b line 10 (tidied)" in (mine / moved_b).read_text())
        expect("--apply left the conflicting file alone", (mine / "webkit" / c_cpp).read_text() == local_c)
        expect("--apply left the Margen-only file alone", (mine / crate_one / e_h).read_text() == "margen only\n")
        expect("run() refuses --apply on a dirty tree", run(Args) == 2)

        # Whole-range mode and the security filter, on a clean tree.
        git(["checkout", "-q", "--", "."], mine)
        Args.apply = False
        Args.by_commit = False
        Args.security_only = True
        expect("security filter runs", run(Args) == 0)
        Args.strict = True
        expect("--strict fails on a conflict", run(Args) == 1)

    if failures:
        print(f"upstream-sync selftest: {len(failures)} check(s) failed")
        return 1
    print("upstream-sync selftest: all checks passed")
    return 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description="Carry WebKit upstream changes into Margen's crates (see the top of this file).")
    parser.add_argument("range", nargs="?", help="BASE..HEAD, two revisions of the WebKit repository given with --upstream")
    parser.add_argument("--upstream", help="a WebKit git checkout (https://github.com/WebKit/WebKit)")
    parser.add_argument("--repo", default=str(Path(__file__).resolve().parent.parent), help="the Margen checkout (default: this one)")
    parser.add_argument("--by-commit", action="store_true", help="examine each commit on its own instead of the whole range")
    parser.add_argument("--security-only", action="store_true", help="only commits whose message names a security fix (implies --by-commit)")
    parser.add_argument("--apply", action="store_true", help="apply the clean and shifted changes to the working tree (not committed)")
    parser.add_argument("--reject", action="store_true", help="with --apply: also apply the parts of conflicting changes that fit and leave .rej files")
    parser.add_argument("--allow-dirty", action="store_true", help="with --apply: do not insist on a clean working tree")
    parser.add_argument("--only", metavar="SUBSTRING", help="only changes whose WebKit path contains this text (for example Source/WebCore/css/)")
    parser.add_argument("--out", metavar="DIR", help="write the patches that are shifted or conflict here")
    parser.add_argument("--json", metavar="FILE", help="also write the findings as JSON")
    parser.add_argument("--strict", action="store_true", help="exit 1 if any change conflicts or is shifted")
    parser.add_argument("--verbose", action="store_true", help="also list changes to files Margen does not have")
    parser.add_argument("--where", metavar="WEBKIT_PATH", help="print where this WebKit file lives in Margen and exit")
    parser.add_argument("--selftest", action="store_true", help="run the tool on a built-in fixture and exit")
    args = parser.parse_args(argv)

    if args.selftest:
        return selftest()
    if args.where:
        mapping = build_map(Path(args.repo).resolve())
        found = mapping.get(args.where.removeprefix("webkit/"))
        if not found:
            owner, directory = directory_owner(mapping, args.where)
            print(f"{args.where}: not in Margen" + (f" (directory {directory} is held by {owner})" if owner else ""))
            return 1
        for local in found:
            print(f"{args.where} -> {local.path}" + ("  (Margen modified it)" if local.modified else ""))
        return 0
    if not args.range or not args.upstream:
        parser.error("a RANGE and --upstream are required (or --where, --selftest)")
    try:
        return run(args)
    except RuntimeError as error:
        print(f"upstream-sync: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
