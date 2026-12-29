#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Writes THIRD_PARTY_NOTICES.md: what libmargen, the shared library of a release, is made of, and under which licences.

    notices.py            print the file
    notices.py --write    write it to the repository root
    notices.py --check    fail if the file in the repository is not what this would write

The crates in the library are found the way Cargo finds them (`cargo metadata`), and the licence of the files in each comes from
docs/licences.tsv, which scripts/crate-licence.py keeps. A release ships the file in every package (docs/DISTRIBUTION.md).
"""
import argparse
import collections
import csv
import difflib
import sys
from pathlib import Path

import package

TARGET = "x86_64-unknown-linux-gnu"


def render():
    crates = package.engine_crates(TARGET)
    files = collections.defaultdict(collections.Counter)
    with open(package.ROOT / "docs/licences.tsv", newline="") as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            files[row["crate"]][(row["licence"], row["origin"])] += 1

    out = []
    out.append("# Third-party notices\n")
    out.append("What `libmargen`, the shared library every Margen release contains, is made of, and under which licences. It is written by "
               "[`distribution/notices.py`](distribution/notices.py) from Cargo's list of the crates that are compiled into the library and from "
               "[`docs/licences.tsv`](docs/licences.tsv), the licence of every file that is not Margen's own; do not edit it. The "
               "obligations that come with the licences, for a program that gives Margen to other people, are in "
               "[`docs/LICENSING.md`](docs/LICENSING.md).\n")
    out.append("The text of every licence named in the next two sections is in `LICENSES/` (in a release, in `share/doc/margen/licenses/` of the SDK and in the "
               "`licenses/` folder of each package). Copyright notices stay in the source files that carry them, in the repository at the "
               "release's tag.\n")

    out.append("## The crates in the library\n")
    out.append("Each crate's `native/` folder holds the C++ it compiles, most of it WebKit's WebCore and WTF with Margen's changes (the change "
               "history from the tag `webkitgtk-2.54.3-pristine` records every one; see [NOTICE.md](NOTICE.md)). The last column counts the files "
               "that are not Margen's own, by the licence their notice names.\n")
    out.append("| Crate | Version | Licence of the crate | Files of WebKit or third-party origin, by licence |")
    out.append("|---|---|---|---|")
    for crate in (c for c in crates if c["workspace"]):
        counts = collections.Counter()
        for (licence, origin), n in files.get(crate["name"], {}).items():
            if origin in ("webkit", "third-party"):
                counts[licence] += n
        listed = "; ".join(f"{licence}: {n}" for licence, n in sorted(counts.items(), key=lambda item: (-item[1], item[0]))) or "none"
        out.append(f"| `{crate['name']}` | {crate['version']} | {crate['licence']} | {listed} |")
    out.append("")

    out.append("## Rust crates from crates.io\n")
    out.append("| Crate | Version | Licence |")
    out.append("|---|---|---|")
    for crate in (c for c in crates if not c["workspace"]):
        out.append(f"| [`{crate['name']}`](https://crates.io/crates/{crate['name']}/{crate['version']}) | {crate['version']} | {crate['licence']} |")
    out.append("")

    out.append("## System libraries\n")
    out.append("`libmargen` calls these libraries of the operating system, directly or through each other. The wheel and the npm package "
               "`@margen/margen-linux-x64` carry them as separate files, unchanged but for the name of the file and of the libraries it "
               "asks for, so each has its licence here. The C and C++ SDK does not carry them: the system it runs on has to have them.\n")
    out.append("The licence is the one of the code in the library's file. The full notices of each library are in the folder `system/` beside the "
               "licence texts (`share/doc/margen/system/` of the SDK, `licenses/system/` of the packages), with the licence texts they "
               "refer to in `system/common-licenses/`. `system/libraries.json` has the exact version of each library and the address of its "
               "source code.\n")
    out.append("| Library | Licence | What it is for |")
    out.append("|---|---|---|")
    for name, entry in package.CONFIG["bundled_libraries"].items():
        out.append(f"| {name} | {entry['licence']} | {entry['used_for']} |")
    out.append("")
    credits = [entry["credit"] for entry in package.CONFIG["bundled_libraries"].values() if "credit" in entry]
    out.append("Two of the licences ask for these words in the documentation of a program that carries the library:\n")
    out.extend(f"- {credit}" for credit in credits)
    out.append("")
    return "\n".join(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    text = render()
    target = package.ROOT / "THIRD_PARTY_NOTICES.md"
    if args.write:
        target.write_text(text)
    elif args.check:
        current = target.read_text() if target.is_file() else ""
        if current != text:
            sys.stderr.write("".join(difflib.unified_diff(current.splitlines(True), text.splitlines(True), "THIRD_PARTY_NOTICES.md", "generated")))
            sys.exit("THIRD_PARTY_NOTICES.md is out of date: run `python3 distribution/notices.py --write`")
    else:
        print(text, end="")


if __name__ == "__main__":
    main()
