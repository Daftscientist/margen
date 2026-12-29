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
# Python's tests run twice: with the package's compiled module (python/native) and through ctypes alone. At the end the cost
# of calls on the engine is measured and written to REPORTS/bench/engine.md, next to that of the packages in
# <repository>/.compare/bindings if there are any (the workflow puts an earlier commit's there when asked).
#
# Every language runs even when an earlier one fails; the exit status is 1 if any failed. Needs a C and a C++ compiler,
# Python 3.10 or newer with its headers, Bun 1.1 or newer, tsc and mypy. Node, Go, .NET and Swift run too when their toolchains are installed (the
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
# The TypeScript types and the Python type stubs.
run types sh "$here/types/check.sh" --require
run c sh -c "sh '$here/c/test/run.sh' '$library' && cp '$here/c/build/conformance.txt' '$reports/c.txt' \
    && cp '$here/c/build/web-conformance.txt' '$reports/c-web.txt'"
run cpp sh -c "sh '$here/cpp/test/run.sh' '$library' && cp '$here/cpp/build/conformance.txt' '$reports/cpp.txt' \
    && cp '$here/cpp/build/web-conformance.txt' '$reports/cpp-web.txt'"
run rust sh -c "sh '$here/rust/test/run.sh' '$target' && cp '$here/rust/build/web-conformance.txt' '$reports/rust-web.txt'"
# The suite, then the threads and semantics tests (they use only what the library and the test double share), then the
# tests of the whole API (test_web.py), which only the engine has; not test_dom.py, whose tests look at what the test double counts.
# PYTHONMALLOC=malloc and the fault handler: a write past the end of a ctypes buffer (a struct declared smaller than the
# engine's) is invisible under pymalloc, which pads blocks, and aborts with "double free or corruption" under malloc.
run python-native sh "$here/python/native/build.sh"
python_tests() {
    cd "$here/python" || return 1
    export MARGEN_NATIVE="$1" MARGEN_LIBRARY="$library" PYTHONMALLOC=malloc PYTHONFAULTHANDLER=1
    export MARGEN_CONFORMANCE_REPORT="$reports/python.txt" MARGEN_WEB_CONFORMANCE_REPORT="$reports/python-web.txt"
    for tests in test_conformance test_threads test_semantics test_web_conformance test_web test_native; do
        python3 -X faulthandler -m unittest discover -s tests -p "$tests.py" || return 1
    done
    # Geometry (geometry.json), animations (animations.json) and loading (loading/), which only the engine has.
    for tests in engine_geometry engine_animations engine_loading; do
        python3 -X faulthandler "tests/$tests.py" || return 1
    done
}
in_a_shell() { (python_tests "$1"); }
run python in_a_shell 1
run python-ctypes in_a_shell 0
run bun sh -c "MARGEN_LIBRARY='$library' MARGEN_CONFORMANCE_REPORT='$reports/bun.txt' bun '$here/js/test/conformance.mjs' \
    && MARGEN_LIBRARY='$library' bun '$here/js/test/bun.test.mjs' \
    && MARGEN_LIBRARY='$library' bun '$here/js/test/semantics.test.mjs' \
    && MARGEN_LIBRARY='$library' bun '$here/js/test/web.test.mjs' \
    && MARGEN_LIBRARY='$library' MARGEN_WEB_CONFORMANCE_REPORT='$reports/bun-web.txt' bun '$here/js/test/web-conformance.mjs'"

# Geometry (geometry.json), which only the engine has: the test double has no layout. Python ran them above, and Rust
# runs them in crates/margen/tests/geometry.rs.
geometry=$here/conformance/geometry.json
include="-I$here/../crates/margen/include -I$here/../crates/margen/webapi -I$here/../crates/domtree/webapi -I$here/../crates/markdom/webapi -I$here/../crates/svgdom/webapi"
include="$include -I$here/../crates/cssstyle/webapi -I$here/../crates/boxlayout/webapi -I$here/../crates/animtimeline/webapi -I$here/../crates/loader/include -I$here/../crates/internal/margen-abi/include"
warnings="-O1 -g -Wall -Wextra -Werror -pedantic"
link="'$library' -lpthread -Wl,-rpath,'$(dirname "$library")'"
run "c geometry" sh -c "\${CC:-cc} -std=c11 $warnings $include -o '$here/c/build/geometry' '$here/c/test/geometry.c' $link \
    && '$here/c/build/geometry' '$geometry'"
run "c++ geometry" sh -c "\${CXX:-c++} -std=c++20 $warnings $include -o '$here/cpp/build/geometry' '$here/cpp/test/geometry.cpp' $link \
    && '$here/cpp/build/geometry' '$geometry'"
run "bun geometry" sh -c "MARGEN_LIBRARY='$library' bun '$here/js/test/geometry.mjs'"

# Animations (animations.json), which only the engine has too. Python ran them above, and Rust runs them in
# crates/margen/tests/web_animations.rs.
animations=$here/conformance/animations.json
run "c animations" sh -c "\${CC:-cc} -std=c11 $warnings $include -o '$here/c/build/animations' '$here/c/test/animations.c' $link -lm \
    && '$here/c/build/animations' '$animations'"
run "c++ animations" sh -c "\${CXX:-c++} -std=c++20 $warnings $include -o '$here/cpp/build/animations' '$here/cpp/test/animations.cpp' $link \
    && '$here/cpp/build/animations' '$animations'"
run "bun animations" sh -c "MARGEN_LIBRARY='$library' bun '$here/js/test/animations.mjs'"

# Loading (the page in loading/, and hooks that answer later, fail or never answer), which only the engine has. Python loaded
# it above, and Rust loads it in crates/margen/tests/loading.rs.
site=$here/conformance/loading
run "c loading" sh -c "\${CC:-cc} -std=c11 $warnings $include -o '$here/c/build/loading' '$here/c/test/loading.c' $link \
    && '$here/c/build/loading' '$site'"
run "c++ loading" sh -c "\${CXX:-c++} -std=c++20 $warnings $include -o '$here/cpp/build/loading' '$here/cpp/test/loading.cpp' $link \
    && '$here/cpp/build/loading' '$site'"
run "bun loading" sh -c "MARGEN_LIBRARY='$library' bun '$here/js/test/loading.mjs'"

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

# Last, when nothing else runs: what a call costs, on this machine.
compare=$here/../.compare/bindings
mkdir -p "$reports/bench"
if [ -d "$compare" ]; then set -- --compare "$compare"; else set --; fi
run bench sh -c 'out=$1; shift; python3 "$@" > "$out"; status=$?; cat "$out"; exit $status' sh "$reports/bench/engine.md" "$here/bench.py" --engine "$library" "$@"
exit $failed
