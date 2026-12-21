#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Count what the README's badges state: crates, tests and lines of code.

Everything is counted from the files git tracks, so the result depends only on
the commit and is the same on every machine:

  crates   directories under crates/, crates/support/ and crates/internal/ that have a Cargo.toml
  tests    `#[test]` functions in the crates' Rust code (documentation tests
           are not counted)
  lines    lines of source code the crates hold: their Rust code, and the C and
           C++ engine code under each crate's native/ and shim/ directories.
           The bundled Skia library (crates/internal/margen-skia/native) is third-party
           code and is left out, as is everything in webkit/ (code no crate
           owns yet); both are printed separately.

The date is that of the last commit that changed crates/ (everything counted
is in there), not the date of the run, so a later commit elsewhere does not
change it. In a shallow clone git cannot see that history and gives the date
of the commit that was fetched.

Usage: readme-stats.py            print the counts
       readme-stats.py --json     print them as JSON
       readme-stats.py --write    rewrite the generated badge lines in README.md
       readme-stats.py --check    exit 1 if the counts in README.md are out of date
                                  (the date in it is left alone: it says when
                                  the counts were made)

The README lines this script owns are the ones between the two markers
`<!-- readme-stats:begin -->` and `<!-- readme-stats:end -->`.
"""
import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
README = ROOT / "README.md"
BEGIN = "<!-- readme-stats:begin -->"
END = "<!-- readme-stats:end -->"

RUST = {".rs"}
C_FAMILY = {".c", ".cc", ".cpp", ".h", ".hpp", ".mm", ".inc"}
TEST_ATTRIBUTE = re.compile(rb"^\s*#\[test\]", re.M)
# Third-party code that a crate carries but Margen did not write or adapt.
BUNDLED = ("crates/internal/margen-skia/native/",)


def git(*args):
    return subprocess.run(["git", "-C", str(ROOT), *args], check=True,
                          capture_output=True).stdout.decode()


def tracked_files():
    return [p for p in git("ls-files", "-z").split("\0") if p]


def line_count(data):
    """Lines in a file, counting a last line that has no newline."""
    return data.count(b"\n") + (1 if data and not data.endswith(b"\n") else 0)


def collect():
    crates = set()
    tests = 0
    lines = {"rust": 0, "engine": 0, "bundled": 0, "unclaimed": 0}
    for rel in tracked_files():
        parts = rel.split("/")
        suffix = Path(rel).suffix.lower()
        top = parts[0]
        if top == "crates" and parts[-1] == "Cargo.toml" and (
                len(parts) == 3 or (len(parts) == 4 and parts[1] in ("support", "internal"))):
            crates.add(parts[-2])
        if suffix not in RUST and suffix not in C_FAMILY:
            continue
        if top not in ("crates", "webkit"):
            continue
        path = ROOT / rel
        if not path.is_file():  # a submodule or a deleted-but-tracked path
            continue
        data = path.read_bytes()
        count = line_count(data)
        if top == "webkit":
            lines["unclaimed"] += count
        elif rel.startswith(BUNDLED):
            lines["bundled"] += count
        elif suffix in RUST:
            lines["rust"] += count
            tests += len(TEST_ATTRIBUTE.findall(data))
        else:
            lines["engine"] += count
    return {
        "date": git("log", "-1", "--format=%cs", "--", "crates").strip(),
        "commit": git("rev-parse", "--short=8", "HEAD").strip(),
        "crates": len(crates),
        "tests": tests,
        "lines": lines["rust"] + lines["engine"],
        "lines_rust": lines["rust"],
        "lines_engine": lines["engine"],
        "lines_bundled_skia": lines["bundled"],
        "lines_unclaimed_webkit": lines["unclaimed"],
    }


def badge(label, message, colour, alt):
    """One shields.io static badge as an <img> tag. Shields reads `-` as the field
    separator and `_` as a space, so both are escaped by doubling."""
    def esc(text):
        return text.replace("-", "--").replace("_", "__").replace(" ", "_").replace(",", "%2C")
    url = f"https://img.shields.io/badge/{esc(label)}-{esc(message)}-{colour}?labelColor=181B17"
    return f'<img alt="{alt}" src="{url}">'


def badge_lines(stats):
    date = stats["date"]
    return [
        badge("crates", str(stats["crates"]), "536F0A",
              f"{stats['crates']} crates"),
        badge("tests", f"{stats['tests']:,}", "536F0A",
              f"{stats['tests']:,} test functions in the crates"),
        badge("lines of code", f"{stats['lines']:,}", "536F0A",
              f"{stats['lines']:,} lines of code in the crates"),
        badge("counted", date, "353C2D", f"counted on {date}"),
    ]


def marked_block(text):
    """Where the generated block is: the offset of the begin marker and of the end marker."""
    start, end = text.find(BEGIN), text.find(END)
    if start < 0 or end < start:
        sys.exit(f"readme-stats: {README.name} has no {BEGIN} ... {END} block")
    return start, end


def stated_date(text):
    """The date the README's badges say they were counted on, or None."""
    start, end = marked_block(text)
    found = re.search(r"counted on (\d{4}-\d{2}-\d{2})", text[start:end])
    return found.group(1) if found else None


def rewrite(text, stats):
    """README text with the lines between the markers replaced."""
    start, end = marked_block(text)
    block = "\n".join([BEGIN, *("  " + line for line in badge_lines(stats)), "  "])
    return text[:start] + block + text[end:]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--json", action="store_true", help="print the counts as JSON")
    mode.add_argument("--write", action="store_true", help="rewrite the badge lines in README.md")
    mode.add_argument("--check", action="store_true", help="fail if README.md's badge lines are out of date")
    args = parser.parse_args()

    stats = collect()
    if args.json:
        print(json.dumps(stats, indent=2))
        return 0
    if args.write or args.check:
        old = README.read_text(encoding="utf-8")
        if args.check:
            # Compare the counts only: keep the date the README already states.
            stats["date"] = stated_date(old) or stats["date"]
        new = rewrite(old, stats)
        if args.check:
            if old != new:
                print("readme-stats: the counts in README.md are out of date; run scripts/readme-stats.py --write")
                return 1
            print("readme-stats: the counts in README.md are up to date")
            return 0
        README.write_text(new, encoding="utf-8")
        print(f"readme-stats: wrote {README.name}")
        return 0

    print(f"counted at commit {stats['commit']}; crates/ last changed on {stats['date']}")
    print(f"  crates                              {stats['crates']:>12,}")
    print(f"  tests (#[test] functions)           {stats['tests']:>12,}")
    print(f"  lines of code in the crates         {stats['lines']:>12,}")
    print(f"    Rust                              {stats['lines_rust']:>12,}")
    print(f"    C and C++ engine code             {stats['lines_engine']:>12,}")
    print("  not counted above:")
    print(f"    bundled Skia (margen-skia)        {stats['lines_bundled_skia']:>12,}")
    print(f"    webkit/, owned by no crate yet    {stats['lines_unclaimed_webkit']:>12,}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
