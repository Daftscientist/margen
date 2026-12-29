#!/usr/bin/env python3
"""Per-call overhead of every language binding, in one table.

    bench.py                  run the benchmark of every language whose toolchain is installed, print the table
    bench.py LANGUAGE...      only these languages
    bench.py --table FILE...  print the table for results already written (lines `bench LANGUAGE CASE NANOSECONDS`)
    bench.py --list           the languages and cases
    bench.py --engine LIBRARY [--compare BINDINGS]
                              what calls cost on the real engine, in C, Python and Bun (see below)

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

--engine measures eight calls that programs make all the time, on libmargen: reading a number (`nodeType`), a tag name, an
attribute and a child, setting an attribute, a query, making an element and calling a listener. The C program
(c/bench/engine.c) has no binding, so its numbers are the engine's own work, and what another language has more is its
binding. Each case is measured twice:

    direct        on the engine's thread, where a call is a function call: what `batch` gives in Python (Bun has no such
                  mode for programs; its benchmark takes the engine's thread for itself, to show the cost of the binding)
    handed over   from the program's own thread, where each call waits for the engine's

Each number is the best and the median of nine rounds. With --compare the Python and Bun packages of another bindings folder
(an earlier commit's) are measured too, on the same library and machine: "python before", "bun before".

Needs Python 3.9 or newer, no packages; --engine needs a C compiler too, and Bun for its column.
"""

import os
import platform
import subprocess
import sys
import tempfile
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


def machine():
    """The processor, as far as the system says."""
    name = platform.processor() or platform.machine()
    try:
        for line in Path("/proc/cpuinfo").read_text(encoding="utf-8").splitlines():
            if line.startswith("model name"):
                name = line.partition(":")[2].strip()
                break
    except OSError:
        pass
    return f"{name}, {os.cpu_count()} cores, {platform.system()}"


def engine(library, compare):
    """Measures the calls on the real engine and prints one table for each way of calling."""
    library = Path(library).resolve()
    crates = HERE.parent / "crates"
    env = {**os.environ, "MARGEN_LIBRARY": str(library)}
    python, bun = str(HERE / "python" / "bench" / "engine.py"), str(HERE / "js" / "bench" / "engine.mjs")
    runs = {}     # column -> [(command, environment)]

    with tempfile.TemporaryDirectory(prefix="margen-bench-") as work:
        program = str(Path(work) / "engine")
        includes = [f"-I{path}" for path in [crates / "margen" / "include", crates / "loader" / "include", *sorted(crates.glob("*/webapi")), crates / "internal" / "margen-abi" / "include"]]
        subprocess.run([os.environ.get("CC", "cc"), "-std=gnu11", "-O2", *includes, "-o", program, str(HERE / "c" / "bench" / "engine.c"),
                        str(library), f"-Wl,-rpath,{library.parent}"], check=True)
        runs["c"] = [([program], env)]
        if (HERE / "python" / "src" / "margen" / "_native.abi3.so").exists():
            runs["python"] = [([sys.executable, python], {**env, "MARGEN_NATIVE": "1"})]
        runs["python, ctypes"] = [([sys.executable, python], {**env, "MARGEN_NATIVE": "0"})]
        if installed("bun"):
            runs["bun"] = [(["bun", bun, "direct"], env), (["bun", bun], env)]
        if compare:
            before = {**env, "MARGEN_BINDINGS": str(Path(compare).resolve())}
            runs["python before"] = [([sys.executable, python], before)]
            if installed("bun"):
                runs["bun before"] = [(["bun", bun, "direct"], before), (["bun", bun], before)]
        results, cases = {}, []
        for column, commands in runs.items():
            for command, environment in commands:
                print(f"== {column}", file=sys.stderr)
                output = subprocess.run(command, env=environment, check=True, stdout=subprocess.PIPE, text=True).stdout
                for line in output.splitlines():
                    where = "direct" if " direct " in line else "handed over"
                    case, best, median = line.split(f" {where} ", 1)[1].rsplit(" ", 2)
                    results[(where, case, column)] = f"{int(best):,} / {int(median):,}"
                    if case not in cases:
                        cases.append(case)
    for where in ("direct", "handed over"):
        print(f"| {where}: ns per call, best / median | " + " | ".join(runs) + " |")
        print("|---|" + "---:|" * len(runs))
        for case in cases:
            print(f"| {case} | " + " | ".join(results.get((where, case, column), "-") for column in runs) + " |")
        print()
    versions = [f"Python {platform.python_version()}"]
    if installed("bun"):
        versions.append("Bun " + subprocess.run(["bun", "--version"], capture_output=True, text=True).stdout.strip())
    print(f"Machine: {machine()}. {', '.join(versions)}.")


def main(argv):
    if argv and argv[0] == "--engine":
        if len(argv) not in (2, 4) or (len(argv) == 4 and argv[2] != "--compare"):
            sys.exit("usage: bench.py --engine LIBRARY [--compare BINDINGS]")
        engine(argv[1], argv[3] if len(argv) == 4 else None)
        return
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
