# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

"""The thread rules: one thread owns the document, and other threads get plain data.

The thread that creates the first `Window` is the document thread. The library does no locking, so every call on every
object of that document is made there, and the library calls your listeners there too, from inside your own call.
Other threads cannot make a window, and what they work on is plain values (strings, numbers) that the document thread
hands them and takes back. Python threads and `concurrent.futures` workers are fine for that.

Run it with `sh examples/python/run.sh LIBRARY`.
"""

import threading

import margen

from common import expect


def run_on_another_thread(function, *arguments):
    """Runs `function(*arguments)` on a thread of its own and returns what it returned."""
    result = []
    worker = threading.Thread(target=lambda: result.append(function(*arguments)))
    worker.start()
    worker.join()
    return result[0]


# This thread makes the first window, so it is the document thread from here on.
document_thread = threading.get_ident()
window = margen.Window()
document = window.document
card = document.create_element("article")
card.set_attribute("data-title", "Ada Lovelace")
document.append_child(card)

# A listener runs on the document thread, synchronously, inside the call that dispatches the event.
ran_on = []
listener = margen.EventListener(lambda event: ran_on.append(threading.get_ident()))
card.add_event_listener("profile-viewed", listener)
assert ran_on == [], "nothing has happened yet"
card.dispatch_event(margen.Event("profile-viewed"))
# `dispatch_event` has returned, and the listener has already run.
expect("the listener ran inside dispatch_event, on the document thread", str(ran_on == [document_thread]).lower(), "true")


def make_a_window():
    """Another thread tries to make a window: refused, because the library belongs to the document thread."""
    try:
        margen.Window()
    except margen.DomException as error:
        return error.name
    return "allowed"


expect("a window made on another thread", run_on_another_thread(make_a_window), "InvalidStateError")

# What a worker can do: take a plain value, work on it, and hand a plain value back. The document thread reads the
# text out, the worker counts, and the document thread writes the result in.
title = card.get_attribute("data-title")
words = run_on_another_thread(lambda text: len(text.split()), title)
expect("a worker counted the words in the title", str(words), "2")
card.set_attribute("data-words", str(words))
expect("data-words, written on the document thread", card.get_attribute("data-words"), "2")
