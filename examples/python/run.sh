#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
#
# Runs the Python examples against the Margen library: sh examples/python/run.sh LIBRARY [OUTPUT_DIR]
#
# LIBRARY is libmargen.so, built with `cargo build --release -p margen` (target/release/libmargen.so). What each example
# prints goes to OUTPUT_DIR/<example>.txt (default: examples/python/build/output). Needs Python 3.9 or newer. The
# package is used from bindings/python/src, as `import margen` finds it through PYTHONPATH; installed, it needs neither
# variable but MARGEN_LIBRARY. Every example runs even when an earlier one fails; the exit status is 1 if any failed.
set -u
[ $# -ge 1 ] || { echo "usage: sh examples/python/run.sh LIBRARY [OUTPUT_DIR]" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
. "$here/../lib.sh"
library=$(absolute_path "$1")
out=${2:-$here/build/output}
export MARGEN_LIBRARY=$library PYTHONPATH=$here/../../bindings/python/src PYTHONDONTWRITEBYTECODE=1
mkdir -p "$out" && out=$(cd "$out" && pwd) || exit 2
cd "$here" || exit 2
failed=0
for source in "$here"/*.py; do
    name=$(basename "$source" .py)
    [ "$name" = common ] && continue
    run_example "$out" python "$name" python3 "$source"
done
exit $failed
