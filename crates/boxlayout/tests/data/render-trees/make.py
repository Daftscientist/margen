#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Makes the pages and the expected render trees of the render tree tests (README.md).

  make.py pages LAYOUTTESTS_DIR   write the pages of tests.txt, prepared from WebKit's LayoutTests
  make.py list                    print the input of margen_treedump for these pages
  make.py dumps TREEDUMP_OUTPUT   write the -expected.txt files from what margen_treedump printed, for the pages as they were
                                  loaded and for the changes of changes.txt

Preparing a page changes only what the test cannot do. Its scripts are dropped, because neither program runs one. The style
sheets it links to are put into the page, because the test loads no files. The style sheet below comes first, so that text is
measured in the one font the test has, boxes that scroll have scrollbars of the size they have in WebKit's own test runs, and the
viewport has none (a program that lays out a document decides that itself).
"""
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
STYLE = (
    "<style>* { font-family: Ahem !important } ::-webkit-scrollbar { width: 15px; height: 15px } "
    "html::-webkit-scrollbar, body::-webkit-scrollbar { width: 0; height: 0 }</style>"
)


def tests():
    return [line for line in (HERE / "tests.txt").read_text().splitlines() if line and not line.startswith("#")]


def decode(data):
    named = re.search(rb"charset=[\"']?([-\w]+)", data[:1024])
    return data.decode(named.group(1).decode() if named else "latin-1")


def prepare(path):
    page = decode(path.read_bytes()).replace("\r\n", "\n")
    page = re.sub(r"<script\b.*?</script\s*>", "", page, flags=re.S | re.I)

    def style_sheet(link):
        href = re.search(r"href=[\"']?([^\"' >]+)", link.group(0))
        if not re.search(r"rel=[\"']?stylesheet", link.group(0), re.I) or not href:
            return ""
        return "<style>\n" + (path.parent / href.group(1)).read_text() + "</style>"

    page = re.sub(r"<link\b[^>]*>", style_sheet, page, flags=re.I)
    doctype = re.match(r"\s*(<!--.*?-->\s*)*<!doctype[^>]*>", page, re.S | re.I)
    start = doctype.end() if doctype else 0
    page = page[:start] + STYLE + page[start:]
    # Only ASCII, so that no program has to guess an encoding.
    return page.encode("ascii", "xmlcharrefreplace").decode()


def main(arguments):
    if arguments == ["list"]:
        for test in tests():
            print(f"{test}\t{test}")
    elif len(arguments) == 2 and arguments[0] == "pages":
        for test in tests():
            target = HERE / test
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text(prepare(pathlib.Path(arguments[1]) / test))
    elif len(arguments) == 2 and arguments[0] == "dumps":
        changes = (HERE / "changes.txt").read_text().splitlines()
        for line in pathlib.Path(arguments[1]).read_text().splitlines():
            test, kind, text = line.split("\t", 2)
            if kind == "ERROR":
                sys.exit(f"{test}: {text}")
            if kind != "DUMP" and f"{test}\t{kind}" not in changes:
                continue
            suffix = "" if kind == "DUMP" else f"-{kind}"
            text = re.sub(r"\\(.)", lambda m: "\n" if m.group(1) == "n" else m.group(1), text)
            (HERE / test).with_name(pathlib.Path(test).stem + f"{suffix}-expected.txt").write_text(text)
    else:
        sys.exit(__doc__)


main(sys.argv[1:])
