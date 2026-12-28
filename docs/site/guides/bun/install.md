---
title: Install
group: Start
order: 1
summary: Get Margen running with Bun.
short: Margen is not published yet, so build it once from source. Then link the package into your project.
search: npm, bun add, node_modules, Cannot find package margen, package, MARGEN_LIBRARY, the Margen library could not be loaded, libmargen.so: cannot open shared object file: No such file or directory
---

You need Linux on a 64-bit Intel or AMD computer, Bun 1.1 or newer, and [Rust](https://rustup.rs).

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
```

The first build takes a while. Later ones are quick.

## 3. Link the package

```sh
export MARGEN_LIBRARY=$HOME/margen/target/release/libmargen.so
(cd ~/margen/bindings/js && bun link)
mkdir -p ~/hello && cd ~/hello
bun link margen
```

Set `MARGEN_LIBRARY` again in each new terminal.

## 4. Try it

```sh
bun -e 'console.log(new (require("margen").Window)().innerWidth)'
```

It prints `1280`, the width of a window you did not size.

Next, [write your first program](quickstart.md).
