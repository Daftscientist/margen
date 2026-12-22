#!/bin/sh
# Builds the test double as a shared library: build.sh [output-dir]  (default: ./build next to this script).
# Prints the path of the library. Needs only a C compiler (cc).
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=${1:-$here/build}
mkdir -p "$out"
case $(uname -s) in
Darwin) lib=libmargen_testdouble.dylib ;;
MINGW*|MSYS*|CYGWIN*) lib=margen_testdouble.dll ;;
*) lib=libmargen_testdouble.so ;;
esac
# SANITIZE=address (or address,undefined) builds it with the sanitizers, for runs under python or another host that is not
# itself built with them: the host must load the sanitizer's runtime first (python/test/run.sh does, with LD_PRELOAD).
flags=
[ -z "${SANITIZE:-}" ] || [ "$SANITIZE" = none ] || flags="-fsanitize=$SANITIZE -fno-omit-frame-pointer -fno-sanitize-recover=all"
${CC:-cc} -std=c11 -O1 -g -fPIC -shared -fvisibility=hidden -Wall -Wextra -Werror $flags \
    -I"$here/include" -o "$out/$lib" "$here/margen_testdouble.c" -lpthread
echo "$out/$lib"
