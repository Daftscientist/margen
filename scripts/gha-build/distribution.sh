#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# The checks of a release that need the engine's toolchain but not the engine. The Distribution workflow runs them in the image of
# docker/cargo.Dockerfile. They take minutes and change no file of the checkout.
#
#   1. distribution/release.json lists every system library that libmargen links (distribution/libraries.py says how that is seen
#      without a build)
#   2. That check does fail when a library is missing from the list
#   3. The two crates that a release publishes compile. They are the workspace's sources without the engine
#      (distribution/package.py rust), so a change to those sources can break them
set -euo pipefail
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

echo "--- the libraries that the crates link"
python3 distribution/libraries.py declared

echo "--- the same with FreeType and brotli taken off the list, which has to fail"
mkdir "$work/tools"
cp distribution/*.py "$work/tools/"
python3 - "$work/tools/release.json" <<'PYTHON'
import json, sys
config = json.load(open("distribution/release.json"))
for library in ("freetype", "brotli"):
    del config["bundled_libraries"][library]
json.dump(config, open(sys.argv[1], "w"))
PYTHON
if MARGEN_ROOT=$PWD python3 "$work/tools/libraries.py" declared > "$work/log" 2>&1; then
  echo "::error::libraries.py accepted libraries that release.json does not list"; exit 1
fi
cat "$work/log"
for library in libfreetype libbrotlidec libbrotlicommon; do
  grep -q "^\(libraries.py: \)\?$library .* is linked, and release.json does not list it" "$work/log" ||
    { echo "::error::libraries.py failed, but not because of $library"; exit 1; }
done
echo "The check fails for a library that is not listed, as it should."

echo "--- the crates as they are published"
# The first check ran the build scripts, which wrote the crates' declarations of the C functions. There is no SDK here: the crates
# get the digest of an empty file, and DOCS_RS makes their build script leave the library out. `cargo check` does not link.
target=x86_64-unknown-linux-gnu
version=$(python3 -c 'import tomllib; print(tomllib.load(open("Cargo.toml", "rb"))["workspace"]["package"]["version"])')
built=${CARGO_TARGET_DIR:-target}/declared-libraries/release/build
mkdir "$work/archives"
touch "$work/archives/margen-$version-$target.tar.gz"
python3 distribution/package.py rust --tag "test-v$version" --commit 0000000000000000000000000000000000000000 --archives "$work/archives" \
  --ffi-abi "$(find "$built" -path '*/margen-abi*/out/ffi.rs' | head -1)" --ffi-window "$(find "$built" -path '*/margen[-/]*/out/ffi.rs' ! -path '*/margen-[a-z]*' | head -1)" \
  --output "$work/crates"
DOCS_RS=1 CARGO_TARGET_DIR=$work/target cargo check --all-targets --manifest-path "$work/crates/Cargo.toml"
