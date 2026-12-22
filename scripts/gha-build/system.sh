#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# The toolchain of a runner that builds the crates for a system other than Linux: what .depot/cargo.Dockerfile is for Linux.
# macOS and Windows have no container image to run the build in, so the `system` job of
# .github/workflows/remote-build.yml installs the same things on the runner itself, and then runs the same loop
# (scripts/gha-build/crates.sh).
#
#   system.sh setup macos|windows   install clang, the libraries the crates link and sccache, and export the settings
#                                   the build needs (CC, CXX, PKG_CONFIG_PATH, LIBCLANG_PATH, WORK, SCCACHE_DIR, JOBS)
#
# macOS: Homebrew's LLVM 20 (the version of the Linux image) with the system's libc++, and Homebrew's libraries.
# Windows: MSYS2's CLANG64 environment, which has clang, libc++ and every library as packages, with Rust's
# x86_64-pc-windows-gnullvm target, whose C++ ABI is the one clang uses on every other system. WebKit's branches for
# Microsoft's compiler are not in the crates, so the MSVC target is not one they can be built for.
set -euo pipefail

export_env() { echo "$1=$2" >> "${GITHUB_ENV:-/dev/null}"; export "$1=$2"; }
add_path() { echo "$1" >> "${GITHUB_PATH:-/dev/null}"; export PATH="$1:$PATH"; }

setup_macos() {
  local brew_prefix llvm paths="" keg
  export HOMEBREW_NO_AUTO_UPDATE=1 HOMEBREW_NO_INSTALL_CLEANUP=1 HOMEBREW_NO_INSTALLED_DEPENDENTS_CHECK=1
  brew install -q llvm@20 pkgconf sccache glib icu4c harfbuzz libxml2 libpng jpeg-turbo webp little-cms2 \
    fontconfig freetype expat zlib
  brew_prefix=$(brew --prefix)
  llvm=$(brew --prefix llvm@20)
  export_env CC "$llvm/bin/clang"
  export_env CXX "$llvm/bin/clang++"
  export_env LIBCLANG_PATH "$llvm/lib"
  # Libraries that macOS also has are not linked into Homebrew's prefix, so pkg-config is told where they are.
  for keg in icu4c libxml2 expat zlib jpeg-turbo; do
    paths="$paths:$(brew --prefix "$keg")/lib/pkgconfig"
  done
  export_env PKG_CONFIG_PATH "${paths#:}:$brew_prefix/lib/pkgconfig:$brew_prefix/share/pkgconfig"
  export_env JOBS "$(sysctl -n hw.ncpu)"
}

setup_windows() {
  local root=/c/msys64 package packages=()
  for package in clang lld pkgconf sccache glib2 icu harfbuzz libxml2 libpng libjpeg-turbo libwebp lcms2 fontconfig \
    freetype expat zlib; do
    packages+=("mingw-w64-clang-x86_64-$package")
  done
  "$root/usr/bin/pacman.exe" -Sy --noconfirm --needed --disable-download-timeout "${packages[@]}"
  add_path 'C:\msys64\clang64\bin'
  export_env CC clang
  export_env CXX clang++
  export_env LIBCLANG_PATH 'C:\msys64\clang64\bin'
  export_env PKG_CONFIG_PATH 'C:\msys64\clang64\lib\pkgconfig;C:\msys64\clang64\share\pkgconfig'
  export_env JOBS "$NUMBER_OF_PROCESSORS"
  rustup toolchain install stable-x86_64-pc-windows-gnullvm --profile minimal --force-non-host
  rustup default stable-x86_64-pc-windows-gnullvm
}

setup() {
  local work
  case "$1" in macos|windows) "setup_$1" ;; *) echo "::error::unknown system '$1'"; exit 2 ;; esac
  work="${RUNNER_TEMP:-/tmp}/margen-work"
  mkdir -p "$work/out" "$work/sccache"
  export_env WORK "$work"
  # The compiler cache is one directory, saved and restored as one archive: fetching thousands of objects one by one
  # from the cache service is slower than compiling many of them.
  export_env SCCACHE_DIR "$work/sccache"
  export_env SCCACHE_CACHE_SIZE 2G
  "$CXX" --version
  rustc --version
}

case "${1:-}" in
  setup) setup "${2:?macos or windows}" ;;
  *) sed -n '4,20p' "$0" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
