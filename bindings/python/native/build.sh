#!/bin/sh
# Compiles margen._native, the part of the Python package that is C (native.c says what it is for): native/build.sh [DIRECTORY]
#
# Writes _native.abi3.so into DIRECTORY (default: the package itself, src/margen) and prints its path. The package works without
# it, through ctypes and more slowly. One build serves CPython 3.10 and later; the free-threaded build of Python does not
# load it. Needs a C compiler and Python's headers (python3-dev). It does not need libmargen: the module takes the C
# functions from the library that the package opens.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
crates=$here/../../../crates
out=${1:-$here/../src/margen}
python=${PYTHON:-python3}
include=$("$python" -c 'import sysconfig; print(sysconfig.get_path("include"))')
[ -f "$include/Python.h" ] || { echo "native/build.sh: $include/Python.h is missing (install python3-dev)" >&2; exit 1; }
mkdir -p "$out"
flags="-shared -fPIC"
[ "$(uname)" != Darwin ] || flags="-bundle -undefined dynamic_lookup"
# shellcheck disable=SC2086
${CC:-cc} -std=gnu11 ${CFLAGS:--O2} -Wall -Wextra -Werror -fvisibility=hidden $flags \
    -I"$include" -I"$here" -I"$crates/margen/include" -I"$crates/domtree/webapi" -I"$crates/markdom/webapi" \
    -I"$crates/cssstyle/webapi" -I"$crates/internal/margen-abi/include" \
    -o "$out/_native.abi3.so" "$here/native.c" ${LDFLAGS:-}
echo "$out/_native.abi3.so"
