#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Count what the README's badges state: crates, tests and lines of code.

Everything is counted from the files git tracks, so the result depends only on
the commit and is the same on every machine:

  crates   directories that have a Cargo.toml, directly under crates/,
           crates/support/, crates/internal/ or crates/hosts/ (the platform hosts)
  lines    lines in the source files the crates hold: every tracked Rust, C
           and C++ file under crates/ (.rs, .c, .cc, .cpp, .h, .hpp, .mm,
           .inc), blank lines and comments included, except
             - bundled third-party libraries: Skia
               (crates/internal/margen-skia/native) and the libraries that
               WebKit's WTF carries in its own tree (simde, simdutf,
               fast_float, dragonbox and dtoa, under
               crates/internal/margen-wtf/native/Source/WTF/wtf);
             - files written by a generator and checked in: each crate's
               native/generated directory, each crate's webapi directory
               (the web API bindings margen-bindgen writes), and
               crates/internal/margen-bindgen/generated.
           Everything in webkit/ (code no crate owns yet) is left out too.
           Each of these is printed on its own line, so nothing is hidden.
  tests    `#[test]` functions in the Rust files counted under "lines"
           (documentation tests are not counted)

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
# Crates sit directly under crates/ or under one of these folders.
CRATE_GROUPS = ("support", "internal", "hosts")
# Third-party libraries that a crate carries whole. Neither Margen nor WebKit wrote them.
SKIA = "crates/internal/margen-skia/native/"
# The ones WebKit's WTF keeps inside its own source tree.
WTF_SOURCE = "crates/internal/margen-wtf/native/Source/WTF/wtf/"
WTF_BUNDLED = tuple(WTF_SOURCE + name + "/" for name in ("simde", "simdutf", "fast_float", "dragonbox", "dtoa"))
# What margen-bindgen wrote and the repository keeps: headers, C++ glue and Rust wrappers.
BINDGEN_OUTPUT = "crates/internal/margen-bindgen/generated/"


def git(*args):
    return subprocess.run(["git", "-C", str(ROOT), *args], check=True,
                          capture_output=True).stdout.decode()


def tracked_files():
    return [p for p in git("ls-files", "-z").split("\0") if p]


def line_count(data):
    """Lines in a file, counting a last line that has no newline."""
    return data.count(b"\n") + (1 if data and not data.endswith(b"\n") else 0)


def path_in_crate(parts):
    """The path of a file under crates/, split into parts, without the crate's own directory:
    ["crates", "internal", "webdata", "native", "x.h"] gives ["native", "x.h"]."""
    return parts[3:] if parts[1] in CRATE_GROUPS else parts[2:]


def is_generated(rel, parts):
    """True for a checked-in file that a generator wrote: one in a crate's native/generated
    directory, in a crate's webapi directory (the web API bindings of the groups it compiles), or
    in the output directory of the bindings generator."""
    if parts[0] != "crates":
        return False
    in_crate = path_in_crate(parts)
    return rel.startswith(BINDGEN_OUTPUT) or in_crate[:2] == ["native", "generated"] or in_crate[:1] == ["webapi"]


def collect():
    crates = set()
    tests = 0
    lines = {"rust": 0, "engine": 0, "skia": 0, "wtf_bundled": 0, "generated": 0, "unclaimed": 0}
    for rel in tracked_files():
        parts = rel.split("/")
        suffix = Path(rel).suffix.lower()
        top = parts[0]
        if top == "crates" and path_in_crate(parts) == ["Cargo.toml"]:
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
        elif rel.startswith(SKIA):
            lines["skia"] += count
        elif rel.startswith(WTF_BUNDLED):
            lines["wtf_bundled"] += count
        elif is_generated(rel, parts):
            lines["generated"] += count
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
        "lines_bundled_skia": lines["skia"],
        "lines_bundled_in_wtf": lines["wtf_bundled"],
        "lines_generated": lines["generated"],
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
    print(f"    libraries bundled in WTF          {stats['lines_bundled_in_wtf']:>12,}")
    print(f"    generated files, checked in       {stats['lines_generated']:>12,}")
    print(f"    webkit/, owned by no crate yet    {stats['lines_unclaimed_webkit']:>12,}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
