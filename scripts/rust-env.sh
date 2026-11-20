#!/usr/bin/env bash
# Source this: puts the project-local Rust toolchain (third_party/rust) on PATH.
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export RUSTUP_HOME="$ROOT/third_party/rust/rustup" CARGO_HOME="$ROOT/third_party/rust/cargo"
export PATH="$CARGO_HOME/bin:$PATH"
