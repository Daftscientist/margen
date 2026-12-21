#!/bin/sh
# Builds the C test double and prints the per-call costs of the JavaScript package: bench/bench.sh [node|bun|all]
# Node uses the Node-API addon and Bun uses bun:ffi. A runtime that is not installed is skipped.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
which=${1:-all}
lib=$("$here/../testdouble/build.sh")
if [ "$which" = all ] || [ "$which" = node ]; then
    if command -v node >/dev/null 2>&1; then
        "$here/build.sh" --testdouble >/dev/null
        MARGEN_NODE_ADDON=$here/build/margen.node node --expose-gc "$here/bench/bench.mjs"
    else
        echo "node is not installed: skipped" >&2
    fi
fi
if [ "$which" = all ] || [ "$which" = bun ]; then
    if command -v bun >/dev/null 2>&1; then
        MARGEN_LIBRARY=$lib bun "$here/bench/bench.mjs"
    else
        echo "bun is not installed: skipped" >&2
    fi
fi
