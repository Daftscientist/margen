# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Source me:  . scripts/env.sh
# Sets compiler, linker, ccache and a RAM-aware job count for this project.

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")/.." && pwd)"
export PROJECT_ROOT

# Compiler: clang-20 where installed, plain clang otherwise.
if command -v clang-20 >/dev/null 2>&1; then
  export CC="${CC:-clang-20}" CXX="${CXX:-clang++-20}" LLVM_BIN="${LLVM_BIN:-/usr/lib/llvm-20/bin}"
else
  export CC="${CC:-clang}" CXX="${CXX:-clang++}" LLVM_BIN="${LLVM_BIN:-$(dirname "$(command -v clang)")}"
fi
# Pass to CMake as -DCMAKE_{EXE,SHARED,MODULE}_LINKER_FLAGS="$LLD_FLAGS"
export LLD_FLAGS="--ld-path=$LLVM_BIN/ld.lld"

# A caller may share one cache between checkouts (set CCACHE_DIR and CCACHE_BASEDIR so absolute paths match).
export CCACHE_DIR="${CCACHE_DIR:-$PROJECT_ROOT/build/.ccache}"
export CCACHE_MAXSIZE="${CCACHE_MAXSIZE:-2G}"

# Parallel compile jobs: about 1.5 GB per job, counting available RAM plus half of free swap.
if [ -z "${JOBS:-}" ]; then
  avail_kb=$(awk '/MemAvailable/{a=$2} /SwapFree/{s=$2} END{printf "%d", a + s/2}' /proc/meminfo)
  by_mem=$(( avail_kb / 1572864 ))
  cores=$(nproc)
  JOBS=$(( by_mem < cores ? by_mem : cores ))
  [ "$JOBS" -lt 1 ] && JOBS=1
fi
export JOBS
echo "env: root=$PROJECT_ROOT CC=$CC jobs=$JOBS ccache=$CCACHE_MAXSIZE"
