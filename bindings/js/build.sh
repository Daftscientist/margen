#!/bin/sh
# Builds the addon, build/margen.node, with a C compiler (no node-gyp needed):
#
#   build.sh                      against the library found by MARGEN_LIB_DIR / MARGEN_INCLUDE_DIR
#   build.sh --testdouble         against the C test double in ../testdouble (what the tests use)
#
# Environment:
#   MARGEN_INCLUDE_DIR   the directory that holds margen/dom.h        (default: the test double's include/ with --testdouble)
#   MARGEN_LIB_DIR       the directory that holds the shared library  (default: the test double's build/ with --testdouble)
#   MARGEN_LIB_NAME      the library's name for the linker, without lib and .so   (default: margen)
#   NODE_INCLUDE_DIR     where node_api.h is; when missing, addon/napi_compat.h declares Node-API itself
#   CC                   the C compiler (default: cc)
#
# Prints the path of the addon. To build with node-gyp instead, see binding.gyp.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
td=$here/../testdouble
lib_name=${MARGEN_LIB_NAME:-margen}
if [ "${1:-}" = "--testdouble" ]; then
    lib_file=$("$td/build.sh")
    MARGEN_LIB_DIR=$(dirname "$lib_file")
    MARGEN_INCLUDE_DIR=$td/include
    lib_name=margen_testdouble
fi
: "${MARGEN_INCLUDE_DIR:?set MARGEN_INCLUDE_DIR (or use --testdouble)}"
: "${MARGEN_LIB_DIR:?set MARGEN_LIB_DIR (or use --testdouble)}"

out=$here/build
mkdir -p "$out"
case $(uname -s) in
Darwin) shared="-dynamiclib -undefined dynamic_lookup" ;;   # the Node-API symbols come from the node binary
*) shared="-shared" ;;
esac
node_include=""
if [ -n "${NODE_INCLUDE_DIR:-}" ]; then node_include="-I$NODE_INCLUDE_DIR"; fi

# The test double's real name is libmargen_testdouble; rpath lets node find it without LD_LIBRARY_PATH.
${CC:-cc} -std=c11 -O1 -g -fPIC $shared -fvisibility=hidden -Wall -Wextra -Werror \
    -I"$here/addon" -I"$MARGEN_INCLUDE_DIR" $node_include \
    -o "$out/margen.node" "$here/addon/addon.c" "$here/addon/node_runtime.c" "$here/addon/dom_addon.c" "$here/addon/window_addon.c" \
    -L"$MARGEN_LIB_DIR" -l"$lib_name" -Wl,-rpath,"$MARGEN_LIB_DIR" -lpthread
echo "$out/margen.node"
