#!/bin/sh
# Builds the web suite as a Rust program and runs it on the engine: rust/test/run.sh [TARGET]
#
# TARGET is the folder where cargo builds (default: target). After `cargo build --release -p margen` the engine there is
# used as it is, and only the program is compiled. The program is written from the shared cases into rust/build
# (../../conformance/web_cases.py), with a manifest of its own beside it: it is a test tool, not one of the repository's
# crates. The report goes to rust/build/web-conformance.txt and is checked with check.py. The shared suite itself,
# cases.json, is run by a test of the margen crate, crates/margen/tests/conformance.rs.
set -eu
[ $# -le 1 ] || { echo "usage: rust/test/run.sh [TARGET]" >&2; exit 2; }
here=$(cd "$(dirname "$0")/.." && pwd)
root=$(cd "$here/../.." && pwd)
target=$(cd "${1:-$root/target}" && pwd)
build=$here/build
mkdir -p "$build/src"
python3 "$here/../conformance/web_cases.py" rust "$build/src/main.rs"
cat > "$build/Cargo.toml" <<END
[package]
name = "margen-web-suite"
version = "0.0.0"
edition = "2021"
publish = false

[dependencies]
margen = { path = "$root/crates/margen" }

[workspace]
END
cp "$root/Cargo.lock" "$build/"
cd "$root"   # cargo reads .cargo/config.toml from the current directory
cargo build --release --quiet --manifest-path "$build/Cargo.toml" --target-dir "$target"
MARGEN_WEB_CONFORMANCE_REPORT=$build/web-conformance.txt "$target/release/margen-web-suite"
python3 "$here/../conformance/check.py" --web rust "$build/web-conformance.txt"
