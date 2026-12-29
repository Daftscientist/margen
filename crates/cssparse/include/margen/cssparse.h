/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/cssparse.h: the C functions of the . crate.
 *
 * WebCore's CSS tokenizer and parser: tokens, property values, declaration blocks, selector lists and
 * stylesheets, serialized the way CSSOM serializes them (shim/cssparse_ffi.cpp).
 *
 * Text crosses as UTF-8. Strings returned as `char*` are allocated by this crate; free them with
 * margen_css_string_free(). Strings returned as `const char*` belong to the token list or rule list they
 * come from and live until it is freed. Every function runs on the engine thread.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_CSSPARSE_H
#define MARGEN_CSSPARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/* Opaque handles. The C++ that implements these functions defines the structs. */
typedef struct margen_css_tokens margen_css_tokens;
typedef struct margen_css_rules margen_css_rules;

/* One token, as margen_css_tokens_at() returns it. Its strings belong to the token list. */
typedef struct margen_css_token {
    /* WebCore::CSSParserTokenType. */
    uint32_t kind;
    /* The code unit of a delimiter token, else 0. */
    uint32_t delimiter;
    /* 0 integer, 1 number (number, percentage and dimension tokens). */
    uint32_t number_kind;
    /* 0 none, 1 plus, 2 minus. */
    uint32_t sign;
    /* 0 id, 1 unrestricted (hash tokens). */
    uint32_t hash_kind;
    uint32_t reserved;
    double number;
    /* The UTF-8 value (identifier, string, url, function name, ...). */
    const char* text;
    size_t text_len;
    /* The UTF-8 unit of a dimension token. */
    const char* unit;
    size_t unit_len;
} margen_css_token;

/* ==== Functions ============================================================================================= */

margen_css_tokens* margen_css_tokenize(const char* utf8, size_t len);

size_t margen_css_tokens_len(const margen_css_tokens* list);

const margen_css_token* margen_css_tokens_at(const margen_css_tokens* list, size_t index);

void margen_css_tokens_free(margen_css_tokens* list);

/* Frees a string returned (as char*) by a margen_css_* function. */
void margen_css_string_free(char* string);

/*
 * Parse `value` as the value of `property` and return its serialization, or null when it does not parse.
 */
char* margen_css_parse_value(const char* property, size_t property_len, const char* value, size_t value_len, size_t* out_len);

/*
 * Parse a declaration list and return it serialized (`color: red; margin: 0px;`), or null when nothing parsed.
 */
char* margen_css_parse_declarations(const char* css, size_t len, size_t* out_len);

/*
 * Parse a selector list and return its serialization (`a > b, c`), or null when it is invalid.
 */
char* margen_css_parse_selector_list(const char* css, size_t len, size_t* out_len);

/*
 * Parse a style sheet and describe its rules, as one list: a rule, then the rules inside it (margen_css_rules_depth()), then the next.
 *
 * WebKit's StyleSheetContents keeps four groups: leading @layer statements, @import rules, @namespace rules, then every other rule. Their
 * concatenation (ruleCount()/ruleAt()) is the sheet's rule list in source order, which the parser's placement rules guarantee: a valid @import comes only
 * after @charset and leading @layer statements, a valid @namespace only after those and imports, and a misplaced @import or @namespace is dropped by the
 * parser exactly as in the engine (CSS Cascade 4 / CSS Namespaces). The sheet is created without a loader client, so StyleRuleImport::requestStyleSheet
 * returns before fetching: imports are reported, never loaded. @charset is not a rule in WebKit's model (it only selects the encoding) and is not reported.
 */
margen_css_rules* margen_css_parse_stylesheet(const char* css, size_t len);

size_t margen_css_rules_len(const margen_css_rules* rules);

uint32_t margen_css_rules_type(const margen_css_rules* rules, size_t index);

/* How many rules rule `index` is inside of: 0 for a rule of the sheet itself. */
uint32_t margen_css_rules_depth(const margen_css_rules* rules, size_t index);

const char* margen_css_rules_selector(const margen_css_rules* rules, size_t index, size_t* len);

const char* margen_css_rules_declarations(const margen_css_rules* rules, size_t index, size_t* len);

/* `field`: 0 the URL of an @import, 1 the prefix and 2 the URI of an @namespace, 3 the prelude of an at-rule. */
const char* margen_css_rules_field(const margen_css_rules* rules, size_t index, uint32_t field, size_t* len);

/*
 * Layer names of rule `index`: the count, each name's segment count, and one segment. `margen_css_rules_has_import_layer` tells an @import without a layer
 * from one with the anonymous `layer` (both have no segments).
 */
size_t margen_css_rules_layer_count(const margen_css_rules* rules, size_t index);

uint32_t margen_css_rules_has_import_layer(const margen_css_rules* rules, size_t index);

size_t margen_css_rules_layer_segment_count(const margen_css_rules* rules, size_t index, size_t layer);

const char* margen_css_rules_layer_segment(const margen_css_rules* rules, size_t index, size_t layer, size_t segment, size_t* len);

void margen_css_rules_free(margen_css_rules* rules);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_CSSPARSE_H */
