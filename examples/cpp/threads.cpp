// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The thread rules: one thread owns the document, and other threads get plain data.
//
// The thread that creates the first Window is the document thread. The library does no locking, so every call on every
// object of that document is made there, and the library calls your listeners there too, from inside your own call.
// Other threads cannot make a window, and what they work on is plain values (strings, numbers) that the document
// thread hands them and takes back.
//
// Build and run: sh examples/cpp/run.sh LIBRARY

#include "common.hpp"

#include <future>
#include <sstream>
#include <thread>

int main()
try {
    // This thread makes the first window, so it is the document thread from here on.
    const std::thread::id document_thread = std::this_thread::get_id();
    margen::Window window = open_page();
    margen::Element card = required(window.document().query_selector(".card"), "the card");

    // A listener runs on the document thread, synchronously, inside the call that dispatches the event. What it
    // throws would not reach the engine: it goes to margen::set_callback_error_handler's handler instead.
    std::optional<std::thread::id> ran_on;
    margen::EventListener listener = margen::EventListener::create([&](const margen::Event&) { ran_on = std::this_thread::get_id(); });
    card.add_event_listener("profile-viewed", &listener);
    if (ran_on)
        throw std::runtime_error("nothing has happened yet");
    card.dispatch_event(margen::Event::create("profile-viewed"));
    // dispatch_event has returned, and the listener has already run.
    expect("the listener ran inside dispatch_event, on the document thread", ran_on == document_thread ? "true" : "false", "true");

    // Another thread cannot make a window: the library belongs to this one. It throws, like any failed call.
    std::string refused = std::async(std::launch::async, [] {
        try {
            margen::Window window;
            return std::string("allowed");
        } catch (const margen::DomException& error) {
            return error.name();
        }
    }).get();
    expect("a window made on another thread", refused, "InvalidStateError");

    // What a worker can do: take a plain value, work on it, and hand a plain value back. The document thread reads
    // the text out, the worker counts, and the document thread writes the result in.
    margen::Element heading = required(card.query_selector("h1"), "the heading");
    std::string text = heading.text_content().value_or("");
    int words = std::async(std::launch::async, [text] {
        std::istringstream in(text);
        std::string word;
        int count = 0;
        while (in >> word)
            ++count;
        return count;
    }).get();
    expect("a worker counted the words in the heading", std::to_string(words), "2");
    card.set_attribute("data-words", std::to_string(words));
    expect("data-words, written on the document thread", card.get_attribute("data-words").value_or(""), "2");
    return 0;
} catch (const margen::DomException& error) {
    std::cerr << "failed: " << error.what() << '\n';
    return 1;
}
