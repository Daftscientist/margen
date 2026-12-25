#!/bin/sh
# Builds the C test double and runs the Python tests against it, the shared conformance suite among them: test/run.sh
# Needs Python 3.9 or newer and a C compiler. With Python's headers (python3-dev) the package's compiled module is built too
# (native/build.sh), and the tests run twice: with it, and through ctypes alone. NATIVE=0 leaves it out, NATIVE=1 fails
# without it.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
report=$here/build/conformance.txt
cd "$here"
rm -f "$report"
compiled=$here/src/margen/_native.abi3.so
native=${NATIVE:-}
if [ -z "$native" ]; then
    # Only a CPython of 3.10 or later with the interpreter lock loads the module.
    native=$(python3 -c 'import os, sys, sysconfig
print(int(sys.version_info >= (3, 10) and not sysconfig.get_config_var("Py_GIL_DISABLED")
          and os.path.isfile(os.path.join(sysconfig.get_path("include"), "Python.h"))))')
fi
if [ "$native" = 1 ]; then
    sh "$here/native/build.sh" >/dev/null
    echo "python: with the compiled module"
    MARGEN_NATIVE=1 python3 -m unittest discover -s tests
    echo "python: through ctypes alone"
else
    rm -f "$compiled"
    echo "python: the compiled module is not built here"
fi
MARGEN_NATIVE=0 MARGEN_CONFORMANCE_REPORT=$report python3 -m unittest discover -s tests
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
    if [ "$native" = 1 ]; then
        # The compiled module under them too: what it does wrong with its own memory shows here.
        CFLAGS="-O1 -g -fsanitize=$sanitize -fno-omit-frame-pointer -fno-sanitize-recover=all" sh "$here/native/build.sh" >/dev/null
    fi
    status=0
    LD_PRELOAD=$runtime ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 MARGEN_TESTDOUBLE=$sanitized \
        python3 -m unittest discover -s tests || status=$?
    [ "$native" != 1 ] || sh "$here/native/build.sh" >/dev/null
    [ "$status" = 0 ] || exit "$status"
else
    echo "python: the sanitizers are not available with this compiler; the run under them is skipped" >&2
fi
