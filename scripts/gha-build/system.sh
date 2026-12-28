#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# The toolchain of a runner that builds the crates for something other than Linux: what .depot/cargo.Dockerfile is for
# Linux. macOS and Windows have no container image to run the build in, so the `system` job of
# .github/workflows/remote-build.yml installs the same things on the runner itself, and then runs the same loop
# (scripts/gha-build/crates.sh). The builds for targets with no operating system run the same way, on an Ubuntu runner.
#
#   system.sh setup SYSTEM   SYSTEM: macos, windows, thumbv7em-none-eabihf or wasm32-unknown-unknown. Installs clang, the
#                            libraries the crates use and sccache, and exports the settings the build needs (CC, CXX,
#                            LIBCLANG_PATH, pkg-config's, WORK, SCCACHE_DIR, JOBS; TARGET and the target's compiler flags
#                            with no operating system)
#
# macOS: Homebrew's LLVM 20 (the version of the Linux image) with the system's libc++, and Homebrew's libraries.
# Windows: MSYS2's CLANG64 environment, which has clang, libc++ and every library as packages, with Rust's
# x86_64-pc-windows-gnullvm target, whose C++ ABI is the one clang uses on every other system. WebKit's branches for
# Microsoft's compiler are not in the crates, so the MSVC target is not one they can be built for.
# No operating system: clang 20 for the target, with Ubuntu's packages for the rest. The C++ library is libc++, whose
# headers are the same for every target; crates/internal/margen-build/no-os/ configures it for a target without a system and
# gives it threads from the platform host. The C library's headers are picolibc's. The crates also include the headers of
# the libraries they use (ICU, HarfBuzz, FreeType, the image codecs, ...). Only headers are used, because only Rust
# libraries are built, not programs: a program for such a target links those libraries built for it (docs/PLATFORMS.md).
set -euo pipefail

export_env() { echo "$1=$2" >> "${GITHUB_ENV:-/dev/null}"; export "$1=$2"; }
add_path() { echo "$1" >> "${GITHUB_PATH:-/dev/null}"; export PATH="$1:$PATH"; }

setup_macos() {
  local brew_prefix llvm paths="" keg
  export HOMEBREW_NO_AUTO_UPDATE=1 HOMEBREW_NO_INSTALL_CLEANUP=1 HOMEBREW_NO_INSTALLED_DEPENDENTS_CHECK=1
  brew install -q llvm@20 pkgconf sccache icu4c harfbuzz libxml2 libpng jpeg-turbo webp little-cms2 \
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
  for package in clang lld llvm-tools pkgconf sccache icu harfbuzz harfbuzz-icu libxml2 libpng libjpeg-turbo libwebp lcms2 \
    fontconfig freetype expat zlib; do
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
  # The crates' C++ has functions that call C++ of crates above them, or of none, and that nothing is expected to reach. On
  # Linux and macOS the linker drops those functions and then does not ask for what they call. The linker for Windows drops
  # them too, but asks first, so here it is told to go on, for the test programs and for libmargen; a program that did call
  # one would crash. Users need the same setting (docs/PLATFORMS.md, "The linker option on Windows"). The examples in the
  # documentation are programs too, which rustdoc links with flags of its own.
  export_env CARGO_TARGET_X86_64_PC_WINDOWS_GNULLVM_RUSTFLAGS "-Clink-arg=-Wl,-Xlink=/force:unresolved"
  export_env CARGO_TARGET_X86_64_PC_WINDOWS_GNULLVM_RUSTDOCFLAGS "-Clink-arg=-Wl,-Xlink=/force:unresolved"
}

setup_no_os() {
  local target=$1 llvm=/usr/lib/llvm-20 libc=/usr/lib/picolibc/arm-none-eabi/include no_os=$PWD/crates/internal/margen-build/no-os
  local headers=$RUNNER_TEMP/margen-headers sccache version package name flags cflags cxxflags
  sudo apt-get update -qq
  sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends clang-20 llvm-20 libclang-20-dev \
    libc++-20-dev picolibc-arm-none-eabi pkg-config libicu-dev libharfbuzz-dev libxml2-dev libpng-dev \
    libjpeg-turbo8-dev libwebp-dev liblcms2-dev libfontconfig-dev libfreetype-dev libexpat1-dev zlib1g-dev
  # The same sccache as the Linux image's.
  version=$(sed -n 's/^ARG SCCACHE_VERSION=//p' .depot/cargo.Dockerfile)
  sccache=sccache-$version-x86_64-unknown-linux-musl
  mkdir -p "$RUNNER_TEMP/sccache-download"
  curl -fsSL "https://github.com/mozilla/sccache/releases/download/$version/$sccache.tar.gz" | tar xz -C "$RUNNER_TEMP/sccache-download"
  sudo install "$RUNNER_TEMP/sccache-download/$sccache/sccache" /usr/local/bin/sccache
  rustup target add "$target"

  # The libraries' headers in a directory of their own, because /usr/include also has the C library of this machine, and
  # pkg-config files that name that directory and nothing to link.
  mkdir -p "$headers/include" "$headers/pkgconfig"
  for name in unicode harfbuzz libxml2 fontconfig freetype2 webp png.h pngconf.h pnglibconf.h jpeglib.h jmorecfg.h jerror.h \
    jconfig.h lcms2.h lcms2_plugin.h expat.h expat_external.h expat_config.h zlib.h zconf.h; do
    if [ -e "/usr/include/$name" ]; then ln -sfn "/usr/include/$name" "$headers/include/$name"
    else ln -sfn "/usr/include/x86_64-linux-gnu/$name" "$headers/include/$name"; fi
    [ -e "$headers/include/$name" ] || { echo "::error::no header $name in the packages"; exit 1; }
  done
  for package in icu-uc icu-i18n harfbuzz:harfbuzz harfbuzz-icu:harfbuzz libxml-2.0:libxml2 fontconfig \
    freetype2:freetype2 libpng libjpeg libwebp libwebpdemux lcms2 expat zlib; do
    name=${package%%:*}
    printf 'Name: %s\nDescription: the headers only\nVersion: %s\nCflags: -I%s\n' "$name" \
      "$(pkg-config --modversion "$name")" "$headers/include$(sed -n 's#^[^:]*:#/#p' <<< "$package")" > "$headers/pkgconfig/$name.pc"
  done
  export_env PKG_CONFIG_LIBDIR "$headers/pkgconfig"
  export_env PKG_CONFIG_ALLOW_CROSS 1

  flags=-nostdlibinc
  case "$target" in
    # picolibc is told the byte order, which it derives from the processor on the ones it knows. libpng and libjpeg report
    # errors with setjmp, which clang makes from WebAssembly's exceptions.
    wasm32*) flags="$flags -D__IEEE_LITTLE_ENDIAN -mexception-handling -mllvm -wasm-enable-sjlj -isystem $no_os/wasm32" ;;
  esac
  cflags="$flags -isystem $libc -isystem $headers/include"
  cxxflags="$flags -nostdinc++ -isystem $no_os/include -isystem $llvm/include/c++/v1"
  cxxflags="$cxxflags -isystem $PWD/crates/internal/margen-platform/include -isystem $libc -isystem $headers/include"
  export_env "CFLAGS_${target//-/_}" "$cflags"
  export_env "CXXFLAGS_${target//-/_}" "$cxxflags"
  export_env TARGET "$target"
  export_env CC clang-20
  export_env CXX clang++-20
  export_env LIBCLANG_PATH "$llvm/lib"
  export_env JOBS "$(nproc)"
}

setup() {
  local work
  case "$1" in
    macos|windows) "setup_$1" ;;
    thumbv7em-none-eabihf|wasm32-unknown-unknown) setup_no_os "$1" ;;
    *) echo "::error::unknown system '$1'"; exit 2 ;;
  esac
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
  setup) setup "${2:?a system}" ;;
  *) sed -n '4,13p' "$0" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
