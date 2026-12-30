#!/bin/bash -eu
# OSS-Fuzz build script for Margen. OSS-Fuzz sets CC, CXX, CFLAGS and CXXFLAGS (the sanitizer and the coverage
# instrumentation for libFuzzer) and the Rust flags; the engine's C++ is compiled by the cc crate from those, the Rust
# fuzz targets by cargo-fuzz. This does what scripts/gha-build/security.sh does, which is what has been run.
cd "$SRC/margen"

# The engine is built without C++ exceptions and RTTI, and with the C++ library of the system (not LLVM's libc++).
export CXXFLAGS="${CXXFLAGS//-stdlib=libc++/} -fno-sanitize=vptr -fno-sanitize-recover=undefined"
export CFLAGS="${CFLAGS//-stdlib=libc++/} -fno-sanitize-recover=undefined"

cd fuzz
cargo fuzz build -O --debug-assertions

for target in $(sed -n 's/^name = "\(.*\)"$/\1/p' Cargo.toml | grep -v '^margen-fuzz$'); do
  cp "target/x86_64-unknown-linux-gnu/release/$target" "$OUT/"
  # The committed corpus is the seed corpus; the dictionary and limits are what scripts/gha-build/security.sh uses.
  (cd "corpus/$target" && zip -qj "$OUT/${target}_seed_corpus.zip" ./*)
  case "$target" in
    html_*|xml_*) cp dictionaries/html.dict "$OUT/$target.dict" ;;
    *)            cp dictionaries/css.dict "$OUT/$target.dict" ;;
  esac
  printf '[libfuzzer]\nmax_len = 65536\ntimeout = 30\nrss_limit_mb = 4096\n' > "$OUT/$target.options"
done
