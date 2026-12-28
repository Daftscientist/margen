---
title: Install
group: Start
order: 1
summary: Get Margen running with Python.
short: Margen is not published yet, so build it once from source. Then tell Python where it is.
search: pip, venv, ModuleNotFoundError: No module named margen, wheel, package, LibraryNotFoundError, MARGEN_LIBRARY, could not load the Margen library, libmargen.so: cannot open shared object file: No such file or directory
---

You need Linux on a 64-bit Intel or AMD computer, Python 3.9 or newer, and [Rust](https://rustup.rs).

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

## 3. Point Python at it

```sh
export MARGEN_LIBRARY=$HOME/margen/target/release/libmargen.so
export PYTHONPATH=$HOME/margen/bindings/python/src
```

Set this again in each new terminal.

## 4. Try it

```sh
python3 -c "import margen; print(margen.Window().inner_width)"
```

It prints `1280`, the width of a window you did not size.

Next, [write your first program](quickstart.md).
