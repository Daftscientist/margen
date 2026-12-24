// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include <iostream>
#include <margen/margen.hpp>
#include <thread>

// The request ends with this call, so take what you need from it. The reply is yours to keep.
void answer(const margen::load::Request& request, margen::load::Reply reply) {
    std::string css = "h1 { content: '" + request.url() + "' }";
    std::thread([css, reply = std::move(reply)]() mutable {
        reply.send(margen::load::Response(200).header("Content-Type", "text/css").body(css));
    }).detach();
}

int main() {
    margen::Window window({
        .html = "<link rel=stylesheet href='https://example.com/theme.css'><h1>Hello</h1>",
        .engines = { margen::Load(answer) },
    });
    window.loaded();
    std::cout << window.document().style_sheets().length() << " sheet\n";
}
