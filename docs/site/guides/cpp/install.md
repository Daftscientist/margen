---
title: Install
group: Start
order: 1
summary: Get Margen running with C++ and CMake.
short: Margen is not published yet, so build it once from source. Then collect it into one folder and give that folder to CMake.
search: vcpkg, conan, package, download
---

You need Linux on a 64-bit Intel or AMD computer, a C++20 compiler and [Rust](https://rustup.rs) for the build.

## 1. Get the tools

```sh
sudo apt install clang-20 lld-20 pkg-config libglib2.0-dev \
  libicu-dev libharfbuzz-dev libxml2-dev
```

## 2. Build Margen

```sh
git clone https://github.com/Daftscientist/margen ~/margen
cd ~/margen
cargo build --release -p margen
python3 distribution/package.py sdk --output sdk \
  --target x86_64-unknown-linux-gnu \
  --library target/release/libmargen.so
```

The first build takes a while. The folder in `sdk` now has the library and its headers.

## 3. Write a CMake file

{{file cmake/CMakeLists.txt}}

## 4. Build your program

```sh
cmake -B build -DCMAKE_PREFIX_PATH=$(echo ~/margen/sdk/margen-*/)
cmake --build build
./build/hello
```

Next, [write that program](quickstart.md).
