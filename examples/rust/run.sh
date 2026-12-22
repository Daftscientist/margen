#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
#
# Builds and runs the Rust examples: sh examples/rust/run.sh [OUTPUT_DIR]
#
# What each example prints goes to OUTPUT_DIR/<example>.txt (default: examples/rust/build/output). Needs a Rust
# toolchain and what the engine's build needs (CONTRIBUTING.md; docs/INSTALL.md for a prebuilt engine). Every example
# runs even when an earlier one fails; the exit status is 1 if any failed.
set -u
here=$(cd "$(dirname "$0")" && pwd)
. "$here/../lib.sh"
out=${1:-$here/build/output}
mkdir -p "$out" && out=$(cd "$out" && pwd) || exit 2
cd "$here" || exit 2
cargo build --release -p margen-examples || exit 1
failed=0
for source in "$here"/src/bin/*.rs; do
    name=$(basename "$source" .rs)
    run_example "$out" rust "$name" cargo run --quiet --release -p margen-examples --bin "$name"
done
exit $failed
