/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/htmlparse.h: the C functions of the . crate.
 *
 * WebKit's HTML tokenizer (shim/htmlparse_ffi.cpp). Tokens are copied into plain data. The tokenizer
 * normally gets its state switches (script, style, RCDATA elements, plaintext) from the tree builder; this
 * crate applies the same switches on start tags so raw-text elements tokenize correctly without one.
 *
 * Text crosses as UTF-8. A token and its strings belong to the token list and live until
 * margen_html_tokens_free(). Every function runs on the engine thread.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_HTMLPARSE_H
#define MARGEN_HTMLPARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/* Opaque handles. The C++ that implements these functions defines the structs. */
typedef struct margen_html_tokens margen_html_tokens;

/* An attribute of a start tag. */
typedef struct margen_html_attr {
    const char* name;
    size_t name_len;
    const char* value;
    size_t value_len;
} margen_html_attr;

/* One token, as margen_html_tokens_at() returns it. */
typedef struct margen_html_token {
    /* 1 DOCTYPE, 2 start tag, 3 end tag, 4 comment, 5 characters, 6 end of file, 7 processing instruction (target in name, data in data). */
    uint32_t kind;
    uint32_t self_closing;
    uint32_t force_quirks;
    uint32_t has_public_id;
    uint32_t has_system_id;
    uint32_t reserved;
    /*
     * How much of the input the tokenizer had read when it gave this token, in UTF-16 code units. Text directly before the
     * end tag of a raw text element (script, style, title, ...) is given out after that end tag's name and one more
     * character were read, because only then is it known to be the end tag; src/lib.rs corrects for it.
     */
    size_t end;
    /* The tag or doctype name. */
    const char* name;
    size_t name_len;
    /* The characters, the comment text, or a DOCTYPE's public id. */
    const char* data;
    size_t data_len;
    /* A DOCTYPE's system id. */
    const char* system_id;
    size_t system_id_len;
    const margen_html_attr* attrs;
    size_t attr_count;
} margen_html_token;

/* ==== Functions ============================================================================================= */

margen_html_tokens* margen_html_tokenize(const char* bytes, size_t len);

size_t margen_html_tokens_len(const margen_html_tokens* list);

const margen_html_token* margen_html_tokens_at(const margen_html_tokens* list, size_t index);

void margen_html_tokens_free(margen_html_tokens* list);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_HTMLPARSE_H */
