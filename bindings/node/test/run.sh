#!/bin/sh
# Builds the C test double, the addon and the test-only addon, then runs the tests: test/run.sh
# Needs node (18 or newer) and a C compiler.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
"$here/build.sh" --testdouble >/dev/null
td=$here/../testdouble
lib_dir=$td/build
${CC:-cc} -std=c11 -O1 -g -fPIC -shared -fvisibility=hidden -Wall -Wextra -Werror \
    -I"$here/addon" -I"$td/include" ${NODE_INCLUDE_DIR:+-I"$NODE_INCLUDE_DIR"} \
    -o "$here/build/testdouble.node" "$here/test/testdouble_addon.c" "$here/addon/node_runtime.c" \
    -L"$lib_dir" -lmargen_testdouble -Wl,-rpath,"$lib_dir" -lpthread
MARGEN_NODE_ADDON=$here/build/margen.node MARGEN_TESTDOUBLE_ADDON=$here/build/testdouble.node \
    exec node --expose-gc --test "$here/test/dom.test.js"
