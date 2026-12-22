/*
 * Runs the shared conformance suite (bindings/conformance/cases.json) through the C API, against the library it is
 * linked with: libmargen, or the C test double.
 *
 *     conformance CASES.json
 *
 * The suite lists what every language binding must do; this is C's runner: a small interpreter with one function per
 * operation (the vocabulary is in bindings/conformance/README.md). C has no wrappers, so every handle and string this
 * file is given is released here by hand, which is what the leak checks after each case check. The report, one line
 * per case, goes to the file named by MARGEN_CONFORMANCE_REPORT (default conformance-c.txt), for check.py.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#define _POSIX_C_SOURCE 200809L /* strdup */

#include <margen/margen.h>

#include "json.h"

#include <pthread.h>
#include <stdarg.h>

/* ---- Values ---------------------------------------------------------------------------------------------------- */

/* The interface a handle was returned as: what it can be used as, and how it is released. */
typedef enum handle_type { H_EVENT_TARGET, H_NODE, H_ELEMENT, H_DOCUMENT, H_EVENT, H_LISTENER, H_TOKEN_LIST } handle_type;

static const char* const INTERFACES[][4] = {
    [H_EVENT_TARGET] = { "EventTarget" },
    [H_NODE] = { "Node", "EventTarget" },
    [H_ELEMENT] = { "Element", "Node", "EventTarget" },
    [H_DOCUMENT] = { "Document", "Node", "EventTarget" },
    [H_EVENT] = { "Event" },
    [H_LISTENER] = { "EventListener" },
    [H_TOKEN_LIST] = { "DOMTokenList" },
};

typedef enum value_kind { V_NULL, V_BOOL, V_NUMBER, V_STRING, V_LIST, V_DICT, V_HANDLE } value_kind;

typedef struct value {
    value_kind kind;
    bool owned; /* this value holds a reference or memory of its own, freed by value_free */
    bool boolean;
    double number;
    char* string; /* V_STRING: may contain NULs */
    size_t length; /* V_STRING: bytes; V_LIST: items */
    struct value* items; /* V_LIST */
    const json* dict; /* V_DICT: the JSON object, with its "dict" key */
    handle_type type; /* V_HANDLE */
    void* handle; /* V_HANDLE: every handle of an object is the same pointer (docs/BINDINGS.md, section 12) */
} value;

static value null_value(void) { value v; memset(&v, 0, sizeof v); return v; }
static value bool_value(bool b) { value v = null_value(); v.kind = V_BOOL; v.boolean = b; return v; }
static value number_value(double n) { value v = null_value(); v.kind = V_NUMBER; v.number = n; return v; }

static value bytes_value(const char* data, size_t length)
{
    value v = null_value();
    v.kind = V_STRING;
    v.owned = true;
    v.string = (char*)malloc(length + 1);
    memcpy(v.string, data, length);
    v.string[length] = 0;
    v.length = length;
    return v;
}

/* Takes an owned string from the library: copies it, then frees the library's. Null stays null. */
static value take_string(margen_string s)
{
    value v = s.data ? bytes_value(s.data, s.len) : null_value();
    margen_string_free(s);
    return v;
}

/* Takes a new reference the library returned. NULL is null. */
static value take_handle(handle_type type, void* handle)
{
    value v = null_value();
    if (handle) {
        v.kind = V_HANDLE;
        v.owned = true;
        v.type = type;
        v.handle = handle;
    }
    return v;
}

static void release_handle(handle_type type, void* handle)
{
    switch (type) {
    case H_EVENT_TARGET: case H_NODE: case H_ELEMENT: case H_DOCUMENT:
        margen_event_target_release((margen_event_target*)handle);
        break;
    case H_EVENT: margen_event_release((margen_event*)handle); break;
    case H_LISTENER: margen_event_listener_release((margen_event_listener*)handle); break;
    case H_TOKEN_LIST: margen_dom_token_list_release((margen_dom_token_list*)handle); break;
    }
}

static void value_free(value* v)
{
    if (v->owned) {
        if (v->kind == V_HANDLE)
            release_handle(v->type, v->handle);
        free(v->string);
        for (size_t i = 0; v->kind == V_LIST && i < v->length; i++)
            value_free(&v->items[i]);
        free(v->items);
    }
    *v = null_value();
}

static bool is_a(const value* v, const char* interface)
{
    for (int i = 0; v->kind == V_HANDLE && i < 4 && INTERFACES[v->type][i]; i++) {
        if (!strcmp(INTERFACES[v->type][i], interface))
            return true;
    }
    return false;
}

static void describe(const value* v, char* out, size_t size)
{
    switch (v->kind) {
    case V_NULL: snprintf(out, size, "null"); break;
    case V_BOOL: snprintf(out, size, "%s", v->boolean ? "true" : "false"); break;
    case V_NUMBER: snprintf(out, size, "%g", v->number); break;
    case V_STRING: snprintf(out, size, "\"%.40s\"%s (%zu bytes)", v->string, v->length > 40 ? "..." : "", v->length); break;
    case V_LIST: snprintf(out, size, "a list of %zu", v->length); break;
    case V_DICT: snprintf(out, size, "a dictionary"); break;
    case V_HANDLE: snprintf(out, size, "a %s at %p", INTERFACES[v->type][0], v->handle); break;
    }
}

/* ---- A case's state -------------------------------------------------------------------------------------------- */

typedef struct variable {
    char* name;
    value value;
} variable;

typedef struct context {
    variable vars[64];
    size_t var_count;
    value log[64];
    size_t log_count;
} context;

/* Listeners alive (created and not yet freed by the engine): the suite's liveCallbacks. */
static int live_callbacks;

static value* find_var(context* ctx, const char* name)
{
    for (size_t i = 0; i < ctx->var_count; i++) {
        if (!strcmp(ctx->vars[i].name, name))
            return &ctx->vars[i].value;
    }
    return NULL;
}

/* Stores v (taking it over) in the variable `name`, replacing what it held. */
static void set_var(context* ctx, const char* name, value v)
{
    value* old = find_var(ctx, name);
    if (old) {
        value_free(old);
        *old = v;
        return;
    }
    if (ctx->var_count == sizeof ctx->vars / sizeof ctx->vars[0]) {
        fprintf(stderr, "too many variables\n");
        exit(2);
    }
    ctx->vars[ctx->var_count].name = strdup(name);
    ctx->vars[ctx->var_count++].value = v;
}

/* Removes the variable `name` without releasing what it holds (the caller has taken it over). */
static value take_var(context* ctx, const char* name)
{
    for (size_t i = 0; i < ctx->var_count; i++) {
        if (!strcmp(ctx->vars[i].name, name)) {
            value v = ctx->vars[i].value;
            free(ctx->vars[i].name);
            ctx->vars[i] = ctx->vars[--ctx->var_count];
            return v;
        }
    }
    return null_value();
}

static void clear_context(context* ctx)
{
    while (ctx->var_count) {
        value v = take_var(ctx, ctx->vars[0].name);
        value_free(&v);
    }
    for (size_t i = 0; i < ctx->log_count; i++)
        value_free(&ctx->log[i]);
    ctx->log_count = 0;
}

static void append_log(context* ctx, value v)
{
    if (ctx->log_count < sizeof ctx->log / sizeof ctx->log[0])
        ctx->log[ctx->log_count++] = v;
}

/* A borrowed view of `v`: the same value, which the caller must not free. */
static value borrow(value v)
{
    v.owned = false;
    return v;
}

/* A step's argument (or expected value) as a value. Variables are borrowed; literals are the value's own. */
static value resolve(context* ctx, const json* j)
{
    switch (j->kind) {
    case JSON_NULL: return null_value();
    case JSON_BOOL: return bool_value(j->boolean);
    case JSON_NUMBER: return number_value(j->number);
    case JSON_STRING:
        if (j->string[0] == '$') {
            value* var = find_var(ctx, j->string);
            if (!var) {
                fprintf(stderr, "no variable %s\n", j->string);
                exit(2);
            }
            return borrow(*var);
        }
        return bytes_value(j->string, j->length);
    case JSON_ARRAY: {
        value v = null_value();
        v.kind = V_LIST;
        v.owned = true;
        v.length = j->length;
        v.items = (value*)calloc(j->length + 1, sizeof(value));
        for (size_t i = 0; i < j->length; i++)
            v.items[i] = resolve(ctx, &j->items[i]);
        return v;
    }
    case JSON_OBJECT: {
        const json* repeat = json_get(j, "repeat");
        const json* utf16 = json_get(j, "utf16");
        if (json_get(j, "dict")) {
            value v = null_value();
            v.kind = V_DICT;
            v.dict = j;
            return v;
        }
        if (repeat) {
            size_t times = (size_t)json_get(j, "times")->number;
            value v = bytes_value("", 0);
            v.string = (char*)realloc(v.string, repeat->length * times + 1);
            for (size_t i = 0; i < times; i++)
                memcpy(v.string + i * repeat->length, repeat->string, repeat->length);
            v.length = repeat->length * times;
            v.string[v.length] = 0;
            return v;
        }
        if (utf16) {
            /* Code units as UTF-8, an unpaired surrogate as its three bytes (which are not UTF-8: the library replaces them). */
            char bytes[256];
            size_t n = 0;
            for (size_t i = 0; i < utf16->length && n + 4 < sizeof bytes; i++) {
                unsigned c = (unsigned)utf16->items[i].number;
                if (c < 0x80) {
                    bytes[n++] = (char)c;
                } else if (c < 0x800) {
                    bytes[n++] = (char)(0xC0 | (c >> 6));
                    bytes[n++] = (char)(0x80 | (c & 0x3F));
                } else {
                    bytes[n++] = (char)(0xE0 | (c >> 12));
                    bytes[n++] = (char)(0x80 | ((c >> 6) & 0x3F));
                    bytes[n++] = (char)(0x80 | (c & 0x3F));
                }
            }
            return bytes_value(bytes, n);
        }
        fprintf(stderr, "cannot build a C value from this object\n");
        exit(2);
    }
    }
    return null_value();
}

/* ---- Errors ---------------------------------------------------------------------------------------------------- */

typedef struct failure {
    margen_status code;
    value name;
    value message;
} failure;

/* After a call: false if it succeeded; else true, with the library's error in *f (taken from the last error). */
static bool failed(margen_status status, failure* f)
{
    if (status == MARGEN_OK)
        return false;
    f->code = status;
    f->name = take_string(margen_last_error_name());
    f->message = take_string(margen_last_error_message());
    return true;
}

/* ---- Listeners ------------------------------------------------------------------------------------------------- */

typedef struct listener_data {
    context* ctx;
    const json* actions;
} listener_data;

static bool string_is(const value* v, const char* text)
{
    return v->kind == V_STRING && v->length == strlen(text) && !memcmp(v->string, text, v->length);
}

static void handle_event(void* user_data, margen_event* event)
{
    listener_data* data = (listener_data*)user_data;
    context* ctx = data->ctx;
    for (size_t i = 0; i < data->actions->length; i++) {
        const json* action = &data->actions->items[i];
        const char* log = json_get_string(action, "log");
        const char* keep = json_get_string(action, "keep");
        const char* append = json_get_string(action, "appendChild");
        if (log && !strcmp(log, "type")) {
            append_log(ctx, take_string(margen_event_type(event)));
        } else if (log && !strcmp(log, "currentTargetIs")) {
            margen_event_target* target = margen_event_current_target(event);
            value* expected = find_var(ctx, json_get_string(action, "var"));
            append_log(ctx, bool_value(target && expected && expected->handle == (void*)target));
            if (target)
                margen_event_target_release(target);
        } else if (log && !strcmp(log, "eventClass")) {
            /* A C listener is given a margen_event*: the class is the interface of the handle type. */
            append_log(ctx, bytes_value("Event", 5));
        } else if (log && !strcmp(log, "text")) {
            const char* text = json_get_string(action, "text");
            append_log(ctx, bytes_value(text, strlen(text)));
        } else if (keep) {
            set_var(ctx, keep, take_handle(H_EVENT, margen_event_retain(event)));
        } else if (append) {
            value* document = find_var(ctx, json_get_string(action, "document"));
            margen_event_target* target = margen_event_current_target(event);
            margen_element* child = NULL;
            margen_node* appended = NULL;
            if (margen_document_create_element((margen_document*)document->handle, margen_str_from_cstr(append), NULL, &child) == MARGEN_OK) {
                if (margen_node_append_child(margen_node_downcast(target), (margen_node*)child, &appended) == MARGEN_OK)
                    margen_node_release(appended);
                margen_element_release(child);
            }
            margen_event_target_release(target);
        }
    }
}

static void free_listener(void* user_data)
{
    free(user_data);
    live_callbacks--;
}

/* ---- Operations ------------------------------------------------------------------------------------------------ */

static void* other_thread_release(void* handle)
{
    margen_release_later(handle, (margen_release_fn)margen_event_target_release);
    return NULL;
}

static margen_str str_of(const value* v) { return (margen_str) { v->string, v->length }; }

static bool flag(const json* dict, const char* name, bool fallback)
{
    const json* v = json_get(dict, name);
    return v && v->kind == JSON_BOOL ? v->boolean : fallback;
}

/* The result of one operation: a value (owned) or the library's error. */
typedef struct outcome {
    bool failed;
    failure error;
    value result;
} outcome;

static outcome ok(value v) { outcome o; memset(&o, 0, sizeof o); o.result = v; return o; }

#define CALL(expression)                                  \
    do {                                                  \
        outcome o_;                                       \
        memset(&o_, 0, sizeof o_);                        \
        if (failed((expression), &o_.error)) {            \
            o_.failed = true;                             \
            return o_;                                    \
        }                                                 \
    } while (0)

static outcome run_operation(context* ctx, const char* op, const json* step, value* on, value* args, size_t argc)
{
    if (!strcmp(op, "Document.new")) {
        /* A new, empty HTML document: the one a window without content holds (the window itself is released at once). */
        margen_window* window = NULL;
        CALL(margen_window_new(NULL, &window));
        margen_document* document = margen_window_document(window);
        margen_window_release(window);
        return ok(take_handle(H_DOCUMENT, document));
    }
    if (!strcmp(op, "Document.createElement")) {
        margen_element* element = NULL;
        CALL(margen_document_create_element((margen_document*)on->handle, str_of(&args[0]), NULL, &element));
        return ok(take_handle(H_ELEMENT, element));
    }
    if (!strcmp(op, "Node.nodeName"))
        return ok(take_string(margen_node_node_name((margen_node*)on->handle)));
    if (!strcmp(op, "Node.firstChild"))
        return ok(take_handle(H_NODE, margen_node_first_child((margen_node*)on->handle)));
    if (!strcmp(op, "Node.hasChildNodes")) {
        bool has = false;
        CALL(margen_node_has_child_nodes((margen_node*)on->handle, &has));
        return ok(bool_value(has));
    }
    if (!strcmp(op, "Node.appendChild")) {
        margen_node* appended = NULL;
        CALL(margen_node_append_child((margen_node*)on->handle, (margen_node*)args[0].handle, &appended));
        return ok(take_handle(H_NODE, appended));
    }
    if (!strcmp(op, "Element.tagName"))
        return ok(take_string(margen_element_tag_name((margen_element*)on->handle)));
    if (!strcmp(op, "Element.id"))
        return ok(take_string(margen_element_id((margen_element*)on->handle)));
    if (!strcmp(op, "Element.setId")) {
        CALL(margen_element_set_id((margen_element*)on->handle, str_of(&args[0])));
        return ok(null_value());
    }
    if (!strcmp(op, "Element.getAttribute")) {
        margen_string s;
        CALL(margen_element_get_attribute((margen_element*)on->handle, str_of(&args[0]), &s));
        return ok(take_string(s));
    }
    if (!strcmp(op, "Element.setAttribute")) {
        CALL(margen_element_set_attribute((margen_element*)on->handle, str_of(&args[0]), str_of(&args[1])));
        return ok(null_value());
    }
    if (!strcmp(op, "Element.classList"))
        return ok(take_handle(H_TOKEN_LIST, margen_element_class_list((margen_element*)on->handle)));
    if (!strcmp(op, "DOMTokenList.add")) {
        margen_str tokens[16];
        for (size_t i = 0; i < argc && i < 16; i++)
            tokens[i] = str_of(&args[i]);
        CALL(margen_dom_token_list_add((margen_dom_token_list*)on->handle, (margen_str_slice) { tokens, argc }));
        return ok(null_value());
    }
    if (!strcmp(op, "DOMTokenList.value"))
        return ok(take_string(margen_dom_token_list_value((margen_dom_token_list*)on->handle)));
    if (!strcmp(op, "DOMTokenList.length"))
        return ok(number_value(margen_dom_token_list_length((margen_dom_token_list*)on->handle)));
    if (!strcmp(op, "EventTarget.addEventListener")) {
        margen_add_event_listener_options options;
        margen_add_event_listener_options_default(&options);
        margen_add_event_listener_options_or_bool choice;
        memset(&choice, 0, sizeof choice);
        const margen_add_event_listener_options_or_bool* passed = NULL;
        if (argc > 2 && args[2].kind == V_BOOL) {
            choice.tag = MARGEN_ADD_EVENT_LISTENER_OPTIONS_OR_BOOL_BOOL;
            choice.value.bool_value = args[2].boolean;
            passed = &choice;
        } else if (argc > 2 && args[2].kind == V_DICT) {
            options.capture = flag(args[2].dict, "capture", false);
            options.once = flag(args[2].dict, "once", false);
            if (json_get(args[2].dict, "passive")) {
                options.has_passive = true;
                options.passive = flag(args[2].dict, "passive", false);
            }
            choice.tag = MARGEN_ADD_EVENT_LISTENER_OPTIONS_OR_BOOL_ADD_EVENT_LISTENER_OPTIONS;
            choice.value.add_event_listener_options = &options;
            passed = &choice;
        }
        margen_event_listener* listener = args[1].kind == V_HANDLE ? (margen_event_listener*)args[1].handle : NULL;
        CALL(margen_event_target_add_event_listener((margen_event_target*)on->handle, str_of(&args[0]), listener, passed));
        return ok(null_value());
    }
    if (!strcmp(op, "EventTarget.dispatchEvent")) {
        bool result = false;
        CALL(margen_event_target_dispatch_event((margen_event_target*)on->handle, (margen_event*)args[0].handle, &result));
        return ok(bool_value(result));
    }
    if (!strcmp(op, "Event.new")) {
        margen_event_init init;
        margen_event_init_default(&init);
        bool given = argc > 1 && args[1].kind == V_DICT;
        if (given) {
            init.bubbles = flag(args[1].dict, "bubbles", false);
            init.cancelable = flag(args[1].dict, "cancelable", false);
            init.composed = flag(args[1].dict, "composed", false);
        }
        margen_event* event = NULL;
        CALL(margen_event_new(str_of(&args[0]), given ? &init : NULL, &event));
        return ok(take_handle(H_EVENT, event));
    }
    if (!strcmp(op, "Event.type"))
        return ok(take_string(margen_event_type((margen_event*)on->handle)));
    if (!strcmp(op, "Event.bubbles"))
        return ok(bool_value(margen_event_bubbles((margen_event*)on->handle)));
    if (!strcmp(op, "Event.currentTarget"))
        return ok(take_handle(H_EVENT_TARGET, margen_event_current_target((margen_event*)on->handle)));
    if (!strcmp(op, "EventListener.new")) {
        listener_data* data = (listener_data*)malloc(sizeof *data);
        data->ctx = ctx;
        data->actions = &json_get(step, "args")->items[0];
        live_callbacks++;
        return ok(take_handle(H_LISTENER, margen_event_listener_new(handle_event, data, free_listener)));
    }
    /* A downcast does not change the reference count: the runner takes a reference of its own for the new value. */
    if (!strcmp(op, "Node.downcast")) {
        margen_node* node = margen_node_downcast((margen_event_target*)args[0].handle);
        return ok(take_handle(H_NODE, node ? margen_node_retain(node) : NULL));
    }
    if (!strcmp(op, "Element.downcast")) {
        margen_element* element = margen_element_downcast((margen_event_target*)args[0].handle);
        return ok(take_handle(H_ELEMENT, element ? margen_element_retain(element) : NULL));
    }
    if (!strcmp(op, "Document.downcast")) {
        margen_document* document = margen_document_downcast((margen_event_target*)args[0].handle);
        return ok(take_handle(H_DOCUMENT, document ? margen_document_retain(document) : NULL));
    }
    if (!strcmp(op, "sameObject"))
        return ok(bool_value(args[0].kind == V_HANDLE && on->kind == V_HANDLE && args[0].handle == on->handle));
    if (!strcmp(op, "isA"))
        return ok(bool_value(is_a(on, args[0].string)));
    if (!strcmp(op, "liveObjects"))
        return ok(number_value(margen_testing_live_objects()));
    if (!strcmp(op, "liveStrings"))
        return ok(number_value(margen_testing_live_strings()));
    if (!strcmp(op, "liveCallbacks"))
        return ok(number_value(live_callbacks));
    if (!strcmp(op, "pendingReleases"))
        return ok(number_value(margen_testing_pending_releases()));
    if (!strcmp(op, "wrongThreadCalls"))
        return ok(number_value(margen_testing_wrong_thread_calls()));
    if (!strcmp(op, "drainReleaseQueue"))
        return ok(number_value((double)margen_drain_release_queue()));
    if (!strcmp(op, "collect"))
        return ok(null_value()); /* C frees by hand: there is nothing to collect */
    if (!strcmp(op, "abiVersion"))
        return ok(number_value(margen_abi_version()));
    if (!strcmp(op, "log")) {
        value v = null_value();
        v.kind = V_LIST;
        v.length = ctx->log_count;
        v.items = ctx->log;
        return ok(v); /* borrowed: the log keeps its values */
    }
    if (!strcmp(op, "reportedErrors")) {
        value v = null_value();
        v.kind = V_LIST; /* a C listener cannot fail, so nothing is ever reported */
        return ok(v);
    }
    fprintf(stderr, "unknown operation %s\n", op);
    exit(2);
}

/* ---- Steps and cases ------------------------------------------------------------------------------------------- */

static bool equals(const value* a, const value* b)
{
    if (a->kind != b->kind)
        return false;
    switch (a->kind) {
    case V_NULL: return true;
    case V_BOOL: return a->boolean == b->boolean;
    case V_NUMBER: return a->number == b->number;
    case V_STRING: return a->length == b->length && !memcmp(a->string, b->string, a->length);
    case V_HANDLE: return a->handle == b->handle;
    case V_LIST:
        if (a->length != b->length)
            return false;
        for (size_t i = 0; i < a->length; i++) {
            if (!equals(&a->items[i], &b->items[i]))
                return false;
        }
        return true;
    case V_DICT: return false;
    }
    return false;
}

static bool matches(context* ctx, const value* actual, const json* expected)
{
    const json* starts = json_get(expected, "startsWith");
    const json* ends = json_get(expected, "endsWith");
    if (starts || ends) {
        if (actual->kind != V_STRING)
            return false;
        bool start_ok = !starts || (actual->length >= starts->length && !memcmp(actual->string, starts->string, starts->length));
        bool end_ok = !ends || (actual->length >= ends->length && !memcmp(actual->string + actual->length - ends->length, ends->string, ends->length));
        return start_ok && end_ok;
    }
    value want = resolve(ctx, expected);
    bool same = equals(actual, &want);
    value_free(&want);
    return same;
}

static char message[1024];

static bool fail(const char* format, ...)
{
    va_list list;
    va_start(list, format);
    vsnprintf(message, sizeof message, format, list);
    va_end(list);
    return false;
}

static bool check_error(const char* op, const failure* error, const json* throws)
{
    for (size_t i = 0; i < throws->length; i++) {
        const char* key = throws->keys[i];
        const json* want = &throws->items[i];
        if (!strcmp(key, "kind")) {
            const char* kind = error->code == MARGEN_TYPE_ERROR ? "TypeError" : "DomException";
            if (strcmp(kind, want->string))
                return fail("%s: the error is a %s, expected %s", op, kind, want->string);
        } else if (!strcmp(key, "code")) {
            if (error->code != (margen_status)want->number)
                return fail("%s: the error's code is %d, expected %g", op, error->code, want->number);
        } else if (!strcmp(key, "name") || !strcmp(key, "message")) {
            const value* got = !strcmp(key, "name") ? &error->name : &error->message;
            if (!string_is(got, want->string))
                return fail("%s: the error's %s is \"%s\", expected \"%s\"", op, key, got->string ? got->string : "", want->string);
        }
    }
    return true;
}

static bool run_step(context* ctx, const json* step)
{
    const char* op = json_get_string(step, "op");
    if (!strcmp(op, "release")) {
        value v = take_var(ctx, json_get_string(step, "var"));
        value_free(&v);
        return true;
    }
    if (!strcmp(op, "dropOnOtherThread")) {
        /* The variable's reference is handed to another thread, which queues its release (margen_release_later). */
        value v = take_var(ctx, json_get_string(step, "var"));
        pthread_t thread;
        pthread_create(&thread, NULL, other_thread_release, v.handle);
        pthread_join(thread, NULL);
        return true;
    }
    value on = null_value();
    if (json_get_string(step, "on"))
        on = resolve(ctx, json_get(step, "on"));
    value args[16];
    size_t argc = 0;
    const json* arg_list = json_get(step, "args");
    if (arg_list && strcmp(op, "EventListener.new")) {
        for (size_t i = 0; i < arg_list->length && i < 16; i++)
            args[argc++] = resolve(ctx, &arg_list->items[i]);
    }
    outcome o = run_operation(ctx, op, step, &on, args, argc);
    for (size_t i = 0; i < argc; i++)
        value_free(&args[i]);
    const json* throws = json_get(step, "throws");
    bool good = true;
    if (throws) {
        if (!o.failed) {
            char got[128];
            describe(&o.result, got, sizeof got);
            good = fail("%s did not fail (it gave %s)", op, got);
        } else {
            good = check_error(op, &o.error, throws);
        }
    } else if (o.failed) {
        good = fail("%s failed: %s: %s", op, o.error.name.string ? o.error.name.string : "", o.error.message.string ? o.error.message.string : "");
    } else {
        const json* expected = json_get(step, "is");
        if (expected && !matches(ctx, &o.result, expected)) {
            char got[128];
            describe(&o.result, got, sizeof got);
            good = fail("%s: got %s", op, got);
        }
        const char* as = json_get_string(step, "as");
        if (good && as) {
            set_var(ctx, as, o.result);
            o.result = null_value();
        }
    }
    value_free(&o.result);
    value_free(&o.error.name);
    value_free(&o.error.message);
    return good;
}

static bool run_case(const json* c)
{
    if (margen_testing_live_objects() != 0)
        return fail("objects left over from an earlier case");
    context ctx;
    memset(&ctx, 0, sizeof ctx);
    const json* steps = json_get(c, "steps");
    bool good = true;
    for (size_t i = 0; good && i < steps->length; i++) {
        if (!run_step(&ctx, &steps->items[i])) {
            char detail[sizeof message + 128];
            snprintf(detail, sizeof detail, "step %zu (%s): %s", i + 1, json_get_string(&steps->items[i], "op"), message);
            memcpy(message, detail, sizeof message - 1);
            message[sizeof message - 1] = 0;
            good = false;
        }
    }
    clear_context(&ctx);
    if (!good)
        return false;
    if (margen_testing_live_objects() != 0)
        return fail("%d engine objects leaked", margen_testing_live_objects());
    if (margen_testing_live_strings() != 0)
        return fail("%d strings leaked", margen_testing_live_strings());
    if (margen_testing_wrong_thread_calls() != 0)
        return fail("%d calls were made off the document thread", margen_testing_wrong_thread_calls());
    return true;
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s CASES.json\n", argv[0]);
        return 2;
    }
    if (!margen_init()) {
        fprintf(stderr, "the engine belongs to another thread\n");
        return 2;
    }
    margen_testing_enable();
    json spec = json_read_file(argv[1]);
    const char* path = getenv("MARGEN_CONFORMANCE_REPORT");
    FILE* report = fopen(path ? path : "conformance-c.txt", "w");
    if (!report) {
        fprintf(stderr, "cannot write the report\n");
        return 2;
    }
    const json* cases = json_get(&spec, "cases");
    size_t count = cases->length;
    int failures = 0;
    for (size_t i = 0; i < cases->length; i++) {
        const json* c = &cases->items[i];
        const char* id = json_get_string(c, "id");
        const char* reason = json_get_string(json_get(c, "notApplicable"), "c");
        if (reason) {
            fprintf(report, "na %s %s\n", id, reason);
        } else if (run_case(c)) {
            fprintf(report, "ok %s\n", id);
        } else {
            fprintf(report, "not ok %s %s\n", id, message);
            fprintf(stderr, "%s: %s\n", id, message);
            failures++;
        }
    }
    fclose(report);
    printf("c: %zu cases, %d failed\n", count, failures);
    json_free(&spec);
    return failures ? 1 : 0;
}
