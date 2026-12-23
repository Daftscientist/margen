---
title: CMake
group: C++ and Margen
order: 2
summary: Add Margen to a CMake project.
short: Find the package, then link one target. It brings the headers and the library.
search: find_package, target_link_libraries, CMakeLists.txt
---

{{file cmake/CMakeLists.txt}}

## Tell CMake where it is

Pass the folder as `CMAKE_PREFIX_PATH`. [Install](install.md) shows how to make that folder.

## The two targets

- `margen::margen_cxx` is for C++, and asks for C++20.
- `margen::margen` is the C interface below it.

## Without CMake

`lib/pkgconfig` has a file for `pkg-config`, named `margen`.
