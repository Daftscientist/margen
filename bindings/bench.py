#!/usr/bin/env python3
"""Per-call overhead of every language binding, in one table.

    bench.py                  run the benchmark of every language whose toolchain is installed, print the table
    bench.py LANGUAGE...      only these languages
    bench.py --table FILE...  print the table for results already written (lines `bench LANGUAGE CASE NANOSECONDS`)
    bench.py --list           the languages and cases

Each language has a bench/bench.sh (python/bench/bench.sh, go/bench/bench.sh, ...) that builds the C test double
(bindings/testdouble) and prints one line per case:

    bench <language> <case> <nanoseconds per operation>

The test double does almost nothing in a call, so what is measured is the cost of the binding itself: converting the
arguments, crossing into the library, and wrapping the result. The engine's own work comes on top and is the same in
every language. The cases:

    no-op call                 a function of the library that does nothing (margen_abi_version): the bare crossing
    string round trip          set an element's id, then read it back: two crossings, a string each way
    handle retain and release  read a child of a node: the library retains it, the wrapper releases it when dropped
    callback                   dispatch an event to one listener whose function does nothing: the library calls the binding

In the languages whose objects are freed by a garbage collector (JavaScript, Go, C#) the release of a wrapper happens
after a collection and is queued for the document thread, so that case includes the amortized cost of that. In Python and
Swift the release is immediate.

Needs Python 3.9 or newer, no packages.
"""

import platform
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent

# language -> (the tool that must be installed, the command that prints its results)
LANGUAGES = {
    "python": ("python3", ["sh", "python/bench/bench.sh"]),
    "node": ("node", ["sh", "js/bench/bench.sh", "node"]),
    "bun": ("bun", ["sh", "js/bench/bench.sh", "bun"]),
    "go": ("go", ["sh", "go/bench/bench.sh"]),
    "csharp": ("dotnet", ["sh", "csharp/bench/bench.sh"]),
    "swift": ("swift", ["sh", "swift/bench/bench.sh"]),
}
CASES = ["no-op call", "string round trip", "handle retain and release", "callback"]


def installed(tool):
    return subprocess.run(["sh", "-c", f"command -v {tool}"], capture_output=True).returncode == 0


def parse(text):
    """{(language, case): nanoseconds} from the lines `bench LANGUAGE CASE NANOSECONDS`."""
    results = {}
    for line in text.splitlines():
        if not line.startswith("bench "):
            continue
        body, _, number = line[len("bench "):].rpartition(" ")
        language, _, case = body.partition(" ")
        if case in CASES and number.isdigit():
            results[(language, case)] = int(number)
    return results


def table(results):
    languages = [language for language in LANGUAGES if any(key[0] == language for key in results)]
    width = max(len(case) for case in CASES)
    lines = ["| Case (ns per operation) | " + " | ".join(languages) + " |",
             "|---|" + "---:|" * len(languages)]
    for case in CASES:
        cells = [str(results[(language, case)]) if (language, case) in results else "-" for language in languages]
        lines.append(f"| {case.ljust(width)} | " + " | ".join(cells) + " |")
    return "\n".join(lines)


def run_all(wanted):
    results = {}
    skipped = []
    for language in wanted:
        tool, command = LANGUAGES[language]
        if not installed(tool):
            skipped.append(f"{language} ({tool} not installed)")
            continue
        print(f"== {language}", file=sys.stderr)
        done = subprocess.run(command, cwd=HERE, capture_output=True, text=True)
        sys.stderr.write(done.stderr)
        if done.returncode != 0:
            sys.exit(f"bench.py: the benchmark of {language} failed:\n{done.stdout}")
        results.update(parse(done.stdout))
    return results, skipped


def main(argv):
    if argv and argv[0] == "--list":
        print("languages:", " ".join(LANGUAGES))
        print("cases:", "; ".join(CASES))
        return
    if argv and argv[0] == "--table":
        results = {}
        for name in argv[1:]:
            results.update(parse(Path(name).read_text(encoding="utf-8")))
        print(table(results))
        return
    wanted = argv or list(LANGUAGES)
    unknown = [name for name in wanted if name not in LANGUAGES]
    if unknown:
        sys.exit(f"bench.py: unknown language {unknown[0]}; the languages are {', '.join(LANGUAGES)}")
    results, skipped = run_all(wanted)
    print(table(results))
    print()
    print(f"Machine: {platform.system()} {platform.machine()}, {platform.python_implementation()} {platform.python_version()} driving the runs.")
    if skipped:
        print("Not measured here: " + "; ".join(skipped))


main(sys.argv[1:])
