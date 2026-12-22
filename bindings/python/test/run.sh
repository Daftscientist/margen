#!/bin/sh
# Builds the C test double and runs the Python tests against it, the shared conformance suite among them: test/run.sh
# Needs Python 3.9 or newer and a C compiler.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
report=$here/build/conformance.txt
cd "$here"
rm -f "$report"
MARGEN_CONFORMANCE_REPORT=$report python3 -m unittest discover -s tests
python3 "$here/../conformance/check.py" python "$report"
# The ctypes structs match the C headers (a struct that is too small corrupts memory in the engine).
python3 "$here/../layout/check.py" --languages python

# The same tests with the C test double built under AddressSanitizer and UndefinedBehaviorSanitizer, when the compiler has
# them: the interpreter itself is not instrumented, so its runtime is preloaded and leak reports (Python keeps memory
# until exit) are off. SANITIZE=none skips this run.
sanitize=${SANITIZE:-address,undefined}
runtime=$(${CC:-cc} -print-file-name=libasan.so)
if [ "$sanitize" != none ] && [ -f "$runtime" ]; then
    echo "python: again, with the test double under $sanitize"
    sanitized=$(SANITIZE=$sanitize sh "$here/../testdouble/build.sh" "$here/build/sanitized")
    LD_PRELOAD=$runtime ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 MARGEN_TESTDOUBLE=$sanitized \
        python3 -m unittest discover -s tests
else
    echo "python: the sanitizers are not available with this compiler; the run under them is skipped" >&2
fi
