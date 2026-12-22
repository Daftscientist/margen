/*
 * A small JSON reader for the conformance runners of C and C++ (bindings/conformance/cases.json). It reads a whole
 * document into a tree; strings are UTF-8 and keep embedded NULs (they carry their length). Not a general-purpose
 * parser: it trusts its input, which the suite's checker has validated, and stops the program on a syntax error.
 *
 * Header-only, C99 and C++.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#ifndef MARGEN_TEST_JSON_H
#define MARGEN_TEST_JSON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum json_kind { JSON_NULL, JSON_BOOL, JSON_NUMBER, JSON_STRING, JSON_ARRAY, JSON_OBJECT } json_kind;

typedef struct json {
    json_kind kind;
    bool boolean;
    double number;
    char* string; /* JSON_STRING: UTF-8, NUL terminated, may contain NULs */
    size_t length; /* JSON_STRING: bytes; JSON_ARRAY and JSON_OBJECT: items */
    struct json* items; /* JSON_ARRAY: the items; JSON_OBJECT: the values */
    char** keys; /* JSON_OBJECT: the keys */
} json;

typedef struct json_reader {
    const char* at;
    const char* end;
} json_reader;

static void json_fail(const char* what)
{
    fprintf(stderr, "cases.json: %s\n", what);
    exit(2);
}

static void json_skip_space(json_reader* r)
{
    while (r->at < r->end && (*r->at == ' ' || *r->at == '\n' || *r->at == '\r' || *r->at == '\t'))
        r->at++;
}

/* Makes room for `n` more bytes and a terminator. */
static void json_reserve(char** out, size_t length, size_t* capacity, size_t n)
{
    if (length + n + 1 > *capacity) {
        *capacity = *capacity * 2 + n + 16;
        *out = (char*)realloc(*out, *capacity);
    }
}

static void json_put_utf8(char** out, size_t* length, size_t* capacity, uint32_t c)
{
    json_reserve(out, *length, capacity, 4);
    char* p = *out + *length;
    /* Unpaired surrogates (U+D800 to U+DFFF) are written like any other code point (WTF-8). */
    if (c < 0x80) {
        p[0] = (char)c;
        *length += 1;
    } else if (c < 0x800) {
        p[0] = (char)(0xC0 | (c >> 6));
        p[1] = (char)(0x80 | (c & 0x3F));
        *length += 2;
    } else if (c < 0x10000) {
        p[0] = (char)(0xE0 | (c >> 12));
        p[1] = (char)(0x80 | ((c >> 6) & 0x3F));
        p[2] = (char)(0x80 | (c & 0x3F));
        *length += 3;
    } else {
        p[0] = (char)(0xF0 | (c >> 18));
        p[1] = (char)(0x80 | ((c >> 12) & 0x3F));
        p[2] = (char)(0x80 | ((c >> 6) & 0x3F));
        p[3] = (char)(0x80 | (c & 0x3F));
        *length += 4;
    }
}

static uint32_t json_hex4(json_reader* r)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        char c = *r->at++;
        v <<= 4;
        if (c >= '0' && c <= '9')
            v |= (uint32_t)(c - '0');
        else if (c >= 'a' && c <= 'f')
            v |= (uint32_t)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F')
            v |= (uint32_t)(c - 'A' + 10);
        else
            json_fail("bad \\u escape");
    }
    return v;
}

static char* json_read_string(json_reader* r, size_t* length)
{
    size_t capacity = 16;
    char* out = (char*)malloc(capacity);
    *length = 0;
    r->at++; /* the opening quote */
    while (r->at < r->end && *r->at != '"') {
        char c = *r->at++;
        if (c != '\\') {
            json_reserve(&out, *length, &capacity, 1);
            out[(*length)++] = c;
            continue;
        }
        char e = *r->at++;
        switch (e) {
        case 'n': json_put_utf8(&out, length, &capacity, '\n'); break;
        case 't': json_put_utf8(&out, length, &capacity, '\t'); break;
        case 'r': json_put_utf8(&out, length, &capacity, '\r'); break;
        case 'b': json_put_utf8(&out, length, &capacity, '\b'); break;
        case 'f': json_put_utf8(&out, length, &capacity, '\f'); break;
        case 'u': {
            uint32_t c1 = json_hex4(r);
            if (c1 >= 0xD800 && c1 < 0xDC00 && r->at + 6 <= r->end && r->at[0] == '\\' && r->at[1] == 'u') {
                json_reader peek = { r->at + 2, r->end };
                uint32_t c2 = json_hex4(&peek);
                if (c2 >= 0xDC00 && c2 < 0xE000) {
                    r->at = peek.at;
                    c1 = 0x10000 + ((c1 - 0xD800) << 10) + (c2 - 0xDC00);
                }
            }
            json_put_utf8(&out, length, &capacity, c1);
            break;
        }
        default: json_put_utf8(&out, length, &capacity, (uint32_t)(unsigned char)e); break;
        }
    }
    if (r->at >= r->end)
        json_fail("unterminated string");
    r->at++;
    json_reserve(&out, *length, &capacity, 0);
    out[*length] = 0;
    return out;
}

static json json_read_value(json_reader* r);

static json json_read_list(json_reader* r, bool object)
{
    json v;
    memset(&v, 0, sizeof v);
    v.kind = object ? JSON_OBJECT : JSON_ARRAY;
    size_t capacity = 0;
    r->at++;
    json_skip_space(r);
    while (r->at < r->end && *r->at != (object ? '}' : ']')) {
        if (v.length == capacity) {
            capacity = capacity * 2 + 4;
            v.items = (json*)realloc(v.items, capacity * sizeof(json));
            if (object)
                v.keys = (char**)realloc(v.keys, capacity * sizeof(char*));
        }
        if (object) {
            size_t ignored;
            v.keys[v.length] = json_read_string(r, &ignored);
            json_skip_space(r);
            if (*r->at++ != ':')
                json_fail("expected ':'");
        }
        v.items[v.length++] = json_read_value(r);
        json_skip_space(r);
        if (*r->at == ',')
            r->at++;
        json_skip_space(r);
    }
    if (r->at >= r->end)
        json_fail("unterminated list");
    r->at++;
    return v;
}

static json json_read_value(json_reader* r)
{
    json v;
    memset(&v, 0, sizeof v);
    json_skip_space(r);
    if (r->at >= r->end)
        json_fail("unexpected end");
    char c = *r->at;
    if (c == '{' || c == '[')
        return json_read_list(r, c == '{');
    if (c == '"') {
        v.kind = JSON_STRING;
        v.string = json_read_string(r, &v.length);
    } else if (!strncmp(r->at, "true", 4)) {
        v.kind = JSON_BOOL;
        v.boolean = true;
        r->at += 4;
    } else if (!strncmp(r->at, "false", 5)) {
        v.kind = JSON_BOOL;
        r->at += 5;
    } else if (!strncmp(r->at, "null", 4)) {
        r->at += 4;
    } else {
        char* stop;
        v.kind = JSON_NUMBER;
        v.number = strtod(r->at, &stop);
        if (stop == r->at)
            json_fail("unexpected character");
        r->at = stop;
    }
    return v;
}

/* Reads the JSON file at path. */
static json json_read_file(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "cannot open %s\n", path);
        exit(2);
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* text = (char*)malloc((size_t)size + 1);
    if (fread(text, 1, (size_t)size, f) != (size_t)size)
        json_fail("cannot read");
    fclose(f);
    json_reader r = { text, text + size };
    json v = json_read_value(&r);
    free(text);
    return v;
}

/* Frees what json_read_file allocated. */
static void json_free(json* v)
{
    for (size_t i = 0; (v->kind == JSON_ARRAY || v->kind == JSON_OBJECT) && i < v->length; i++) {
        json_free(&v->items[i]);
        if (v->kind == JSON_OBJECT)
            free(v->keys[i]);
    }
    free(v->items);
    free(v->keys);
    free(v->string);
    memset(v, 0, sizeof *v);
}

/* The member `key` of an object, or NULL. */
static const json* json_get(const json* object, const char* key)
{
    if (!object || object->kind != JSON_OBJECT)
        return NULL;
    for (size_t i = 0; i < object->length; i++) {
        if (!strcmp(object->keys[i], key))
            return &object->items[i];
    }
    return NULL;
}

/* The string member `key`, or NULL. */
static const char* json_get_string(const json* object, const char* key)
{
    const json* v = json_get(object, key);
    return v && v->kind == JSON_STRING ? v->string : NULL;
}

#endif
