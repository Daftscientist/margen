#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Builds webleaf, every feature on, for targets with no operating system and for other processors and byte orders.
# This is what "independent of the operating system and the processor" means for the crate; it needs the targets
# installed (`rustup target add ...`). It only builds: the tests run on the machine you are on.
#
#   compare/check-targets.sh
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
for target in thumbv7em-none-eabi aarch64-unknown-none wasm32-unknown-unknown x86_64-pc-windows-msvc \
              aarch64-apple-darwin s390x-unknown-linux-gnu; do
  printf '%s: ' "$target"
  cargo check -q --lib --target "$target" --features experimental && echo ok
done
