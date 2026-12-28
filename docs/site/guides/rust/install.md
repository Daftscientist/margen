---
title: Install
group: Start
order: 1
summary: Add Margen to a Rust project.
short: Margen is not on crates.io yet, so clone it and add it to your project by path.
search: cargo add, Cargo.toml, crate, package
---

You need Linux on a 64-bit Intel or AMD computer and [Rust](https://rustup.rs).

## 1. Get the tools

On Ubuntu 24.04:

```sh
sudo apt install build-essential clang-20 lld-20 pkg-config \
  libicu-dev libharfbuzz-dev libxml2-dev libfontconfig-dev \
  libfreetype-dev libexpat1-dev zlib1g-dev libpng-dev \
  libjpeg-turbo8-dev libwebp-dev liblcms2-dev
```

## 2. Get Margen

```sh
git clone https://github.com/Daftscientist/margen ~/margen
```

## 3. Add it to your project

```sh
cargo new ~/hello && cd ~/hello
cargo add margen --path ~/margen/crates/margen
export CC=clang-20 CXX=clang++-20
cargo build
```

The first build compiles all of Margen and takes a while. Later ones are quick.

Next, [write your first program](quickstart.md).
