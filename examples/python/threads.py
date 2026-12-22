# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

"""Threads: any thread may use any object, and a listener runs on the thread that dispatched.

The engine runs on a thread of its own, the document thread. A call from any other thread is handed to it and waits for
the result, with the interpreter lock free meanwhile. `window.batch` runs many calls in one hand-over, and every call
has an `_async` form for asyncio.

Run it with `sh examples/python/run.sh LIBRARY`.
"""

import threading

import margen

from common import expect, open_page


def run_on_another_thread(function):
    """Runs `function()` on a thread of its own and returns what it returned."""
    result = []
    worker = threading.Thread(target=lambda: result.append(function()))
    worker.start()
    worker.join()
    return result[0]


window = open_page()
card = window.document.query_selector(".card")

# A listener runs synchronously, inside the call that dispatches the event, on the thread that made that call. What it
# raises does not reach the engine or the caller: it is printed, and the other listeners still run.
ran_on = []
card.add_event_listener("profile-viewed", lambda event: ran_on.append(threading.get_ident()))
assert ran_on == [], "nothing has happened yet"
card.dispatch_event(margen.Event("profile-viewed"))
# `dispatch_event` has returned, and the listener has already run.
expect("the listener ran inside dispatch_event, on the thread that dispatched", str(ran_on == [threading.get_ident()]).lower(), "true")


def count_words():
    card.set_attribute("data-words", str(len(card.query_selector("h1").text_content.split())))


# Another thread uses the same document. Nothing needs a lock.
run_on_another_thread(count_words)
expect("another thread counted the words in the heading and wrote them in", card.get_attribute("data-words"), "2")


def dispatch():
    ran_on.clear()
    card.dispatch_event(margen.Event("profile-viewed"))
    return ran_on == [threading.get_ident()]


# Dispatched from another thread, the listener runs there.
expect("a listener dispatched by another thread ran on that thread", str(run_on_another_thread(dispatch)).lower(), "true")


def make_a_window():
    try:
        margen.Window()
    except margen.DomException as error:
        return error.name
    return "allowed"


expect("a window made on another thread", run_on_another_thread(make_a_window), "allowed")


def count_to_a_hundred(_document):
    for n in range(1, 101):
        card.set_attribute("data-count", str(n))
    return card.get_attribute("data-count")


# Many calls in a row: one hand-over for all of them.
expect("data-count after a batch of 100 updates", window.batch(count_to_a_hundred), "100")
