#!/bin/sh
# Builds the C test double (or takes the real library: MARGEN_LIBRARY), the addon and the test-only addon, then runs the
# tests: test/run.sh [node|bun|all]. Against the real library the Node run is the shared suite, the thread tests and the
# promise tests (the other tests count what only the test double has).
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
lib=$("$td/build.sh")   # not used with MARGEN_LIBRARY, but cheap
failed=0

run_node() {
    if [ -n "${MARGEN_LIBRARY:-}" ]; then
        # The addon and the test addon link the real library (its name is libmargen); the declarations are the test
        # double's, which are the part of the real ABI that the package uses.
        MARGEN_LIB_DIR=$(dirname "$MARGEN_LIBRARY") MARGEN_INCLUDE_DIR=$td/include "$here/build.sh" >/dev/null
        link_dir=$(dirname "$MARGEN_LIBRARY"); link_name=margen
        only='--test-name-pattern=release.on.another.thread|worker.threads|listener.runs.on.the.thread|an.Async.variant|calls.run.in.the.order|runAsync|what.a.call.costs'
    else
        "$here/build.sh" --testdouble >/dev/null
        link_dir=$(dirname "$lib"); link_name=margen_testdouble
        only=
    fi
    ${CC:-cc} -std=c11 -O1 -g -fPIC -shared -fvisibility=hidden -Wall -Wextra -Werror \
        -I"$here/addon" -I"$td/include" ${NODE_INCLUDE_DIR:+-I"$NODE_INCLUDE_DIR"} \
        -o "$here/build/testdouble.node" "$here/test/testdouble_addon.c" "$here/addon/node_runtime.c" \
        -L"$link_dir" -l"$link_name" -Wl,-rpath,"$link_dir" -lpthread
    export MARGEN_NODE_ADDON=$here/build/margen.node MARGEN_TESTDOUBLE_ADDON=$here/build/testdouble.node
    # shellcheck disable=SC2086
    node --expose-gc --test $only "$here/test/dom.test.js"
    if [ -z "${MARGEN_LIBRARY:-}" ]; then
        MARGEN_CONFORMANCE_REPORT=$report_dir/node.txt node --expose-gc "$here/test/conformance.mjs"
        python3 "$conformance/check.py" node "$report_dir/node.txt"
    fi
}

run_bun() {
    export MARGEN_LIBRARY=${MARGEN_LIBRARY:-$lib}
    # The struct layouts bun:ffi uses match the C headers (a struct that is too small corrupts memory in the engine).
    python3 "$here/../layout/check.py" --languages js --require-bun
    bun "$here/test/bun.test.mjs"
    bun "$here/test/semantics.test.mjs"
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
