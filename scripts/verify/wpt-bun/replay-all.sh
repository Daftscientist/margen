#!/bin/sh
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
#
# Builds the trace replayers of Python, Rust, C and C++ and replays every trace through them
# (docs/TESTING.md, "One test suite, five languages"):
#
#   scripts/verify/wpt-bun/replay-all.sh LIBRARY TRACES OUT [PAGES]
#   scripts/verify/wpt-bun/replay-all.sh --build LIBRARY        only build the replayers
#
# LIBRARY is libmargen.so (cargo build --release -p margen), TRACES the directory of traces that the Bun part of
# scripts/verify/wpt.py wrote (--traces), OUT the results (replay.py's replay.tsv, summary.json, mismatches.txt) and
# the replayers' build, unless REPLAYERS, in the environment, names another directory for that: replayers that --build
# left there are used as they are (they find LIBRARY where it was then). PAGES optionally names a file listing the pages to replay. Run from the repository's root; needs
# a C and a C++ compiler, Python 3.9 or newer, and cargo. Exit status 1 when a replayer did not build or any language
# differs from Bun.
set -eu
usage() { echo "usage: replay-all.sh LIBRARY TRACES OUT [PAGES] | REPLAYERS=DIR replay-all.sh --build LIBRARY" >&2; exit 2; }
only_build=
if [ "${1:-}" = --build ]; then
  [ $# = 2 ] && [ -n "${REPLAYERS:-}" ] || usage
  only_build=1; shift
else
  [ $# -ge 3 ] || usage
fi
root=$(pwd)
library=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
traces=${2:-}
out=${3:-}
pages=${4:-}
build=${REPLAYERS:-$out/build}
mkdir -p "$build"
build=$(cd "$build" && pwd)
here=$root/scripts/verify/wpt-bun

build_replayers() {
python3 "$here/replaygen.py" "$build"

includes="-I$root/crates/margen/include -I$root/crates/margen/webapi -I$root/crates/domtree/webapi \
  -I$root/crates/markdom/webapi -I$root/crates/svgdom/webapi -I$root/crates/cssstyle/webapi -I$root/crates/boxlayout/webapi -I$root/crates/animtimeline/webapi -I$root/crates/loader/include -I$root/crates/internal/margen-abi/include \
  -I$root/bindings/c/test -I$build"
cc=${CC:-cc}
cxx=${CXX:-c++}
# shellcheck disable=SC2086
$cc -std=c11 -O2 -Wall -Wextra -Wno-unused-function $includes -o "$build/replay-c" \
  "$root/bindings/c/tests/replay/replay.c" "$library" -lm -Wl,-rpath,"$(dirname "$library")"
# shellcheck disable=SC2086
$cxx -std=c++20 -O1 -Wall -Wextra -Wno-unused-function $includes -o "$build/replay-cpp" \
  "$root/bindings/cpp/tests/replay/replay.cpp" "$library" -Wl,-rpath,"$(dirname "$library")"
# Rust: a package of its own on the margen crate. Its manifest is written here, because it is a test tool of this script
# and not one of the repository's crates, which each have a place in the workspace, the crate list and the licence table.
# It is built with the repository's lock file, into its target directory, so that the crates already built for libmargen
# are reused.
mkdir -p "$build/rust"
cat > "$build/rust/Cargo.toml" <<END
[package]
name = "margen-replay"
version = "0.0.0"
edition = "2021"
publish = false

[[bin]]
name = "margen-replay"
path = "$root/bindings/rust/tests/replay/main.rs"

[dependencies]
margen = { path = "$root/crates/margen" }
# The exact number, not one next to it: the clock adds up the steps it was moved by.
serde_json = { version = "1", features = ["float_roundtrip"] }

[workspace]
END
cp "$root/Cargo.lock" "$build/rust/"
MARGEN_REPLAY_CALLS=$build/rust_calls.rs cargo build --release --quiet \
  --manifest-path "$build/rust/Cargo.toml" --target-dir "$root/target"
cp "$root/target/release/margen-replay" "$build/replay-rust"
touch "$build/complete"
}

if [ -n "$only_build" ]; then rm -f "$build/complete"; build_replayers; exit 0; fi
[ -n "${REPLAYERS:-}" ] && [ -f "$build/complete" ] || build_replayers

# Python's calls go through the package's compiled module where Python's headers are installed, and through ctypes elsewhere.
sh "$root/bindings/python/native/build.sh" || echo "replay: Python goes through ctypes"
set -- --traces "$traces" --out "$out" \
  --replayer "python=env PYTHONPATH=$root/bindings/python/src MARGEN_LIBRARY=$library python3 $root/bindings/python/tests/replay/replay.py" \
  --replayer "rust=$build/replay-rust" \
  --replayer "c=$build/replay-c" \
  --replayer "cpp=$build/replay-cpp"
[ -z "$pages" ] || set -- "$@" --pages "$pages"
python3 "$here/replay.py" "$@"
