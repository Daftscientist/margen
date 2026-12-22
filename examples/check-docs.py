#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Checks that the output shown in the documents about the examples is what the examples print.

usage: check-docs.py REPORTS DOCUMENT...

REPORTS is what examples/run.sh wrote: REPORTS/<language>/<example>.txt. In a document, a block of output is a
fenced `text` block that follows a line of this form:

    <!-- output: rust c cpp / parse_and_read -->

which says that every language in the list (each one a folder of REPORTS) printed exactly that block for that example.
The check fails for a block that differs, for a language that did not print the example, and for an example that no
block of any of the documents covers, so the documents cannot drift from the programs.
"""
import re
import sys
from pathlib import Path

MARKER = re.compile(r"^<!-- output: ([a-z+ ]+) / ([a-z_]+) -->$")


def blocks(document):
    """Yields (languages, example, text) for each marked block of output."""
    lines = document.read_text(encoding="utf-8").split("\n")
    for index, line in enumerate(lines):
        found = MARKER.match(line)
        if not found:
            continue
        languages, example = found.group(1).split(), found.group(2)
        if lines[index + 1] != "```text":
            raise SystemExit(f"{document}:{index + 2}: a ```text block must follow the marker for {example}")
        end = lines.index("```", index + 2)
        yield languages, example, "\n".join(lines[index + 2 : end]) + "\n"


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    reports, documents = Path(sys.argv[1]), [Path(argument) for argument in sys.argv[2:]]
    covered, problems = set(), []
    for document in documents:
        for languages, example, text in blocks(document):
            for language in languages:
                covered.add((language, example))
                printed = reports / language / f"{example}.txt"
                if not printed.exists():
                    problems.append(f"{document}: {language}/{example}: shows its output, but it printed nothing ({printed})")
                elif printed.read_text(encoding="utf-8") != text:
                    problems.append(f"{document}: {language}/{example}: the output shown differs from what the example printed")
    for printed in sorted(reports.glob("*/*.txt")):
        if (printed.parent.name, printed.stem) not in covered:
            problems.append(f"{printed.parent.name}/{printed.stem}: no block of output in any document covers it")
    for problem in problems:
        print(problem, file=sys.stderr)
    print(f"checked {len(covered)} outputs against {len(documents)} document(s): {len(problems)} problem(s)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
