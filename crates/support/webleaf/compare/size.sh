#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# What each webleaf feature adds to a release program: builds the probes in examples/size/ with size-optimised,
# link-time-optimised, stripped settings and prints their sizes in bytes, with the baseline's subtracted.
#
#   compare/size.sh
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
export CARGO_PROFILE_RELEASE_OPT_LEVEL=s CARGO_PROFILE_RELEASE_LTO=true CARGO_PROFILE_RELEASE_STRIP=true
export CARGO_PROFILE_RELEASE_PANIC=abort CARGO_PROFILE_RELEASE_CODEGEN_UNITS=1
cargo build -q --release -p webleaf --examples
dir="$(cargo metadata --format-version 1 --no-deps | python3 -c 'import json,sys; print(json.load(sys.stdin)["target_directory"])')/release/examples"
base=$(stat -c %s "$dir/size_baseline")
echo "baseline program: $base bytes"
for f in encoding url unicode fonts; do
  size=$(stat -c %s "$dir/size_$f")
  echo "$f: $size bytes, $((size - base)) added"
done
