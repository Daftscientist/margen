#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
#
# Builds and runs the C examples against the Margen library: sh examples/c/run.sh LIBRARY [OUTPUT_DIR]
#
# LIBRARY is libmargen.so, built with `cargo build --release -p margen` (target/release/libmargen.so). What each example
# prints goes to OUTPUT_DIR/<example>.txt (default: examples/c/build/output). Needs a C11 compiler with POSIX threads.
# Every example runs even when an earlier one fails; the exit status is 1 if any failed.
set -u
[ $# -ge 1 ] || { echo "usage: sh examples/c/run.sh LIBRARY [OUTPUT_DIR]" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
. "$here/../lib.sh"
root=$here/../..
library=$(absolute_path "$1")
out=${2:-$here/build/output}
mkdir -p "$here/build"
failed=0
for source in "$here"/*.c; do
    name=$(basename "$source" .c)
    # -pedantic and -Werror: the examples are plain C11 and compile without a warning.
    if ${CC:-cc} -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic \
        -I"$root/crates/margen/include" -I"$root/crates/domtree/webapi" -I"$root/crates/markdom/webapi" -I"$root/crates/svgdom/webapi" \
        -I"$root/crates/cssstyle/webapi" -I"$root/crates/boxlayout/webapi" \
        -I"$root/crates/animtimeline/webapi" -I"$root/crates/loader/include" -I"$root/crates/internal/margen-abi/include" \
        -o "$here/build/$name" "$source" "$library" -lpthread -Wl,-rpath,"$(dirname "$library")"; then
        run_example "$out" c "$name" "$here/build/$name"
    else
        failed=1
        echo "c/$name: did not compile"
    fi
done
exit $failed
