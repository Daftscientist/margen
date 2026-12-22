#!/bin/sh
# Runs the Swift tests against the C test double, which this builds, or against the real library (MARGEN_LIBRARY names
# libmargen.so, built from the margen crate): test/run.sh
# Needs a Swift toolchain (5.7 or newer) and a C compiler.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
td=$here/../testdouble
lib=${MARGEN_LIBRARY:-$("$td/build.sh")}
lib=$(cd "$(dirname "$lib")" && pwd)/$(basename "$lib")
# The linker looks for -lmargen; the test double stands in for it.
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
case $(uname -s) in
Darwin) ext=dylib; path_var=DYLD_LIBRARY_PATH ;;
*) ext=so; path_var=LD_LIBRARY_PATH ;;
esac
ln -s "$lib" "$tmp/libmargen.$ext"
cd "$here"
report=$here/.build/conformance.txt
rm -f "$report"
if [ -n "${MARGEN_LIBRARY:-}" ]; then
    # The real library: the thread tests and the cost of a call (see conformance/run-engine.sh for why not the rest).
    env "$path_var=$tmp${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" swift test --filter 'ThreadTests|AsyncTests' \
        -Xcc "-I$td/include" -Xlinker "-L$tmp" -Xlinker "-rpath" -Xlinker "$tmp"
    exit $?
fi
env "$path_var=$tmp${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" MARGEN_CONFORMANCE_REPORT="$report" \
    swift test -Xcc "-I$td/include" -Xlinker "-L$tmp" -Xlinker "-rpath" -Xlinker "$tmp"
python3 "$here/../conformance/check.py" swift "$report"
