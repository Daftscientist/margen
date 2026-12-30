#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""Writes the two files the WPT-under-Bun runner loads, both made from the C headers (capi.py):

  thunks.c   one C function per web API function, all with the same signature, `int32_t f(const uint64_t* in,
             uint64_t* out)`. `bun:ffi` can pass pointers and numbers but not C structs by value, and Margen's ABI
             passes strings, slices, unions and callbacks as structs. A thunk reads its arguments from an array of
             64-bit words, builds the structs, calls the real function and writes the results back as words; strings
             and arrays that come back are copied into two pools the JavaScript side empties after the call. Compiled
             against libmargen's headers and linked to libmargen.so, it is a test tool only, never shipped.
  api.json   the description the JavaScript layer (runtime.js) builds the web API's classes from: interfaces,
             members with their WebIDL names and argument types, dictionaries, unions and enumerations.

Usage: gen.py OUT_DIR
"""
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capi  # noqa: E402

# How many words each kind takes in a thunk's input array. Unions are a tag and two words, dictionaries a pointer to a
# block of DICT_STRIDE words per member (set, then the member's value), slices an address and a length. A dictionary the
# engine returns, and the items of an array, go to the pool of words one after the other (aux_lines), whatever is in them.
UNION_WORDS = 3
DICT_STRIDE = 1 + 1 + UNION_WORDS   # room for the largest member, a nullable union


def words(kind):
    k = kind.split(":", 1)[0]
    if k in ("str", "slice", "opt", "opt-enum", "callback"):
        return 2
    if k == "union":
        return UNION_WORDS
    if k == "union-ptr":
        return 1 + UNION_WORDS
    return 1


NUM_C = {"bool": "bool", "i8": "int8_t", "u8": "uint8_t", "i16": "int16_t", "u16": "uint16_t", "i32": "int32_t",
         "u32": "uint32_t", "i64": "int64_t", "u64": "uint64_t", "f32": "float", "f64": "double"}


def c_in(model, kind, w):
    """A C expression that reads a value of `kind` from the words starting at expression `w`, and setup lines."""
    k, _, arg = kind.partition(":")
    if k == "handle":
        return "(%s*)(uintptr_t)(%s)[0]" % (arg, w)
    if k in ("f32", "f64"):
        return "(%s)mwt_f64((%s)[0])" % (NUM_C[k], w)
    if k in NUM_C:
        return "(%s)(int64_t)(%s)[0]" % (NUM_C[k], w)
    if k == "enum":
        return "(%s)(int64_t)(%s)[0]" % (arg, w)
    if k == "str":
        return "mwt_str(%s)" % w
    if k == "opt":
        return "(margen_optional_%s){ (bool)(%s)[0], (%s)%s }" % (
            arg, w, NUM_C[arg], ("mwt_f64((%s)[1])" % w) if arg in ("f32", "f64") else "(int64_t)(%s)[1]" % w)
    if k == "opt-enum":
        return "(margen_optional_%s){ (bool)(%s)[0], (margen_%s)(int64_t)(%s)[1] }" % (
            arg[len("margen_"):], w, arg[len("margen_"):], w)
    if k == "slice":
        return slice_in(model, arg, w)
    if k == "union":
        return "mwt_union_%s(%s)" % (arg, w)
    if k == "callback":
        return "(%s){ (%s)(uintptr_t)(%s)[0], (void*)(uintptr_t)(%s)[1], NULL }" % (arg, model.callbacks[arg], w, w)
    if k == "fn":
        return "(%s)(uintptr_t)(%s)[0]" % (arg, w)
    if k == "user-data":
        return "(void*)(uintptr_t)(%s)[0]" % w
    if k == "free-fn":
        return "NULL"
    raise ValueError(kind)


def slice_c_type(model, elem):
    if elem == "str":
        return "margen_str_slice"
    if elem in NUM_C:
        return "margen_%s_slice" % elem
    for name, ctype in model.slices.items():
        if capi.element_kind(model, ctype) == elem:
            return name
    raise ValueError(elem)


def slice_in(model, elem, w):
    st = slice_c_type(model, elem)
    if elem.startswith("union:"):
        # An array of unions is rebuilt from blocks of UNION_WORDS words.
        return "mwt_union_slice_%s(%s)" % (elem.split(":", 1)[1], w)
    if elem.startswith("dict:"):
        # And one of dictionaries from the addresses of their blocks.
        return "mwt_dict_slice_%s(%s)" % (elem.split(":", 1)[1], w)
    return "(%s){ (void*)(uintptr_t)(%s)[0], (size_t)(%s)[1] }" % (st, w, w)


def emit_union_builders(model, out):
    for name, members in sorted(model.unions.items()):
        if name.endswith("_result"):
            continue
        out.append("static %s mwt_union_%s(const uint64_t* w) {" % (name, name))
        out.append("    %s u; memset(&u, 0, sizeof u); u.tag = (%s_tag)(int64_t)w[0];" % (name, name))
        out.append("    switch ((int64_t)w[0]) {")
        for i, f in enumerate(members):
            if f.kind.startswith("dict:"):
                d = f.kind.split(":", 1)[1]
                expr = "mwt_dict_%s((const uint64_t*)(uintptr_t)w[1], (%s*)mwt_scratch(sizeof(%s)))" % (d, d, d)
            else:
                expr = c_in(model, f.kind, "(w + 1)")
            out.append("    case %d: u.value.%s = %s; break;" % (i, f.name, expr))
        out.append("    }")
        out.append("    return u;")
        out.append("}")
        if any(capi.element_kind(model, ctype) == "union:" + name for ctype in model.slices.values()):
            st = slice_c_type(model, "union:" + name)
            out.append("static %s mwt_union_slice_%s(const uint64_t* w) {" % (st, name))
            out.append("    size_t n = (size_t)w[1]; const uint64_t* b = (const uint64_t*)(uintptr_t)w[0];")
            out.append("    %s* items = (%s*)mwt_scratch(n * sizeof(%s));" % (name, name, name))
            out.append("    for (size_t i = 0; i < n; i++) items[i] = mwt_union_%s(b + i * %d);" % (name, UNION_WORDS))
            out.append("    return (%s){ items, n };" % st)
            out.append("}")


def emit_dict_builders(model, out):
    # Declarations first: a dictionary may hold another, and unions may hold dictionaries.
    for name in sorted(model.dicts):
        out.append("static const %s* mwt_dict_%s(const uint64_t* b, %s* d);" % (name, name, name))
    for ctype in sorted(set(model.slices.values())):
        elem = capi.element_kind(model, ctype)
        if elem.startswith("dict:"):
            out.append("static %s mwt_dict_slice_%s(const uint64_t* w);" % (slice_c_type(model, elem), elem.split(":", 1)[1]))


def emit_dict_bodies(model, out):
    for ctype in sorted(set(model.slices.values())):
        elem = capi.element_kind(model, ctype)
        if elem.startswith("dict:"):
            name, st = elem.split(":", 1)[1], slice_c_type(model, elem)
            out.append("static %s mwt_dict_slice_%s(const uint64_t* w) {" % (st, name))
            out.append("    size_t n = (size_t)w[1]; const uint64_t* blocks = (const uint64_t*)(uintptr_t)w[0];")
            out.append("    %s* items = (%s*)mwt_scratch(n * sizeof(%s));" % (name, name, name))
            out.append("    for (size_t i = 0; i < n; i++) mwt_dict_%s((const uint64_t*)(uintptr_t)blocks[i], &items[i]);" % name)
            out.append("    return (%s){ items, n };" % st)
            out.append("}")
    for name, fields in sorted(model.dicts.items()):
        out.append("static const %s* mwt_dict_%s(const uint64_t* b, %s* d) {" % (name, name, name))
        out.append("    if (!b) return NULL;")
        out.append("    %s_default(d);" % name)
        names = [f.name for f in fields]
        i = 0
        for f in fields:
            if f.name.startswith("has_") and f.name[4:] in names:
                continue
            w = "(b + %d)" % (DICT_STRIDE * i + 1)
            if f.kind.startswith("dict:"):
                d = f.kind.split(":", 1)[1]
                expr = "mwt_dict_%s((const uint64_t*)(uintptr_t)%s[0], (%s*)mwt_scratch(sizeof(%s)))" % (d, w, d, d)
            elif f.kind.startswith("union-ptr:"):
                u = f.kind.split(":", 1)[1]
                expr = "mwt_union_ptr_%s(%s)" % (u, w)
            else:
                expr = c_in(model, f.kind, w)
            line = "    if (b[%d]) { d->%s = %s;" % (DICT_STRIDE * i, f.name, expr)
            if "has_" + f.name in names:
                line += " d->has_%s = true;" % f.name
            out.append(line + " }")
            i += 1
        out.append("    return d;")
        out.append("}")


def array_free(model, elem):
    if elem == "string":
        return "margen_string_array_free"
    if elem in NUM_C:
        return "margen_%s_array_free" % elem
    return [n for n, t in model.arrays.items() if capi.element_kind(model, t) == elem][0] + "_free"


def aux_lines(model, kind, var, depth=0):
    """C statements that append the value of C variable `var` (of `kind`) to the pool of words, for runtime.js to read in the
    same order. Nothing is freed: what holds the value is."""
    k, _, arg = kind.partition(":")
    if k == "handle":
        return ["mwt_aux_push((uint64_t)(uintptr_t)%s_retain(%s));" % (arg, var)]
    if k == "string":
        return ["mwt_aux_push(mwt_out_string_keep(%s));" % var]
    if k in ("f32", "f64"):
        return ["mwt_aux_push(mwt_bits((double)%s));" % var]
    if k in NUM_C or k == "enum":
        return ["mwt_aux_push((uint64_t)(int64_t)%s);" % var]
    if k in ("opt", "opt-enum"):
        return ["mwt_aux_push(%s.has_value);" % var] + aux_lines(model, arg if k == "opt" else "enum:" + arg, var + ".value")
    if k == "array":
        i = "ijk"[depth]
        return (["mwt_aux_push((uint64_t)%s.len);" % var, "for (size_t %s = 0; %s < %s.len; %s++) {" % (i, i, var, i)]
                + ["    " + line for line in aux_lines(model, arg, "%s.items[%s]" % (var, i), depth + 1)] + ["}"])
    if k == "record":
        return [line for f in model.records[arg] for line in aux_lines(model, f.kind, "%s.%s" % (var, f.name), depth)]
    if k == "union-result":
        lines = ["mwt_aux_push((uint64_t)(int64_t)%s.tag);" % var, "switch ((int64_t)%s.tag) {" % var]
        for i, f in enumerate(model.unions[arg]):
            lines.append("case %d: %s break;" % (i, " ".join(aux_lines(model, f.kind, "%s.value.%s" % (var, f.name), depth))))
        return lines + ["}"]
    raise ValueError(kind)


def out_lines(model, kind, var, slot):
    """C statements that write the value of C variable `var` (of `kind`) into the result words at `slot`."""
    k, _, arg = kind.partition(":")
    if k == "handle":
        return ["r[%d] = (uint64_t)(uintptr_t)%s;" % (slot, var)]
    if k == "string":
        return ["r[%d] = mwt_out_string(%s);" % (slot, var)]
    if k in ("f32", "f64"):
        return ["r[%d] = mwt_bits((double)%s);" % (slot, var)]
    if k in NUM_C or k == "enum":
        return ["r[%d] = (uint64_t)(int64_t)%s;" % (slot, var)]
    if k in ("opt", "opt-enum"):
        val = "mwt_bits((double)%s.value)" % var if arg in ("f32", "f64") else "(uint64_t)(int64_t)%s.value" % var
        return ["r[%d] = %s.has_value; r[%d] = %s;" % (slot, var, slot + 1, val)]
    if k == "array":
        length, *items = aux_lines(model, kind, var)
        return (["r[%d] = (uint64_t)%s.len; r[%d] = %s.items != NULL;" % (slot, var, slot + 1, var)] + items
                + ["%s(%s);" % (array_free(model, arg), var)])
    if k == "record":
        return aux_lines(model, kind, var) + ["%s_clear(&%s);" % (arg, var)]
    if k == "union-result":
        members = model.unions[arg]
        lines = ["r[%d] = (uint64_t)(int64_t)%s.tag;" % (slot, var), "switch ((int64_t)%s.tag) {" % var]
        for i, f in enumerate(members):
            fk = f.kind
            if fk.startswith("handle:"):
                lines.append("case %d: r[%d] = (uint64_t)(uintptr_t)%s_retain(%s.value.%s); break;" % (
                    i, slot + 1, fk.split(":", 1)[1], var, f.name))
            elif fk == "string":
                lines.append("case %d: r[%d] = mwt_out_string_keep(%s.value.%s); break;" % (i, slot + 1, var, f.name))
            elif fk in ("f32", "f64"):
                lines.append("case %d: r[%d] = mwt_bits(%s.value.%s); break;" % (i, slot + 1, var, f.name))
            else:
                lines.append("case %d: r[%d] = (uint64_t)(int64_t)%s.value.%s; break;" % (i, slot + 1, var, f.name))
        lines += ["}", "%s_clear(&%s);" % (arg, var)]
        return lines
    raise ValueError(kind)


def c_out_type(model, kind):
    k, _, arg = kind.partition(":")
    if k == "handle":
        return arg + "*"
    if k == "string":
        return "margen_string"
    if k in NUM_C:
        return NUM_C[k]
    if k == "enum":
        return arg
    if k == "opt":
        return "margen_optional_" + arg
    if k == "opt-enum":
        return "margen_optional_" + arg[len("margen_"):]
    if k == "array":
        if arg == "string":
            return "margen_string_array"
        if arg in NUM_C:
            return "margen_%s_array" % arg
        return [n for n, t in model.arrays.items() if capi.element_kind(model, t) == arg][0]
    if k in ("union-result", "record"):
        return arg
    raise ValueError(kind)


PRELUDE = r"""/* Generated by scripts/verify/wpt-bun/gen.py from Margen's C headers. Do not edit. A test tool: never shipped. */
#include <margen/margen.h>
#include <stdlib.h>
#include <string.h>

#define MWT_EXPORT __attribute__((visibility("default")))

/* Strings and array elements the last call returned, for the JavaScript side to copy out. */
static char* mwt_pool; static size_t mwt_pool_len, mwt_pool_cap;
static uint64_t* mwt_aux; static size_t mwt_aux_len, mwt_aux_cap;
/* Memory for the structs a call builds (union arrays, nested dictionaries); reset before each call. */
static char* mwt_scratch_mem; static size_t mwt_scratch_len, mwt_scratch_cap;

static void* mwt_scratch(size_t n) {
    n = (n + 15) & ~(size_t)15;
    if (mwt_scratch_len + n > mwt_scratch_cap) {
        /* Never moved while a call uses it: a new block is made and the old one leaked until the reset frees it. */
        size_t cap = mwt_scratch_cap * 2 + n + 4096;
        char* mem = (char*)calloc(1, cap);
        mwt_scratch_mem = mem; mwt_scratch_cap = cap; mwt_scratch_len = 0;
    }
    void* p = mwt_scratch_mem + mwt_scratch_len;
    memset(p, 0, n);
    mwt_scratch_len += n;
    return p;
}
static void mwt_reset(uint64_t* r) {
    mwt_pool_len = 0; mwt_aux_len = 0; mwt_scratch_len = 0;
    memset(r, 0, 16 * sizeof(uint64_t));
}
static void mwt_finish(uint64_t* r) { r[14] = mwt_pool_len; r[15] = mwt_aux_len; }
static double mwt_f64(uint64_t w) { double d; memcpy(&d, &w, sizeof d); return d; }
static uint64_t mwt_bits(double d) { uint64_t w; memcpy(&w, &d, sizeof w); return w; }
static margen_str mwt_str(const uint64_t* w) { margen_str s = { (const char*)(uintptr_t)w[0], (size_t)w[1] }; return s; }
static void mwt_aux_push(uint64_t v) {
    if (mwt_aux_len == mwt_aux_cap) { mwt_aux_cap = mwt_aux_cap * 2 + 64; mwt_aux = (uint64_t*)realloc(mwt_aux, mwt_aux_cap * 8); }
    mwt_aux[mwt_aux_len++] = v;
}
/* Appends a string's bytes to the pool and returns its length, or UINT64_MAX for null. Does not free it. */
static uint64_t mwt_out_string_keep(margen_string s) {
    if (!s.data) return UINT64_MAX;
    if (mwt_pool_len + s.len > mwt_pool_cap) { mwt_pool_cap = (mwt_pool_cap + s.len) * 2 + 256; mwt_pool = (char*)realloc(mwt_pool, mwt_pool_cap); }
    memcpy(mwt_pool + mwt_pool_len, s.data, s.len);
    mwt_pool_len += s.len;
    return s.len;
}
static uint64_t mwt_out_string(margen_string s) { uint64_t n = mwt_out_string_keep(s); margen_string_free(s); return n; }

MWT_EXPORT void mwt_pool_take(char* dst) { memcpy(dst, mwt_pool, mwt_pool_len); mwt_pool_len = 0; }
MWT_EXPORT void mwt_aux_take(uint64_t* dst) { memcpy(dst, mwt_aux, mwt_aux_len * 8); mwt_aux_len = 0; }
/* Copies n words from an address the library gave a callback (the items of a slice). */
MWT_EXPORT void mwt_read_words(uint64_t address, uint64_t n, uint64_t* dst) { memcpy(dst, (const void*)(uintptr_t)address, n * 8); }
/* The last error's name and message, into the pool: r[0] and r[1] are their lengths, r[2] the status. */
MWT_EXPORT void mwt_last_error(uint64_t* r) {
    mwt_reset(r);
    margen_string name = margen_last_error_name(), message = margen_last_error_message();
    r[0] = mwt_out_string_keep(name); r[1] = mwt_out_string_keep(message);
    margen_string_free(name); margen_string_free(message);
    r[2] = (uint64_t)(int64_t)margen_last_error_code();
    mwt_finish(r);
}
/* Makes the calling thread the document thread, so its calls are direct. Every call of this layer comes from Bun's one
   JavaScript thread; without this each would be handed to the engine's thread, which made the longest pages time out. */
MWT_EXPORT uint64_t mwt_start(void) { return margen_init_document_thread(); }
/* The files a page asks for (page.js, --load): the JavaScript function gets the URL, the request's mode and the reply. */
typedef void (*mwt_load_js)(const char* url, uint64_t length, uint32_t mode, uint64_t reply);
static void mwt_load(void* js, const margen_load_request* request, margen_load_reply* reply) {
    size_t length = margen_load_request_url(request, NULL, 0);
    char* url = (char*)malloc(length + 1);
    margen_load_request_url(request, url, length);
    ((mwt_load_js)js)(url, length, (uint32_t)margen_load_request_mode(request), (uint64_t)(uintptr_t)reply);
    free(url);
}
/* Answers a request: in = reply, status (0: the load failed), body (2 words), headers (address and number of pairs of strings). */
MWT_EXPORT void mwt_load_answer(const uint64_t* a) {
    margen_load_reply* reply = (margen_load_reply*)(uintptr_t)a[0];
    if (!a[1]) { margen_load_reply_fail(reply, MARGEN_LOAD_ERROR_NETWORK, margen_str_from_cstr("web-platform-tests' server would answer this")); return; }
    margen_load_response* response = margen_load_response_new((uint16_t)a[1]);
    margen_load_response_set_body(response, (const uint8_t*)(uintptr_t)a[2], (size_t)a[3]);
    const uint64_t* headers = (const uint64_t*)(uintptr_t)a[4];
    for (uint64_t i = 0; i < a[5]; i++) margen_load_response_set_header(response, mwt_str(headers + i * 4), mwt_str(headers + i * 4 + 2));
    margen_load_reply_send(reply, response);
}
/* Asks for what the page needs now and applies the answers: r[0] is 1 when nothing is left. */
MWT_EXPORT int32_t mwt_window_poll_loaded(uint64_t w, uint64_t* r) {
    mwt_reset(r);
    bool done = false;
    margen_status s = margen_window_poll_loaded((margen_window*)(uintptr_t)w, &done);
    r[0] = done;
    mwt_finish(r);
    return s;
}
/* A window made from HTML: in = html (2 words), url (2), width, height, whether to run the style engine, content type (2),
   whether to run the animations engine, the layout engine, and the JavaScript function that answers the page's requests (0: it
   has no load engine). */
MWT_EXPORT int32_t mwt_window_new(const uint64_t* a, uint64_t* r) {
    mwt_reset(r);
    margen_window_init init; margen_window_init_default(&init);
    init.html = mwt_str(a); init.base_url = mwt_str(a + 2);
    if (a[7]) init.content_type = mwt_str(a + 7);
    if (a[4]) init.width = (uint32_t)a[4];
    if (a[5]) init.height = (uint32_t)a[5];
    margen_engine engines[4];
    if (a[6]) engines[init.engine_count++] = MARGEN_ENGINE_STYLE;
    if (a[10]) engines[init.engine_count++] = MARGEN_ENGINE_LAYOUT;
    if (a[9]) engines[init.engine_count++] = MARGEN_ENGINE_ANIMATIONS;
    if (a[11]) {
        engines[init.engine_count++] = MARGEN_ENGINE_LOAD;
        init.load_hook = margen_load_hook_new(mwt_load, (void*)(uintptr_t)a[11], NULL);
    }
    init.engines = engines;
    margen_window* w = NULL;
    margen_status s = margen_window_new(&init, &w);
    if (a[11]) margen_load_hook_release(init.load_hook);
    r[0] = (uint64_t)(uintptr_t)w;
    if (w) r[1] = (uint64_t)(uintptr_t)margen_window_document(w);
    mwt_finish(r);
    return s;
}
MWT_EXPORT void mwt_window_release(uint64_t w) { margen_window_release((margen_window*)(uintptr_t)w); }
/* window.getComputedStyle(element, pseudo): in = window, element, pseudo-element (2 words). */
MWT_EXPORT int32_t mwt_window_get_computed_style(const uint64_t* a, uint64_t* r) {
    mwt_reset(r);
    struct margen_css_style_declaration* d = NULL;
    margen_status s = margen_window_get_computed_style((margen_window*)(uintptr_t)a[0], (struct margen_element*)(uintptr_t)a[1], mwt_str(a + 2), &d);
    r[0] = (uint64_t)(uintptr_t)d;
    mwt_finish(r);
    return s;
}
/* window.matchMedia(query): in = window, query (2 words). */
MWT_EXPORT int32_t mwt_window_match_media(const uint64_t* a, uint64_t* r) {
    mwt_reset(r);
    struct margen_media_query_list* list = NULL;
    margen_status s = margen_window_match_media((margen_window*)(uintptr_t)a[0], mwt_str(a + 1), &list);
    r[0] = (uint64_t)(uintptr_t)list;
    mwt_finish(r);
    return s;
}
/* Moves the window's clock: in = window, milliseconds. */
MWT_EXPORT int32_t mwt_window_advance(const uint64_t* a, uint64_t* r) {
    /* The listeners of the events make calls of their own, which use the pools. */
    margen_status s = margen_window_advance((margen_window*)(uintptr_t)a[0], mwt_f64(a[1]));
    mwt_reset(r);
    mwt_finish(r);
    return s;
}
/* Runs the window's waiting tasks: in = window; r[0] = whether anything ran. */
MWT_EXPORT int32_t mwt_window_run_tasks(const uint64_t* a, uint64_t* r) {
    bool ran = false;
    margen_status s = margen_window_run_tasks((margen_window*)(uintptr_t)a[0], &ran);
    mwt_reset(r);
    r[0] = ran;
    mwt_finish(r);
    return s;
}
MWT_EXPORT uint64_t mwt_window_inner_width(uint64_t w) { return margen_window_inner_width((margen_window*)(uintptr_t)w); }
MWT_EXPORT uint64_t mwt_window_inner_height(uint64_t w) { return margen_window_inner_height((margen_window*)(uintptr_t)w); }
MWT_EXPORT double mwt_window_device_pixel_ratio(uint64_t w) { return margen_window_device_pixel_ratio((margen_window*)(uintptr_t)w); }
"""


def emit_thunk(model, fn, out):
    out.append("MWT_EXPORT int32_t mwt_%s(const uint64_t* a, uint64_t* r) {" % fn.name[len("margen_"):])
    out.append("    mwt_reset(r);")
    args, w, decls, post = [], 0, [], []
    result_slot = 0
    for p in fn.params:
        k = p.kind
        if k.startswith("out-"):
            inner = k[len("out-"):]
            if inner.startswith("handle:"):
                ct = inner.split(":", 1)[1] + "*"
                decls.append("%s out_%s = NULL;" % (ct, p.name))
                post += out_lines(model, inner, "out_" + p.name, result_slot)
            else:
                ct = c_out_type(model, inner)
                decls.append("%s out_%s; memset(&out_%s, 0, sizeof out_%s);" % (ct, p.name, p.name, p.name))
                post += out_lines(model, inner, "out_" + p.name, result_slot)
            args.append("&out_" + p.name)
            continue
        if k.startswith("dict:"):
            d = k.split(":", 1)[1]
            args.append("mwt_dict_%s((const uint64_t*)(uintptr_t)a[%d], (%s*)mwt_scratch(sizeof(%s)))" % (d, w, d, d))
        elif k.startswith("union-ptr:"):
            u = k.split(":", 1)[1]
            args.append("mwt_union_ptr_%s(a + %d)" % (u, w))
        else:
            args.append(c_in(model, k, "(a + %d)" % w))
        w += words(k)
    out += ["    " + d for d in decls]
    call = "%s(%s)" % (fn.name, ", ".join(args))
    if fn.returns_status:
        out.append("    margen_status s = %s;" % call)
    elif fn.ret == "void":
        out.append("    %s;" % call)
        out.append("    margen_status s = 0;")
    else:
        ct = c_out_type(model, fn.kind_of_return)
        out.append("    %s v = %s;" % (ct, call))
        out.append("    margen_status s = 0;")
        post = out_lines(model, fn.kind_of_return, "v", 0)
    if post:
        if fn.returns_status:
            out.append("    if (s == 0) {")
            out += ["        " + line for line in post]
            out.append("    }")
        else:
            out += ["    " + line for line in post]
    out.append("    mwt_finish(r);")
    out.append("    return s;")
    out.append("}")


def emit_union_ptrs(model, out):
    for name in sorted(n for n in model.unions if not n.endswith("_result")):
        out.append("static const %s* mwt_union_ptr_%s(const uint64_t* w) {" % (name, name))
        out.append("    if (!w[0]) return NULL;")
        out.append("    %s* u = (%s*)mwt_scratch(sizeof(%s)); *u = mwt_union_%s(w + 1); return u;" % (name, name, name, name))
        out.append("}")


# ---------------------------------------------------------------------------------------------------------------------
# The description for JavaScript
# ---------------------------------------------------------------------------------------------------------------------

def split_top(text, sep=","):
    out, depth, cur = [], 0, ""
    for ch in text:
        if ch in "(<":
            depth += 1
        elif ch in ")>":
            depth -= 1
        if ch == sep and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def idl_args(fn):
    """The WebIDL arguments of a member, from its comment: [{type, nullable, optional, variadic, default, name}]."""
    m = re.search(r"\((.*)\);?\s*$", fn.idl)
    if not m or fn.kind in ("getter", "setter"):
        if fn.kind == "setter":
            t = re.match(r"(?:readonly )?attribute (.*?) \w+;", fn.idl.split(".", 1)[1])
            return [{"type": t.group(1) if t else "any", "nullable": bool(t and t.group(1).endswith("?")),
                     "optional": False, "variadic": False, "default": None, "name": "value"}]
        return []
    out = []
    for raw in split_top(m.group(1)):
        raw = re.sub(r"^\[[^\]]*\]\s*", "", raw)
        optional = raw.startswith("optional ")
        raw = raw[len("optional "):] if optional else raw
        default = None
        if " = " in raw:
            raw, default = raw.split(" = ", 1)
        typ, name = raw.rsplit(" ", 1)
        variadic = typ.endswith("...")
        typ = typ[:-3] if variadic else typ
        typ = re.sub(r"^\[[^\]]*\]\s*", "", typ)
        out.append({"type": typ, "nullable": typ.endswith("?"), "optional": optional, "variadic": variadic,
                    "default": default, "name": name})
    return out


IDL_DIR = os.path.join(capi.ROOT, "crates", "internal", "margen-bindgen", "tests", "webidl")


def null_is_empty():
    """{(interface, member, argument)} whose WebIDL says [LegacyNullToEmptyString]: JavaScript's null is "" there, not
    "null". The C headers do not carry the attribute, so it is read from margen-bindgen's copy of the WebIDL files."""
    found, includes = set(), {}
    for directory, _, files in os.walk(IDL_DIR):
        for name in sorted(files):
            if not name.endswith(".idl"):
                continue
            with open(os.path.join(directory, name), encoding="utf-8") as f:
                text = re.sub(r"//[^\n]*|/\*.*?\*/", "", f.read(), flags=re.S)
            for user, mixin in re.findall(r"^\s*(\w+) includes (\w+);", text, re.M):
                includes.setdefault(mixin, []).append(user)
            interface = None
            for line in text.split("\n"):
                m = re.search(r"\binterface (?:mixin )?(\w+)", line)
                interface = m.group(1) if m else interface
                if "LegacyNullToEmptyString" not in line:
                    continue
                attribute = re.search(r"\battribute\b.*?(\w+);", line)
                operation = re.search(r"(\w+)\(", re.sub(r"\[[^\]]*\]", "", line))
                if attribute:
                    found.add((interface, attribute.group(1), "value"))
                elif operation:
                    for argument in re.findall(r"LegacyNullToEmptyString[^\]]*\] [\w? ]*?(\w+)(?=[,)])", line):
                        found.add((interface, operation.group(1), argument))
    for interface, member, argument in list(found):
        found.update((user, member, argument) for user in includes.get(interface, []))
    return found


def camel(snake_name):
    parts = snake_name.split("_")
    return parts[0] + "".join(p[:1].upper() + p[1:] for p in parts[1:])


def describe(model):
    api = {"interfaces": [], "functions": {}, "dicts": {}, "records": {}, "unions": {}, "enums": {}, "union_words": UNION_WORDS,
           "null_marks": capi.NULL_MARKS, "dict_stride": DICT_STRIDE}
    for iface in model.interfaces.values():
        api["interfaces"].append({"c": iface.c, "idl": iface.idl, "parent": iface.parent, "downcast": iface.downcast,
                                  "group": iface.group, "constants": model.constants.get(iface.idl, {})})
    null_empty = null_is_empty()
    for name in model.order:
        fn = model.functions[name]
        if fn.kind == "other" and name not in ("margen_event_listener_new", "margen_node_filter_new"):
            continue
        inputs = fn.inputs
        idl = idl_args(fn)
        # Line the WebIDL arguments up with the C inputs: a variadic or a sequence is one slice; the rest one to one.
        entries = []
        for i, p in enumerate(inputs):
            info = idl[i] if i < len(idl) else {"type": "any", "nullable": False, "optional": p.optional,
                                                  "variadic": False, "default": None, "name": p.name}
            if (fn.iface, fn.member, info["name"]) in null_empty:
                info["null_is_empty"] = True
            entries.append({"kind": p.kind, "name": p.name, "idl": info})
        api["functions"][name] = {"kind": fn.kind, "iface": fn.iface, "member": fn.member, "self": fn.self_iface,
                                  "status": fn.returns_status, "inputs": entries, "result": fn.result,
                                  "document_first": fn.document_first,
                                  "nullable_list": fn.nullable_list,
                                  "words": sum(words(p.kind) for p in inputs) + int(fn.is_member) + int(fn.document_first)}
    for name, fields in model.dicts.items():
        names = [f.name for f in fields]
        api["dicts"][name] = [{"kind": f.kind, "name": f.name, "js": camel(f.name), "required": f.note == "required",
                               "nullable": "null" in f.note} for f in fields
                              if not (f.name.startswith("has_") and f.name[4:] in names)]
    for name, fields in model.records.items():
        api["records"][name] = [{"kind": f.kind, "name": f.name, "js": camel(f.name)} for f in fields]
    for name, members in model.unions.items():
        api["unions"][name] = [{"kind": f.kind, "name": f.name} for f in members]
    for name, values in model.enums.items():
        api["enums"][name] = [v for _, v in values]
    return api


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out_dir = sys.argv[1]
    os.makedirs(out_dir, exist_ok=True)
    model = capi.load()
    c = [PRELUDE]
    emit_dict_builders(model, c)
    emit_union_ptrs_decl = ["static const %s* mwt_union_ptr_%s(const uint64_t* w);" % (n, n)
                            for n in sorted(model.unions) if not n.endswith("_result")]
    c += emit_union_ptrs_decl
    emit_union_builders(model, c)
    emit_union_ptrs(model, c)
    emit_dict_bodies(model, c)
    for name in model.order:
        fn = model.functions[name]
        if fn.kind == "other" and name not in ("margen_event_listener_new", "margen_node_filter_new"):
            continue
        emit_thunk(model, fn, c)
    with open(os.path.join(out_dir, "thunks.c"), "w") as f:
        f.write("\n".join(c) + "\n")
    with open(os.path.join(out_dir, "api.json"), "w") as f:
        json.dump(describe(model), f, indent=0, sort_keys=True)
    print("gen.py: %s" % capi.summary(model))


if __name__ == "__main__":
    main()
