#!/bin/sh
# Runs the shared suite against the real engine in C, C++, Python and Bun: conformance/run-engine.sh LIBRARY REPORTS
#
# LIBRARY is libmargen.so, built with `cargo build --release -p margen` (target/release/libmargen.so). Each language's
# report is written to REPORTS/<language>.txt. Rust's runner is a test of the margen crate
# (crates/margen/tests/conformance.rs): run `MARGEN_CONFORMANCE_REPORT=REPORTS/rust.txt cargo test --release -p margen`
# first, then `check.py --engine REPORTS` checks that every supported language ran every case.
#
# Every language runs even when an earlier one fails; the exit status is 1 if any failed. Needs a C and a C++ compiler,
# Python 3.9 or newer and Bun 1.1 or newer.
set -u
[ $# -eq 2 ] || { echo "usage: conformance/run-engine.sh LIBRARY REPORTS" >&2; exit 2; }
here=$(cd "$(dirname "$0")/.." && pwd)
library=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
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
run c sh -c "sh '$here/c/test/run.sh' '$library' && cp '$here/c/build/conformance.txt' '$reports/c.txt'"
run cpp sh -c "sh '$here/cpp/test/run.sh' '$library' && cp '$here/cpp/build/conformance.txt' '$reports/cpp.txt'"
# Only the suite: the package's own tests (test_dom.py) check what the test double counts.
# PYTHONMALLOC=malloc and the fault handler: a write past the end of a ctypes buffer (a struct declared smaller than the
# engine's) is invisible under pymalloc, which pads blocks, and aborts with "double free or corruption" under malloc.
run python sh -c "cd '$here/python' && PYTHONMALLOC=malloc PYTHONFAULTHANDLER=1 MARGEN_LIBRARY='$library' \
    MARGEN_CONFORMANCE_REPORT='$reports/python.txt' python3 -X faulthandler -m unittest discover -s tests -p 'test_conformance.py'"
run bun sh -c "MARGEN_LIBRARY='$library' MARGEN_CONFORMANCE_REPORT='$reports/bun.txt' bun '$here/js/test/conformance.mjs'"
exit $failed
