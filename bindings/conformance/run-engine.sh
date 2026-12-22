#!/bin/sh
# Runs the shared suites (cases.json and web-cases.json) against the real engine in C, C++, Python, Bun, Node, Go, C# and Swift:
# conformance/run-engine.sh LIBRARY REPORTS
#
# LIBRARY is libmargen.so, built with `cargo build --release -p margen` (target/release/libmargen.so). Each language's
# reports are written to REPORTS/<language>.txt and REPORTS/<language>-web.txt. Rust's runner of the first suite is a
# test of the margen crate (crates/margen/tests/conformance.rs): run `MARGEN_CONFORMANCE_REPORT=REPORTS/rust.txt cargo test --release -p margen`
# first, then `check.py --engine REPORTS` checks that every supported language ran every case. Rust's program
# of the second suite is built here, with the engine that cargo left in LIBRARY's target folder.
#
# Every language runs even when an earlier one fails; the exit status is 1 if any failed. Needs a C and a C++ compiler,
# Python 3.9 or newer and Bun 1.1 or newer. Node, Go, .NET and Swift run too when their toolchains are installed (the
# engine image has them): the shared suite and the package's own tests for Go, C# and Swift, and for Node the shared suite
# with its thread, promise and cost tests (the rest of Node's tests count objects in a way that only holds for the test
# double, docs/STUBS.md, "Go, C#, Swift and Node against the engine"). They are not supported languages, so
# `check.py --engine` does not ask for their reports; a failure in them fails this script.
set -u
[ $# -eq 2 ] || { echo "usage: conformance/run-engine.sh LIBRARY REPORTS" >&2; exit 2; }
here=$(cd "$(dirname "$0")/.." && pwd)
library=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
target=$(dirname "$(dirname "$library")")
mkdir -p "$2"
reports=$(cd "$2" && pwd)
failed=0

run() {
    language=$1
    shift
    echo "== $language"
    if "$@"; then echo "$language: done"; else echo "$language: FAILED"; failed=1; fi
}

# The struct layouts of Python and Bun against the real headers, before any call can write through them.
run layout python3 "$here/layout/check.py" --require-bun
# The TypeScript types and the Python type stubs, where their checkers are installed.
run types sh "$here/types/check.sh"
run c sh -c "sh '$here/c/test/run.sh' '$library' && cp '$here/c/build/conformance.txt' '$reports/c.txt' \
    && cp '$here/c/build/web-conformance.txt' '$reports/c-web.txt'"
run cpp sh -c "sh '$here/cpp/test/run.sh' '$library' && cp '$here/cpp/build/conformance.txt' '$reports/cpp.txt' \
    && cp '$here/cpp/build/web-conformance.txt' '$reports/cpp-web.txt'"
run rust sh -c "sh '$here/rust/test/run.sh' '$target' && cp '$here/rust/build/web-conformance.txt' '$reports/rust-web.txt'"
# The suite, then the threads and semantics tests (they use only what the library and the test double share), then the
# tests of the whole API (test_web.py), which only the engine has; not test_dom.py, whose tests look at what the test double counts.
# PYTHONMALLOC=malloc and the fault handler: a write past the end of a ctypes buffer (a struct declared smaller than the
# engine's) is invisible under pymalloc, which pads blocks, and aborts with "double free or corruption" under malloc.
pytest_env="PYTHONMALLOC=malloc PYTHONFAULTHANDLER=1 MARGEN_LIBRARY='$library'"
run python sh -c "cd '$here/python' && env $pytest_env MARGEN_CONFORMANCE_REPORT='$reports/python.txt' \
    python3 -X faulthandler -m unittest discover -s tests -p 'test_conformance.py' && env $pytest_env \
    python3 -X faulthandler -m unittest discover -s tests -p 'test_threads.py' && env $pytest_env \
    python3 -X faulthandler -m unittest discover -s tests -p 'test_semantics.py' && env $pytest_env MARGEN_WEB_CONFORMANCE_REPORT='$reports/python-web.txt' \
    python3 -X faulthandler -m unittest discover -s tests -p 'test_web_conformance.py' && env $pytest_env \
    python3 -X faulthandler -m unittest discover -s tests -p 'test_web.py'"
run bun sh -c "MARGEN_LIBRARY='$library' MARGEN_CONFORMANCE_REPORT='$reports/bun.txt' bun '$here/js/test/conformance.mjs' \
    && MARGEN_LIBRARY='$library' bun '$here/js/test/bun.test.mjs' \
    && MARGEN_LIBRARY='$library' bun '$here/js/test/semantics.test.mjs' \
    && MARGEN_LIBRARY='$library' bun '$here/js/test/web.test.mjs' \
    && MARGEN_LIBRARY='$library' MARGEN_WEB_CONFORMANCE_REPORT='$reports/bun-web.txt' bun '$here/js/test/web-conformance.mjs'"

# The languages that are not supported yet (docs/STUBS.md).
run_if() {
    language=$1
    tool=$2
    shift 2
    if command -v "$tool" >/dev/null 2>&1; then run "$language" "$@"; else echo "== $language: $tool is not installed, skipped"; fi
}
run_if node node sh -c "MARGEN_LIBRARY='$library' sh '$here/js/test/run.sh' node"
run_if go go sh -c "MARGEN_LIBRARY='$library' sh '$here/go/test/run.sh'"
run_if csharp dotnet sh -c "MARGEN_LIBRARY='$library' sh '$here/csharp/test/run.sh'"
run_if swift swift sh -c "MARGEN_LIBRARY='$library' sh '$here/swift/test/run.sh'"
exit $failed
