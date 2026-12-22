/*
 * C++ semantics: what the RAII classes promise, written the way a C++ program uses them, and run under AddressSanitizer
 * and UndefinedBehaviorSanitizer where the compiler has them (run.sh). The shared suite (conformance.cpp) checks that C++
 * behaves like every other language; this checks what only C++ has: copies and moves, exceptions, objects outliving the
 * window that made them, lambdas that capture, and threads sharing a document (docs/BINDINGS.md, sections 2, 8, 9, 18).
 *
 *     semantics
 *
 * Exits 0 when every check holds; a failed check prints where and stops the run.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include <margen/margen.hpp>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace margen;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
            std::exit(1); \
        } \
    } while (0)

namespace {

int live() { return margen_testing_live_objects(); }

/* ---- Ownership ------------------------------------------------------------------------------------------------- */

void a_handle_releases_when_it_goes_out_of_scope()
{
    int before = live();
    {
        Document document = Window().document();
        {
            Element element = document.create_element("div");
            CHECK(live() == before + 2);
        }
        CHECK(live() == before + 1); /* an element nobody holds is freed */
    }
    CHECK(live() == before);
}

void a_copy_shares_the_object_and_a_move_empties_the_source()
{
    int before = live();
    {
        Document document = Window().document();
        Element element = document.create_element("p");
        Element copy = element;
        CHECK(live() == before + 2); /* one object, two references */
        CHECK(copy.as_raw() == element.as_raw());
        Element moved = std::move(element);
        CHECK(moved.as_raw() == copy.as_raw());
        CHECK(element.as_raw() == nullptr); /* a moved-from handle holds nothing and releases nothing */
        copy = Document(document).create_element("b"); /* assignment drops the old reference */
        CHECK(live() == before + 3);
    }
    CHECK(live() == before);
}

void the_document_outlives_the_window_and_children_outlive_their_handles()
{
    int before = live();
    {
        std::optional<Window> window = Window();
        Document document = window->document();
        window.reset(); /* use after the window is gone: the document is its own reference */
        Element paragraph = document.create_element("p");
        document.append_child(paragraph);
        paragraph = document.create_element("span"); /* the first paragraph is held by the tree only now */
        CHECK(document.first_child().has_value());
        CHECK(document.first_child()->node_name() == "P");
        CHECK(live() == before + 3);
    }
    CHECK(live() == before);
}

void downcast_gives_a_new_reference_or_nothing()
{
    int before = live();
    {
        Document document = Window().document();
        Element element = document.create_element("i");
        std::optional<Element> again = Element::downcast(element);
        CHECK(again.has_value() && again->as_raw() == element.as_raw());
        CHECK(!Element::downcast(document).has_value()); /* a document is not an element */
        element = document.create_element("u");
        CHECK(live() == before + 3); /* the downcast kept the first element alive on its own reference */
        again.reset();
        CHECK(live() == before + 2);
    }
    CHECK(live() == before);
}

/* ---- Exceptions ------------------------------------------------------------------------------------------------ */

void a_failing_call_throws_and_leaks_nothing()
{
    int before = live();
    int strings = margen_testing_live_strings();
    {
        Document document = Window().document();
        bool thrown = false;
        try {
            document.create_element("two words");
        } catch (const DomException& error) {
            thrown = true;
            CHECK(error.name() == "InvalidCharacterError");
            CHECK(std::string(error.what()).find("InvalidCharacterError") != std::string::npos);
        }
        CHECK(thrown);
        Element fine = document.create_element("ok"); /* the failure changed nothing */
        CHECK(fine.tag_name() == "OK");
    }
    CHECK(live() == before);
    CHECK(margen_testing_live_strings() == strings);
}

void a_listener_is_kept_by_the_element_it_is_added_to()
{
    int before = live();
    {
        Document document = Window().document();
        Element element = document.create_element("div");
        auto calls = std::make_shared<int>(0);
        EventListener listener = EventListener::create([calls](const Event&) { ++*calls; });
        element.add_event_listener("ping", &listener);
        CHECK(element.dispatch_event(Event::create("ping")));
        CHECK(*calls == 1);
        CHECK(calls.use_count() == 2); /* the lambda's copy lives in the listener */
        listener = EventListener::from_owned(nullptr); /* drop our reference; the element's list still holds it */
        CHECK(calls.use_count() == 2);
    }
    CHECK(live() == before);
}

void a_lambda_is_freed_once_when_the_listener_is_gone()
{
    auto token = std::make_shared<int>(0);
    {
        Document document = Window().document();
        Element element = document.create_element("div");
        EventListener listener = EventListener::create([token](const Event&) {});
        element.add_event_listener("ping", &listener);
        CHECK(token.use_count() == 2);
    }
    CHECK(token.use_count() == 1); /* the element is gone, its listener with it, and the lambda's capture */
}

/* ---- Threads (section 18) -------------------------------------------------------------------------------------- */

void many_threads_share_one_document()
{
    int before = live();
    {
        Document document = Window().document();
        Element root = document.create_element("div");
        DOMTokenList tokens = root.class_list();
        std::vector<std::thread> threads;
        for (int index = 0; index < 8; index++) {
            threads.emplace_back([&document, &root, tokens, index] {
                for (int n = 0; n < 40; n++) {
                    Element child = document.create_element("p");
                    std::string token = "t" + std::to_string(index) + "-" + std::to_string(n);
                    tokens.add({ token });
                    root.append_child(child);
                }
            });
        }
        for (auto& thread : threads)
            thread.join();
        CHECK(tokens.length() == 8 * 40);
    }
    CHECK(live() == before);
}

void a_listener_runs_on_the_thread_that_dispatched()
{
    int before = live();
    {
        Document document = Window().document();
        Element element = document.create_element("div");
        std::atomic<std::thread::id> heard_on {};
        std::atomic<int> count { 0 };
        EventListener listener = EventListener::create([&](const Event&) {
            heard_on = std::this_thread::get_id();
            ++count;
        });
        element.add_event_listener("ping", &listener);
        std::thread::id dispatcher;
        std::thread thread([&] {
            dispatcher = std::this_thread::get_id();
            element.dispatch_event(Event::create("ping"));
        });
        thread.join();
        CHECK(count == 1);
        CHECK(heard_on.load() == dispatcher);
        CHECK(heard_on.load() != std::this_thread::get_id());
    }
    CHECK(live() == before);
}

void a_handle_may_be_dropped_on_another_thread()
{
    int before = live();
    Document document = Window().document();
    auto element = std::make_unique<Element>(document.create_element("span"));
    CHECK(live() == before + 2);
    std::thread([moved = std::move(element)]() mutable { moved.reset(); }).join();
    CHECK(live() == before + 1);
    document = Document::from_owned(nullptr);
    CHECK(live() == before);
}

void a_batch_runs_on_the_document_thread_and_carries_exceptions_back()
{
    int before = live();
    {
        Window window;
        Document document = window.document();
        std::thread::id inside;
        int made = window.batch([&] {
            inside = std::this_thread::get_id();
            int count = 0;
            for (; count < 100; count++)
                document.create_element("i");
            return count;
        });
        CHECK(made == 100);
        CHECK(inside != std::this_thread::get_id());
        bool thrown = false;
        try {
            window.batch([]() -> int { throw std::runtime_error("from the batch"); });
        } catch (const std::runtime_error& error) {
            thrown = std::string(error.what()) == "from the batch";
        }
        CHECK(thrown);
    }
    CHECK(live() == before);
}

/* What one call costs on the document thread (inside a batch) and from another thread (handed over). Printed, and the run
   records it (docs/BINDINGS.md, "Cost of a call"). */
void what_a_call_costs()
{
    Window window;
    Element element = window.document().create_element("div");
    DOMTokenList tokens = element.class_list();
    auto per_call = [&](int calls) {
        unsigned sink = 0;
        for (int i = 0; i < 200; i++)
            sink += tokens.length();
        auto started = std::chrono::steady_clock::now();
        for (int i = 0; i < calls; i++)
            sink += tokens.length();
        double nanoseconds = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - started).count() / calls;
        CHECK(sink != 1u);
        return nanoseconds;
    };
    double on = window.batch([&] { return per_call(200000); });
    double off = per_call(5000);
    std::printf("c++ per call, classList.length: %.0f ns on the document thread, %.0f ns from another thread\n", on, off);
    CHECK(off < 1e6);
}

}

int main()
{
    CHECK(init());
    margen_testing_enable();
    a_handle_releases_when_it_goes_out_of_scope();
    a_copy_shares_the_object_and_a_move_empties_the_source();
    the_document_outlives_the_window_and_children_outlive_their_handles();
    downcast_gives_a_new_reference_or_nothing();
    a_failing_call_throws_and_leaks_nothing();
    a_listener_is_kept_by_the_element_it_is_added_to();
    a_lambda_is_freed_once_when_the_listener_is_gone();
    many_threads_share_one_document();
    a_listener_runs_on_the_thread_that_dispatched();
    a_handle_may_be_dropped_on_another_thread();
    a_batch_runs_on_the_document_thread_and_carries_exceptions_back();
    what_a_call_costs();
    CHECK(live() == 0);
    CHECK(margen_testing_live_strings() == 0);
    CHECK(margen_testing_wrong_thread_calls() == 0);
    std::printf("c++ semantics: all checks passed\n");
    return 0;
}
