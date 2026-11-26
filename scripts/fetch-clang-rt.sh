#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# Sanitizer runtimes for clang-20 without installing system packages: download the libclang-rt-20-dev .deb,
# unpack it under third_party/clang-rt and assemble a private clang resource dir (use with -resource-dir).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
D="$ROOT/third_party/clang-rt"
RES="$D/resource"
if [ ! -f "$RES/lib/linux/libclang_rt.asan-x86_64.a" ] || [ ! -d "$RES/include/sanitizer" ]; then
  mkdir -p "$D/dl" "$D/x" "$RES"
  ( cd "$D/dl" && apt-get download libclang-rt-20-dev >/dev/null )
  dpkg -x "$D"/dl/libclang-rt-20-dev_*.deb "$D/x"
  # merged include dir: compiler headers plus the sanitizer headers the runtime package ships
  rm -rf "$RES/include"; mkdir -p "$RES/include"
  for f in /usr/lib/llvm-20/lib/clang/20/include/* "$D"/x/usr/lib/llvm-20/lib/clang/20/include/*; do ln -sfn "$f" "$RES/include/$(basename "$f")"; done
  ln -sfn "$D/x/usr/lib/llvm-20/lib/clang/20/lib" "$RES/lib"
  ln -sfn "$D/x/usr/lib/llvm-20/lib/clang/20/share" "$RES/share"
fi
echo "$RES"
