#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# Source this: puts the project Rust toolchain on PATH.
# Preferred: the project-local toolchain in third_party/rust (a symlink to the main checkout's copy in worktrees).
# Fallback: the user's rustup install (~/.rustup, ~/.cargo) when the project-local one is missing or incomplete,
# so new worktrees never fail with a rustup "no toolchain" error.
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [ -d "$ROOT/third_party/rust/rustup/toolchains" ] && [ -x "$ROOT/third_party/rust/cargo/bin/cargo" ]; then
  export RUSTUP_HOME="$ROOT/third_party/rust/rustup" CARGO_HOME="$ROOT/third_party/rust/cargo"
elif [ -d "$HOME/.rustup/toolchains" ] && [ -x "$HOME/.cargo/bin/cargo" ]; then
  export RUSTUP_HOME="$HOME/.rustup" CARGO_HOME="$HOME/.cargo"
else
  echo "rust-env.sh: no Rust toolchain found (third_party/rust or ~/.rustup)" >&2
  return 1 2>/dev/null || exit 1
fi
export PATH="$CARGO_HOME/bin:$PATH"
