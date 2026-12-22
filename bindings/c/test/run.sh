#!/bin/sh
# Builds the C conformance runner and runs the shared suite with it: c/test/run.sh [LIBRARY]
#
# LIBRARY is the shared library to test, libmargen.so (the real engine) or, by default, the C test double, which this
# builds. The runner is compiled against the real headers (crates/*/include and the generated crates/*/webapi), which
# the test double implements a subset of. The report goes to c/build/conformance.txt and is checked with check.py.
# Needs a C11 compiler with POSIX threads.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
root=$here/../..
library=${1:-$(sh "$here/../testdouble/build.sh")}
library=$(cd "$(dirname "$library")" && pwd)/$(basename "$library")
build=$here/build
mkdir -p "$build"
${CC:-cc} -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic \
    -I"$root/crates/margen/include" -I"$root/crates/domtree/webapi" -I"$root/crates/markdom/webapi" \
    -I"$root/crates/cssstyle/webapi" -I"$root/crates/internal/margen-abi/include" \
    -o "$build/conformance" "$here/test/conformance.c" "$library" -lpthread -Wl,-rpath,"$(dirname "$library")"
MARGEN_CONFORMANCE_REPORT=$build/conformance.txt "$build/conformance" "$here/../conformance/cases.json"
python3 "$here/../conformance/check.py" c "$build/conformance.txt"
