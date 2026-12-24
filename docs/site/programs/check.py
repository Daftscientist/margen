#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Keeps what the documentation says a program prints the same as what it prints.

    check.py                every program has a recorded result, made from the program as it is now (needs no engine)
    check.py --against DIR  the results of a new run (run.sh) are the recorded ones
    check.py --record DIR   the results of a new run become the recorded ones

The recorded results are output/<language>/<program>.txt and pictures/<page>.png. recorded.tsv holds the SHA-256 of every
source file they were made from, so a program cannot change without a new run.
"""
import hashlib
import pathlib
import shutil
import sys

HERE = pathlib.Path(__file__).resolve().parent
RESULTS = ("output", "pictures")
MANIFEST = HERE / "recorded.tsv"
SOURCES = {"python": "python/*.py", "bun": "bun/*.js", "rust": "rust/src/bin/*.rs", "cpp": "cpp/*.cpp", "c": "c/*.c"}


def results(directory):
    """Every result file below `directory`, by its path relative to it."""
    return {str(path.relative_to(directory)): path.read_bytes()
            for kind in RESULTS for path in sorted((directory / kind).rglob("*")) if path.is_file()}


def sources():
    """The SHA-256 of every file a result depends on, by path."""
    patterns = [*SOURCES.values(), "c/*.h", "pages/*"]
    files = sorted(path for pattern in patterns for path in HERE.glob(pattern) if path.is_file())
    return {str(path.relative_to(HERE)): hashlib.sha256(path.read_bytes()).hexdigest() for path in files}


def expected_results():
    """The result files that the programs and pictures.txt call for. A worker's file (*-worker.js) is part of its program."""
    names = {f"output/{language}/{path.stem}.txt" for language, pattern in SOURCES.items() for path in HERE.glob(pattern)
             if not path.stem.endswith("-worker")}
    # The two runs that reuse a program: the one-file Bun program, and the C program under the sanitizers (run.sh).
    names |= {"output/bun/executable.txt", "output/c/sanitized.txt"}
    names |= {f"pictures/{line.split()[0]}.png" for line in (HERE / "pages/pictures.txt").read_text().splitlines() if line.strip()}
    return names


def differences(recorded, new, new_name):
    problems = []
    for name in sorted(recorded.keys() | new.keys()):
        if name not in new:
            problems.append(f"{name}: recorded, but not in {new_name}")
        elif name not in recorded:
            problems.append(f"{name}: in {new_name}, but not recorded")
        elif recorded[name] != new[name]:
            problems.append(f"{name}: differs")
            if name.endswith(".txt"):
                problems += [f"  recorded | {line}" for line in recorded[name].decode().splitlines()]
                problems += [f"  now      | {line}" for line in new[name].decode().splitlines()]
    return problems


def check_offline():
    problems = [f"{name}: no recorded result" for name in sorted(expected_results() - results(HERE).keys())]
    problems += [f"{name}: a result of no program" for name in sorted(results(HERE).keys() - expected_results())]
    recorded = dict(line.split("\t")[::-1] for line in MANIFEST.read_text().splitlines()) if MANIFEST.exists() else {}
    now = sources()
    problems += [f"{name}: changed since its result was recorded" for name in sorted(now.keys() | recorded.keys())
                 if now.get(name) != recorded.get(name)]
    return problems


def record(directory):
    for kind in RESULTS:
        shutil.rmtree(HERE / kind, ignore_errors=True)
        shutil.copytree(directory / kind, HERE / kind)
    MANIFEST.write_text("".join(f"{digest}\t{name}\n" for name, digest in sources().items()))


def main(arguments):
    if not arguments:
        problems = check_offline()
    elif arguments[0] == "--against" and len(arguments) == 2:
        problems = check_offline() + differences(results(HERE), results(pathlib.Path(arguments[1])), arguments[1])
    elif arguments[0] == "--record" and len(arguments) == 2:
        record(pathlib.Path(arguments[1]))
        problems = check_offline()
    else:
        print(__doc__, file=sys.stderr)
        return 2
    for problem in problems:
        print(problem)
    if problems:
        print("\nRecord the new results, look at what changed, and commit it: docs/site/programs/README.md says how, with an engine of "
              "your own or from the program-results of a Docs run.")
        return 1
    print(f"{len(expected_results())} recorded results match their programs")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
