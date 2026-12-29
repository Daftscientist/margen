#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
#
# Builds and runs the C++ examples against the Margen library: sh examples/cpp/run.sh LIBRARY [OUTPUT_DIR]
#
# LIBRARY is libmargen.so, built with `cargo build --release -p margen` (target/release/libmargen.so). What each example
# prints goes to OUTPUT_DIR/<example>.txt (default: examples/cpp/build/output). Needs a C++20 compiler with POSIX threads.
# Every example runs even when an earlier one fails; the exit status is 1 if any failed.
set -u
[ $# -ge 1 ] || { echo "usage: sh examples/cpp/run.sh LIBRARY [OUTPUT_DIR]" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
. "$here/../lib.sh"
root=$here/../..
library=$(absolute_path "$1")
out=${2:-$here/build/output}
mkdir -p "$here/build"
failed=0
for source in "$here"/*.cpp; do
    name=$(basename "$source" .cpp)
    # -pedantic and -Werror: the examples are plain C++20 and compile without a warning.
    if ${CXX:-c++} -std=c++20 -O1 -g -Wall -Wextra -Werror -pedantic \
        -I"$root/crates/margen/include" -I"$root/crates/margen/webapi" -I"$root/crates/domtree/webapi" \
        -I"$root/crates/markdom/webapi" -I"$root/crates/svgdom/webapi" -I"$root/crates/cssstyle/webapi" -I"$root/crates/boxlayout/webapi" \
        -I"$root/crates/animtimeline/webapi" -I"$root/crates/loader/include" -I"$root/crates/internal/margen-abi/include" \
        -o "$here/build/$name" "$source" "$library" -lpthread -Wl,-rpath,"$(dirname "$library")"; then
        run_example "$out" cpp "$name" "$here/build/$name"
    else
        failed=1
        echo "cpp/$name: did not compile"
    fi
done
exit $failed
