#!/bin/sh
# Builds the C test double, the addon and the test-only addon, then runs the tests: test/run.sh [node|bun|all]
#
#   node   the Node-API addon backend under Node: the package's own tests, then the shared conformance suite
#   bun    the bun:ffi backend under Bun: the shared conformance suite, the package's own tests, and a `bun build --compile`
#   all    both (the default; a runtime that is not installed is skipped with a message)
#
# Needs a C compiler, and node (18 or newer) and/or bun (1.1 or newer).
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
conformance=$here/../conformance
td=$here/../testdouble
which=${1:-all}
report_dir=$here/build/reports
mkdir -p "$report_dir"
lib=$("$td/build.sh")
failed=0

run_node() {
    "$here/build.sh" --testdouble >/dev/null
    ${CC:-cc} -std=c11 -O1 -g -fPIC -shared -fvisibility=hidden -Wall -Wextra -Werror \
        -I"$here/addon" -I"$td/include" ${NODE_INCLUDE_DIR:+-I"$NODE_INCLUDE_DIR"} \
        -o "$here/build/testdouble.node" "$here/test/testdouble_addon.c" "$here/addon/node_runtime.c" \
        -L"$(dirname "$lib")" -lmargen_testdouble -Wl,-rpath,"$(dirname "$lib")" -lpthread
    export MARGEN_NODE_ADDON=$here/build/margen.node MARGEN_TESTDOUBLE_ADDON=$here/build/testdouble.node
    node --expose-gc --test "$here/test/dom.test.js"
    MARGEN_CONFORMANCE_REPORT=$report_dir/node.txt node --expose-gc "$here/test/conformance.mjs"
    python3 "$conformance/check.py" node "$report_dir/node.txt"
}

run_bun() {
    export MARGEN_LIBRARY=$lib
    # The struct layouts bun:ffi uses match the C headers (a struct that is too small corrupts memory in the engine).
    python3 "$here/../layout/check.py" --languages js --require-bun
    bun "$here/test/bun.test.mjs"
    MARGEN_CONFORMANCE_REPORT=$report_dir/bun.txt bun "$here/test/conformance.mjs"
    python3 "$conformance/check.py" bun "$report_dir/bun.txt"
}

case $which in
node) run_node ;;
bun) run_bun ;;
all)
    if command -v node >/dev/null 2>&1; then run_node || failed=1; else echo "node is not installed: skipped"; fi
    if command -v bun >/dev/null 2>&1; then run_bun || failed=1; else echo "bun is not installed: skipped"; fi
    ;;
*) echo "usage: test/run.sh [node|bun|all]" >&2; exit 2 ;;
esac
exit $failed
