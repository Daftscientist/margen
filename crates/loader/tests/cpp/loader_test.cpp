// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// The C++ layer, margen/loader.hpp, tested from C++20: hooks from lambdas, a reply answered from another thread,
// controls with rules and a log, and record then replay. Run by tests/cpp_api.rs, which calls margen_loader_cpp_tests()
// and expects no failed check.
#include <margen/loader.hpp>

#include <cstdio>
#include <stdexcept>
#include <thread>

extern "C" int margen_loader_cpp_tests();

namespace {

int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::fprintf(stderr, "loader_test.cpp:%d: check failed: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (0)

using namespace margen::load;

Hook site()
{
    return Hook([](const Request& request, Reply reply) {
        if (request.url() == "https://example.com/style.css")
            reply.send(Response(200).header("Content-Type", "text/css").body("p { color: green }"));
        else if (request.url() == "https://fonts.example/f.woff2") {
            // Answered from another thread, as a host's own network code would.
            std::thread([reply = std::move(reply)]() mutable {
                reply.send(Response(200).header("Content-Type", "font/woff2").body(std::string_view("\x00\x01\x02", 3)));
            }).detach();
        } else
            reply.fail(MARGEN_LOAD_ERROR_NOT_FOUND, "no such file");
    });
}

void testHooks()
{
    Hook hook = site();
    Outcome css = fetch(hook, Request("https://example.com/style.css", MARGEN_LOAD_KIND_STYLE));
    CHECK(css.ok());
    CHECK(css.response()->text() == "p { color: green }");
    CHECK(css.response()->header("content-type") == "text/css");

    Outcome font = fetch(hook, Request("https://fonts.example/f.woff2", MARGEN_LOAD_KIND_FONT));
    CHECK(font.ok());
    CHECK(font.response()->body().size() == 3);

    Outcome missing = fetch(hook, Request("https://example.com/none", MARGEN_LOAD_KIND_OTHER));
    CHECK(!missing.ok());
    CHECK(missing.error_kind() == MARGEN_LOAD_ERROR_NOT_FOUND);
    CHECK(missing.error_message() == "no such file");

    // The request a hook sees.
    std::optional<std::string> origin;
    std::vector<std::pair<std::string, std::string>> headers;
    Hook inspect([&](const Request& request, Reply reply) {
        origin = request.origin();
        headers = request.headers();
        CHECK(request.kind() == MARGEN_LOAD_KIND_FONT);
        CHECK(request.mode() == MARGEN_LOAD_MODE_CORS);
        reply.send(Response(204));
    });
    Request request("https://fonts.example/a.woff2", MARGEN_LOAD_KIND_FONT);
    request.set_mode(MARGEN_LOAD_MODE_CORS).set_origin("https://example.com").set_header("Accept", "*/*");
    CHECK(fetch(inspect, request).response()->status() == 204);
    CHECK(origin == "https://example.com");
    CHECK(headers.size() == 1 && headers[0].first == "Accept");
}

// A hook that just returns its response, and what an exception in a hook does.
void testReturningAndThrowingHooks()
{
    Hook simple([](const Request& request) {
        if (request.kind() != MARGEN_LOAD_KIND_STYLE)
            throw std::runtime_error("only style sheets here");
        return Response(200).header("Content-Type", "text/css").body("p { color: green }");
    });
    CHECK(fetch(simple, Request("https://example.com/style.css", MARGEN_LOAD_KIND_STYLE)).response()->text() == "p { color: green }");
    Outcome threw = fetch(simple, Request("https://example.com/a.png", MARGEN_LOAD_KIND_IMAGE));
    CHECK(!threw.ok() && threw.error_kind() == MARGEN_LOAD_ERROR_NETWORK && threw.error_message() == "only style sheets here");

    Hook careless([](const Request&, Reply) { throw 1; });
    CHECK(fetch(careless, Request("https://example.com/a.png", MARGEN_LOAD_KIND_IMAGE)).error_kind() == MARGEN_LOAD_ERROR_CANCELLED);
}

void testControlsAndRecording()
{
    Recording recording;
    Controls controls(site());
    controls.deny(Rule().host("*.ads.example")).allow(Rule().scheme("https")).record(recording);
    Hook hook = controls.hook();
    CHECK(fetch(hook, Request("https://example.com/style.css", MARGEN_LOAD_KIND_STYLE)).ok());
    CHECK(fetch(hook, Request("https://x.ads.example/a.css", MARGEN_LOAD_KIND_STYLE)).error_kind() == MARGEN_LOAD_ERROR_REFUSED);
    CHECK(fetch(hook, Request("https://localhost/a.css", MARGEN_LOAD_KIND_STYLE)).error_kind() == MARGEN_LOAD_ERROR_REFUSED);
    bool threw = false;
    try {
        controls.allow_private_addresses(true);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    CHECK(threw);

    auto log = controls.log();
    CHECK(log.size() == 3);
    CHECK(log[0].loaded && log[0].status == 200 && log[0].bytes == 18);
    CHECK(!log[1].loaded && log[1].error_kind == MARGEN_LOAD_ERROR_REFUSED && log[1].message.find("deny rule 1") != std::string::npos);
    CHECK(log[2].message.find("localhost") != std::string::npos);

    Recording restored = Recording::load(recording.save());
    CHECK(restored.size() == 1);
    Outcome replayed = fetch(restored.replay(), Request("https://example.com/style.css", MARGEN_LOAD_KIND_STYLE));
    CHECK(replayed.ok() && replayed.response()->text() == "p { color: green }");
}

} // namespace

int margen_loader_cpp_tests()
{
    failures = 0;
    testHooks();
    testReturningAndThrowingHooks();
    testControlsAndRecording();
    return failures;
}
