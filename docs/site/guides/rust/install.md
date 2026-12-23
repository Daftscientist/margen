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

```sh
sudo apt install clang-20 lld-20 pkg-config libglib2.0-dev \
  libicu-dev libharfbuzz-dev libxml2-dev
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
