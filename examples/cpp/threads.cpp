// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Threads: any thread may use any object, and a listener runs on the thread that dispatched.
//
// The engine runs on a thread of its own, the document thread. A call from any other thread is handed to it and waits
// for the result. window.batch runs many calls in one hand-over.
//
// Build and run: sh examples/cpp/run.sh LIBRARY

#include "common.hpp"

#include <future>
#include <sstream>
#include <thread>

int main()
try {
    margen::Window window = open_page();
    margen::Element card = required(window.document().query_selector(".card"), "the card");

    // A listener runs synchronously, inside the call that dispatches the event, on the thread that made that call. What
    // it throws would not reach the engine: it goes to margen::set_callback_error_handler's handler instead.
    std::optional<std::thread::id> ran_on;
    margen::EventListener listener = margen::EventListener::create([&](const margen::Event&) { ran_on = std::this_thread::get_id(); });
    card.add_event_listener("profile-viewed", &listener);
    if (ran_on)
        throw std::runtime_error("nothing has happened yet");
    card.dispatch_event(margen::Event::create("profile-viewed"));
    // dispatch_event has returned, and the listener has already run.
    expect("the listener ran inside dispatch_event, on the thread that dispatched", ran_on == std::this_thread::get_id() ? "true" : "false", "true");

    // Another thread uses the same document. Nothing needs a lock.
    std::async(std::launch::async, [&] {
        margen::Element heading = required(card.query_selector("h1"), "the heading");
        std::istringstream in(heading.text_content().value_or(""));
        std::string word;
        int words = 0;
        while (in >> word)
            ++words;
        card.set_attribute("data-words", std::to_string(words));
    }).get();
    expect("another thread counted the words in the heading and wrote them in", card.get_attribute("data-words").value_or(""), "2");

    // Dispatched from another thread, the listener runs there.
    std::thread::id dispatcher = std::async(std::launch::async, [&] {
        card.dispatch_event(margen::Event::create("profile-viewed"));
        return std::this_thread::get_id();
    }).get();
    expect("a listener dispatched by another thread ran on that thread", ran_on == dispatcher ? "true" : "false", "true");

    std::string made = std::async(std::launch::async, [] {
        try {
            margen::Window other;
            return std::string("allowed");
        } catch (const margen::DomException& error) {
            return error.name();
        }
    }).get();
    expect("a window made on another thread", made, "allowed");

    // Many calls in a row: one hand-over for all of them.
    std::string count = window.batch([&] {
        for (int n = 1; n <= 100; ++n)
            card.set_attribute("data-count", std::to_string(n));
        return card.get_attribute("data-count").value_or("");
    });
    expect("data-count after a batch of 100 updates", count, "100");
    return 0;
} catch (const margen::DomException& error) {
    std::cerr << "failed: " << error.what() << '\n';
    return 1;
}
