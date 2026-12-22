#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
#
# Runs the Bun examples against the Margen library: sh examples/bun/run.sh LIBRARY [OUTPUT_DIR]
#
# LIBRARY is libmargen.so, built with `cargo build --release -p margen` (target/release/libmargen.so). What each example
# prints goes to OUTPUT_DIR/<example>.txt (default: examples/bun/build/output). Needs Bun 1.1 or newer. The package is
# used from bindings/js: `import ... from "margen"` finds it in node_modules, where this script links it; installed
# from npm, it needs only MARGEN_LIBRARY. Every example runs even when an earlier one fails; the exit status is 1 if any
# failed.
set -u
[ $# -ge 1 ] || { echo "usage: sh examples/bun/run.sh LIBRARY [OUTPUT_DIR]" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
. "$here/../lib.sh"
library=$(absolute_path "$1")
out=${2:-$here/build/output}
export MARGEN_LIBRARY=$library
mkdir -p "$here/node_modules"
ln -sfn ../../../bindings/js "$here/node_modules/margen"
mkdir -p "$out" && out=$(cd "$out" && pwd) || exit 2
cd "$here" || exit 2
failed=0
for source in "$here"/*.mjs; do
    name=$(basename "$source" .mjs)
    case $name in common | threads_worker) continue ;; esac
    run_example "$out" bun "$name" bun "$source"
done
exit $failed
