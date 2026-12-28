---
title: Install
group: Start
order: 1
summary: Get Margen running with C.
short: Margen is not published yet, so build it once from source. Then collect it into one folder and give that folder to your compiler.
search: gcc, clang, pkg-config, linker, package, download
---

You need Linux on a 64-bit Intel or AMD computer, a C11 compiler and [Rust](https://rustup.rs) for the build.

## 1. Get the tools

On Ubuntu 24.04:

```sh
sudo apt install build-essential clang-20 lld-20 pkg-config \
  libicu-dev libharfbuzz-dev libxml2-dev libfontconfig-dev \
  libfreetype-dev libexpat1-dev zlib1g-dev libpng-dev \
  libjpeg-turbo8-dev libwebp-dev liblcms2-dev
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

Next, [write your first program](quickstart.md).
