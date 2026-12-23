/*
 * Runs the shared geometry cases (bindings/conformance/geometry.json) through the C++ layer (margen/margen.hpp), against
 * libmargen: what elements report about their position and size in a window that runs the Layout engine.
 *
 *     geometry GEOMETRY.json
 *
 * The test double has no layout, so this runs against the engine only (bindings/conformance/run-engine.sh).
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include <margen/margen.hpp>

#include "../../c/test/json.h"

#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace margen;

namespace {

std::string text(const json* object, const char* key)
{
    const char* value = json_get_string(object, key);
    if (!value)
        throw std::runtime_error(std::string("the case has no ") + key);
    return value;
}

std::vector<double> numbers(const json& list)
{
    std::vector<double> result;
    for (size_t i = 0; i < list.length; ++i)
        result.push_back(list.items[i].number);
    return result;
}

std::vector<double> numbers(const DOMRect& r)
{
    return { r.x(), r.y(), r.width(), r.height() };
}

std::string shown(const std::vector<double>& values)
{
    std::string result = "[";
    for (double value : values)
        result += (result.size() > 1 ? ", " : "") + std::to_string(value);
    return result + "]";
}

void expect(const std::string& what, const std::vector<double>& got, const std::vector<double>& want)
{
    if (got != want)
        throw std::runtime_error(what + " is " + shown(got) + ", not " + shown(want));
}

HTMLElement find(const Document& document, const std::string& selector)
{
    std::optional<Element> element = document.query_selector(selector);
    std::optional<HTMLElement> html = element ? HTMLElement::downcast(*element) : std::nullopt;
    if (!html)
        throw std::runtime_error("no HTML element matches " + selector);
    return *html;
}

void check_elements(const Document& document, const json* elements)
{
    for (size_t i = 0; elements && i < elements->length; ++i) {
        const json& want = elements->items[i];
        std::string selector = text(&want, "selector");
        HTMLElement e = find(document, selector);
        expect("getBoundingClientRect of " + selector, numbers(e.get_bounding_client_rect()), numbers(*json_get(&want, "boundingClientRect")));

        DOMRectList list = e.get_client_rects();
        const json* rects = json_get(&want, "clientRects");
        expect("the number of client rects of " + selector, { double(list.length()) }, { double(rects->length) });
        for (uint32_t n = 0; n < list.length(); ++n)
            expect("getClientRects of " + selector, numbers(*list.item(n)), numbers(rects->items[n]));

        std::optional<Element> parent = e.offset_parent();
        const char* parent_selector = json_get_string(&want, "offsetParent");
        if (parent.has_value() != (parent_selector != nullptr) || (parent && !(*parent == find(document, parent_selector))))
            throw std::runtime_error("offsetParent of " + selector + " is not " + (parent_selector ? parent_selector : "null"));

        expect("offset* of " + selector, { double(e.offset_left()), double(e.offset_top()), double(e.offset_width()), double(e.offset_height()) },
            numbers(*json_get(&want, "offset")));
        expect("client* of " + selector, { double(e.client_left()), double(e.client_top()), double(e.client_width()), double(e.client_height()) },
            numbers(*json_get(&want, "client")));
        expect("scroll* of " + selector, { double(e.scroll_left()), double(e.scroll_top()), double(e.scroll_width()), double(e.scroll_height()) },
            numbers(*json_get(&want, "scroll")));
    }
}

void check_error(const Document& document, const json* want)
{
    HTMLElement e = find(document, text(want, "selector"));
    try {
        e.get_bounding_client_rect();
    } catch (const DomException& error) {
        if (error.name() != text(want, "name"))
            throw std::runtime_error("the error is " + std::string(error.what()));
        const json* says = json_get(want, "says");
        for (size_t i = 0; i < says->length; ++i) {
            if (error.message().find(says->items[i].string) == std::string::npos)
                throw std::runtime_error("the error does not say \"" + std::string(says->items[i].string) + "\": " + error.message());
        }
        return;
    }
    throw std::runtime_error("getBoundingClientRect gave a rectangle instead of an error");
}

void run_case(const json* c)
{
    std::string html = text(c, "html");
    WindowInit init;
    init.html = html;
    init.width = uint32_t(json_get(c, "width")->number);
    init.height = uint32_t(json_get(c, "height")->number);
    init.engines = { Engine::Style, Engine::Layout };
    if (const json* names = json_get(c, "engines")) {
        init.engines.clear();
        for (size_t i = 0; i < names->length; ++i)
            init.engines.push_back(std::string(names->items[i].string) == "Layout" ? Engine::Layout : Engine::Style);
    }
    Window window(init);
    Document document = window.document();
    check_elements(document, json_get(c, "elements"));
    if (const json* change = json_get(c, "change")) {
        find(document, text(change, "selector")).set_attribute(text(change, "attribute"), text(change, "value"));
        check_elements(document, json_get(c, "after"));
    }
    if (const json* error = json_get(c, "error"))
        check_error(document, error);
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s GEOMETRY.json\n", argv[0]);
        return 2;
    }
    margen_testing_enable();
    json spec = json_read_file(argv[1]);
    const json* cases = json_get(&spec, "cases");
    size_t count = cases ? cases->length : 0;
    int failures = 0;
    for (size_t i = 0; i < count; ++i) {
        try {
            run_case(&cases->items[i]);
            if (margen_testing_live_objects())
                throw std::runtime_error(std::to_string(margen_testing_live_objects()) + " engine objects leaked");
        } catch (const std::exception& error) {
            std::fprintf(stderr, "c++ geometry: %s: %s\n", text(&cases->items[i], "id").c_str(), error.what());
            ++failures;
        }
    }
    std::printf("c++ geometry: %zu cases, %d failed\n", count, failures);
    json_free(&spec);
    return failures || !count ? 1 : 0;
}
