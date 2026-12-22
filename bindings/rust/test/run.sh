#!/bin/sh
# Builds the web suite as a Rust program and runs it on the engine: rust/test/run.sh TARGET
#
# TARGET is the folder where cargo put the margen crate (target/release, after `cargo build --release -p margen`). The
# program is compiled with rustc against that build of the crate: it is not a package of the workspace, because it is
# written from the shared cases into rust/build (../../conformance/web_cases.py). The report goes to
# rust/build/web-conformance.txt and is checked with check.py. The shared suite itself, cases.json, is run by a test of the
# margen crate, crates/margen/tests/conformance.rs.
set -eu
[ $# -eq 1 ] || { echo "usage: rust/test/run.sh TARGET" >&2; exit 2; }
here=$(cd "$(dirname "$0")/.." && pwd)
target=$(cd "$1" && pwd)
build=$here/build
mkdir -p "$build"
python3 "$here/../conformance/web_cases.py" rust "$build/web.rs"
rustc --edition 2021 -O -D warnings --extern margen="$target/libmargen.rlib" -L dependency="$target/deps" -o "$build/web" "$build/web.rs"
MARGEN_WEB_CONFORMANCE_REPORT=$build/web-conformance.txt "$build/web"
python3 "$here/../conformance/check.py" --web rust "$build/web-conformance.txt"
