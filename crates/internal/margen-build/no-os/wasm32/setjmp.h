// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// <setjmp.h> for wasm32-unknown-unknown, for which picolibc's has no jmp_buf; libpng and libjpeg report errors with it.
// WebAssembly code cannot save its registers: clang (with -mllvm -wasm-enable-sjlj) turns setjmp and longjmp into
// WebAssembly exceptions, and its run-time support (__wasm_setjmp and __wasm_longjmp, which a program for this target
// links) keeps the four words below.

#ifndef MARGEN_WASM32_SETJMP_H
#define MARGEN_WASM32_SETJMP_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void* invocation;
    unsigned label;
    void* environment;
    int value;
} jmp_buf[1];

int setjmp(jmp_buf) __attribute__((__returns_twice__));
void longjmp(jmp_buf, int) __attribute__((__noreturn__));

#ifdef __cplusplus
}
#endif

#endif
