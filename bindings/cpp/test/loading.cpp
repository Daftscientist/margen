/*
 * The Load engine through the C++ layer (margen/margen.hpp and margen/loader.hpp), against libmargen: the shared page of
 * bindings/conformance/loading, whose parts a load hook reads from that directory, and hooks that misbehave.
 *
 *     loading DIRECTORY
 *
 * The test double loads nothing, so this runs against the engine only (bindings/conformance/run-engine.sh).
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include <margen/margen.hpp>

#include "../../c/test/json.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace margen;

namespace {

const std::string site_url = "https://example.com/";

void check(bool condition, const std::string& what)
{
    if (!condition)
        throw std::runtime_error(what);
}

std::optional<std::string> read_file(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
        return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(file), {});
}

Element find(const Window& window, const std::string& selector)
{
    std::optional<Element> element = window.document().query_selector(selector);
    check(element.has_value(), "no element matches " + selector);
    return *element;
}

std::vector<double> rect(const Window& window, const std::string& selector)
{
    DOMRect r = find(window, selector).get_bounding_client_rect();
    return { r.x(), r.y(), r.width(), r.height() };
}

std::vector<double> natural(const Window& window, const std::string& selector)
{
    HTMLImageElement image = HTMLImageElement::downcast(find(window, selector)).value();
    return { double(image.natural_width()), double(image.natural_height()) };
}

/* Everything the page is compared by: geometry and natural sizes, by the names expected.json has for them. */
std::map<std::string, std::vector<double>> wanted(const json& expected)
{
    std::map<std::string, std::vector<double>> result;
    for (const char* member : { "boundingClientRect", "natural" }) {
        const json* list = json_get(&expected, member);
        for (size_t i = 0; i < list->length; ++i) {
            auto& numbers = result[std::string(member) + " " + list->keys[i]];
            for (size_t n = 0; n < list->items[i].length; ++n)
                numbers.push_back(list->items[i].items[n].number);
        }
    }
    return result;
}

void check_page(const Window& window, const json& expected)
{
    for (auto& [name, numbers] : wanted(expected)) {
        std::string selector = name.substr(name.find(' ') + 1);
        auto got = name.starts_with("natural") ? natural(window, selector) : rect(window, selector);
        std::string shown;
        for (double number : got)
            shown += " " + std::to_string(number);
        check(got == numbers, name + " is" + shown);
    }
}

Window make_window(const std::string& html, Load load)
{
    return Window({ .html = html, .base_url = site_url, .width = 800, .engines = { Engine::Style, Engine::Layout, std::move(load) } });
}

void the_shared_page(const std::string& directory, const json& expected)
{
    std::string html = read_file(directory + "/index.html").value();
    std::vector<std::string> asked;
    load::Hook site([&](const load::Request& request) {
        std::string name = request.url().substr(site_url.size());
        asked.push_back(name);
        std::optional<std::string> body = read_file(directory + "/" + name);
        if (!body)
            return load::Response(404);
        std::string extension = name.substr(name.rfind('.') + 1);
        return load::Response(200).header("Content-Type", json_get_string(json_get(&expected, "types"), extension.c_str())).body(*body);
    });
    load::Recording recording;
    load::Controls controls(site);
    controls.record(recording);

    Window window = make_window(html, Load(controls.hook()));
    check(window.document().get_ready_state() == DocumentReadyState::Interactive, "the page is not loaded before it is waited for");
    check(asked.empty(), "making the window calls no hook");
    int loads = 0;
    EventListener listener = EventListener::create([&](const Event&) { ++loads; });
    window.event_target().add_event_listener("load", &listener);
    window.loaded();
    check(window.document().get_ready_state() == DocumentReadyState::Complete, "the page is complete");
    check(loads == 1, "the window's load event fires once");
    check(window.poll_loaded(), "there is nothing left to load");
    std::sort(asked.begin(), asked.end());
    std::vector<std::string> requests;
    const json* list = json_get(&expected, "requests");
    for (size_t i = 0; i < list->length; ++i)
        requests.push_back(list->items[i].string);
    check(asked == requests, "each part of the page is asked for once");
    check(controls.log().size() == requests.size(), "the log has every request");
    check_page(window, expected);

    /* Again from the recording's bytes, without the directory. */
    load::Recording kept = load::Recording::load(recording.save());
    Window again = make_window(html, Load(kept.replay()));
    again.loaded();
    check(asked.size() == requests.size(), "a replay asks the recording only");
    check_page(again, expected);
}

const std::string sheet = "<!doctype html><link rel=stylesheet href=a.css><p>x</p>";

load::Response css(std::string_view text)
{
    return load::Response(200).header("Content-Type", "text/css").body(text);
}

void other_hooks()
{
    std::thread worker;
    Window later = make_window(sheet, Load([&](const load::Request&, load::Reply reply) {
        worker = std::thread([reply = std::move(reply)]() mutable {
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
            reply.send(css("p { width: 90px }"));
        });
    }));
    later.loaded();
    worker.join();
    check(rect(later, "p")[2] == 90, "an answer may come from another thread");

    std::optional<Window> shared;
    shared = make_window(sheet, Load([&](const load::Request&) {
        /* The engine is free while the hook runs. */
        find(*shared, "p").set_attribute("class", "asked");
        return css(".asked { width: 80px }");
    }));
    shared->loaded();
    check(rect(*shared, "p")[2] == 80, "a hook may use the window");
    shared.reset();

    Window failing = make_window(sheet, Load([](const load::Request&) -> load::Response { throw std::runtime_error("the hook failed"); }));
    int errors = 0;
    EventListener listener = EventListener::create([&](const Event&) { ++errors; });
    find(failing, "link").add_event_listener("error", &listener);
    failing.loaded();
    check(errors == 1, "an exception in the hook is a failed load");

    /* Never answered: the time limit ends it. The answer after it, and after the window, is ignored. */
    std::optional<load::Reply> late;
    {
        Window waiting = make_window(sheet, Load([&](const load::Request&, load::Reply reply) { late.emplace(std::move(reply)); }).limit(MARGEN_LOAD_LIMIT_REQUEST_TIMEOUT, 50));
        waiting.loaded();
        check(waiting.document().get_ready_state() == DocumentReadyState::Complete, "the page is complete without its sheet");
        check(waiting.has_engine(Engine::Layout), "has_engine");
    }
    late->send(css("p { width: 1px }"));
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s DIRECTORY\n", argv[0]);
        return 2;
    }
    margen::init();
    margen_testing_enable();
    json expected = json_read_file((std::string(argv[1]) + "/expected.json").c_str());
    int failures = 0;
    auto run = [&](const char* name, const std::function<void()>& test) {
        try {
            test();
        } catch (const std::exception& error) {
            std::fprintf(stderr, "c++ loading: %s: %s\n", name, error.what());
            ++failures;
        }
    };
    run("the shared page", [&] { the_shared_page(argv[1], expected); });
    run("other hooks", other_hooks);
    json_free(&expected);
    if (margen_testing_live_objects() || margen_testing_live_strings()) {
        std::fprintf(stderr, "c++ loading: %d objects and %d strings leaked\n", int(margen_testing_live_objects()), int(margen_testing_live_strings()));
        ++failures;
    }
    std::printf("c++ loading: %d failures\n", failures);
    return failures ? 1 : 0;
}
