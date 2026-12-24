/*
 * Runs the shared geometry cases (bindings/conformance/geometry.json) through the C API, against libmargen: what
 * elements report about their position and size in a window that runs the Layout engine.
 *
 *     geometry GEOMETRY.json
 *
 * The test double has no layout, so this runs against the engine only (bindings/conformance/run-engine.sh).
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include <margen/margen.h>

#include "json.h"

#include <stdarg.h>

static const char* case_id;
static int failures;

static void failed(const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    fprintf(stderr, "c geometry: %s: ", case_id);
    vfprintf(stderr, format, arguments);
    fprintf(stderr, "\n");
    va_end(arguments);
    failures++;
}

/* Reports a failed call, with the library's error. Returns whether it succeeded. */
static bool ok(margen_status status, const char* what)
{
    if (status == MARGEN_OK)
        return true;
    margen_string message = margen_last_error_message();
    failed("%s: status %d, %s", what, (int)status, message.data ? message.data : "");
    margen_string_free(message);
    return false;
}

static margen_str text(const char* s)
{
    margen_str result = { s, strlen(s) };
    return result;
}

static const char* get(const json* object, const char* key)
{
    const char* value = json_get_string(object, key);
    if (!value)
        failed("the case has no \"%s\"", key);
    return value ? value : "";
}

/* The element a selector names, as an HTMLElement, which every interface it inherits from can be reached from. */
static margen_html_element* find(margen_document* document, const char* selector)
{
    margen_element* element = NULL;
    if (!ok(margen_document_query_selector(document, text(selector), &element), selector))
        return NULL;
    /* A downcast gives the same object: the reference is still the one query_selector gave. */
    margen_html_element* html = element ? margen_html_element_downcast((margen_event_target*)element) : NULL;
    if (!html) {
        failed("no HTML element matches %s", selector);
        if (element)
            margen_element_release(element);
    }
    return html;
}

static void expect_four(const char* selector, const char* member, const double* got, const json* want)
{
    if (!want || want->length != 4) {
        failed("%s of %s needs four numbers in the case", member, selector);
        return;
    }
    for (int i = 0; i < 4; i++) {
        if (got[i] != want->items[i].number) {
            failed("%s of %s is [%g, %g, %g, %g], not [%g, %g, %g, %g]", member, selector, got[0], got[1], got[2], got[3], want->items[0].number,
                want->items[1].number, want->items[2].number, want->items[3].number);
            return;
        }
    }
}

/* Reads a rectangle and releases it. */
static void take_rect(margen_dom_rect* rect, double* out)
{
    out[0] = margen_dom_rect_x(rect);
    out[1] = margen_dom_rect_y(rect);
    out[2] = margen_dom_rect_width(rect);
    out[3] = margen_dom_rect_height(rect);
    margen_dom_rect_release(rect);
}

typedef margen_status (*html_number)(margen_html_element*, int32_t*);
typedef margen_status (*element_number)(margen_element*, int32_t*);

static void check_element(margen_document* document, const json* want)
{
    const char* selector = get(want, "selector");
    margen_html_element* target = find(document, selector);
    if (!target)
        return;
    margen_element* element = (margen_element*)target;
    double got[4] = { 0, 0, 0, 0 };

    margen_dom_rect* bounds = NULL;
    if (ok(margen_element_get_bounding_client_rect(element, &bounds), "getBoundingClientRect")) {
        take_rect(bounds, got);
        expect_four(selector, "getBoundingClientRect", got, json_get(want, "boundingClientRect"));
    }

    margen_dom_rect_list* list = NULL;
    const json* rects = json_get(want, "clientRects");
    if (ok(margen_element_get_client_rects(element, &list), "getClientRects")) {
        uint32_t count = margen_dom_rect_list_length(list);
        if (count != rects->length)
            failed("%s has %u client rects, not %zu", selector, (unsigned)count, rects->length);
        for (uint32_t i = 0; i < count && i < rects->length; i++) {
            margen_dom_rect* rect = NULL;
            if (ok(margen_dom_rect_list_item(list, i, &rect), "DOMRectList.item") && rect) {
                take_rect(rect, got);
                expect_four(selector, "getClientRects", got, &rects->items[i]);
            }
        }
        margen_dom_rect_list_release(list);
    }

    margen_element* parent = NULL;
    if (ok(margen_html_element_offset_parent(target, &parent), "offsetParent")) {
        const char* parent_selector = json_get_string(want, "offsetParent");
        margen_html_element* expected = parent_selector ? find(document, parent_selector) : NULL;
        if ((void*)parent != (void*)expected)
            failed("offsetParent of %s is not %s", selector, parent_selector ? parent_selector : "null");
        if (expected)
            margen_html_element_release(expected);
        if (parent)
            margen_element_release(parent);
    }

    static const html_number offset[4] = { margen_html_element_offset_left, margen_html_element_offset_top, margen_html_element_offset_width,
        margen_html_element_offset_height };
    static const element_number client[4] = { margen_element_client_left, margen_element_client_top, margen_element_client_width,
        margen_element_client_height };
    static const element_number scroll[4] = { margen_element_scroll_left, margen_element_scroll_top, margen_element_scroll_width,
        margen_element_scroll_height };
    int32_t value = 0;
    for (int i = 0; i < 4; i++)
        got[i] = ok(offset[i](target, &value), "offset*") ? value : -1;
    expect_four(selector, "offset*", got, json_get(want, "offset"));
    for (int i = 0; i < 4; i++)
        got[i] = ok(client[i](element, &value), "client*") ? value : -1;
    expect_four(selector, "client*", got, json_get(want, "client"));
    for (int i = 0; i < 4; i++)
        got[i] = ok(scroll[i](element, &value), "scroll*") ? value : -1;
    expect_four(selector, "scroll*", got, json_get(want, "scroll"));
    margen_html_element_release(target);
}

static void check_elements(margen_document* document, const json* elements)
{
    for (size_t i = 0; elements && i < elements->length; i++)
        check_element(document, &elements->items[i]);
}

static void apply_change(margen_document* document, const json* change)
{
    margen_html_element* target = find(document, get(change, "selector"));
    if (!target)
        return;
    ok(margen_element_set_attribute((margen_element*)target, text(get(change, "attribute")), text(get(change, "value"))), "setAttribute");
    margen_html_element_release(target);
}

/* A geometry member must fail with the error the case describes. */
static void check_error(margen_document* document, const json* want)
{
    margen_html_element* target = find(document, get(want, "selector"));
    if (!target)
        return;
    int32_t width = 0;
    if (margen_html_element_offset_width(target, &width) == MARGEN_OK) {
        failed("offsetWidth gave %d instead of an error", (int)width);
    } else {
        margen_string name = margen_last_error_name();
        margen_string message = margen_last_error_message();
        if (strcmp(name.data, get(want, "name")))
            failed("the error is a %s: %s", name.data, message.data);
        const json* says = json_get(want, "says");
        for (size_t i = 0; says && i < says->length; i++) {
            if (!strstr(message.data, says->items[i].string))
                failed("the error does not say \"%s\": %s", says->items[i].string, message.data);
        }
        margen_string_free(name);
        margen_string_free(message);
    }
    margen_html_element_release(target);
}

static void run_case(const json* c)
{
    margen_engine engines[2] = { MARGEN_ENGINE_STYLE, MARGEN_ENGINE_LAYOUT };
    size_t engine_count = 2;
    const json* names = json_get(c, "engines");
    if (names) {
        engine_count = 0;
        for (size_t i = 0; i < names->length && i < 2; i++)
            engines[engine_count++] = strcmp(names->items[i].string, "Layout") ? MARGEN_ENGINE_STYLE : MARGEN_ENGINE_LAYOUT;
    }
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = text(get(c, "html"));
    init.width = (uint32_t)json_get(c, "width")->number;
    init.height = (uint32_t)json_get(c, "height")->number;
    init.engines = engines;
    init.engine_count = engine_count;
    margen_window* window = NULL;
    if (!ok(margen_window_new(&init, &window), "margen_window_new"))
        return;
    margen_document* document = margen_window_document(window);
    check_elements(document, json_get(c, "elements"));
    const json* change = json_get(c, "change");
    if (change) {
        apply_change(document, change);
        check_elements(document, json_get(c, "after"));
    }
    const json* error = json_get(c, "error");
    if (error)
        check_error(document, error);
    margen_document_release(document);
    margen_window_release(window);
    if (margen_testing_live_objects())
        failed("%d engine objects leaked", (int)margen_testing_live_objects());
    if (margen_testing_live_strings())
        failed("%d strings leaked", (int)margen_testing_live_strings());
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s GEOMETRY.json\n", argv[0]);
        return 2;
    }
    if (!margen_init()) {
        fprintf(stderr, "the engine belongs to another thread\n");
        return 2;
    }
    margen_testing_enable();
    json spec = json_read_file(argv[1]);
    const json* cases = json_get(&spec, "cases");
    size_t count = cases ? cases->length : 0;
    for (size_t i = 0; i < count; i++) {
        case_id = json_get_string(&cases->items[i], "id");
        run_case(&cases->items[i]);
    }
    printf("c geometry: %zu cases, %d failures\n", count, failures);
    json_free(&spec);
    return failures || !count ? 1 : 0;
}
