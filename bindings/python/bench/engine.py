"""What calls of the Python package cost on the real engine (bindings/bench.py --engine explains the cases).

Run it with MARGEN_LIBRARY set to libmargen. Prints one line per case:

    engine python <direct|handed over> <case> <best> <median>        (nanoseconds per call)

"Direct" makes the calls inside `window.batch`, on the engine's thread; "handed over" on the program's own thread, where
each call waits for the engine's. The loop around the calls is measured too and taken off.
"""

import gc
import os
import statistics
import sys
import time
from pathlib import Path

# MARGEN_BINDINGS is a bindings folder to measure the package of (another commit's), instead of the one next to this file.
BINDINGS = Path(os.environ.get("MARGEN_BINDINGS") or Path(__file__).resolve().parents[2])
sys.path.insert(0, str(BINDINGS / "python" / "src"))

import margen  # noqa: E402

ROUNDS = 9
ROUND_SECONDS = 0.05


def cases():
    window = margen.Window(html="<!doctype html><main><p id=target class='card wide'>text</p></main>")
    document = window.document
    element = document.query_selector("#target")
    parent = document.query_selector("main")
    listening = document.create_element("span")
    listening.add_event_listener("ping", lambda event: None)
    event = margen.Event("ping")

    def nothing(count):
        for _ in range(count):
            element

    def read_number(count):
        for _ in range(count):
            element.node_type

    def read_tag_name(count):
        for _ in range(count):
            element.tag_name

    def read_attribute(count):
        for _ in range(count):
            element.get_attribute("class")

    def set_attribute(count):
        for _ in range(count):
            element.set_attribute("title", "hello, world")

    def read_child(count):
        for _ in range(count):
            parent.first_child

    def query(count):
        for _ in range(count):
            document.query_selector("#target")

    def make_element(count):
        for _ in range(count):
            document.create_element("div")

    def call_listener(count):
        for _ in range(count):
            listening.dispatch_event(event)

    return window, nothing, {
        "read a number": read_number, "read a tag name": read_tag_name, "read an attribute": read_attribute,
        "set an attribute": set_attribute, "read a child": read_child, "query": query, "make an element": make_element,
        "call a listener": call_listener,
    }


def timed(operation, count):
    started = time.perf_counter()
    operation(count)
    return time.perf_counter() - started


def measure(operation):
    """Nanoseconds per call of each round, sorted."""
    count = 100
    while timed(operation, count) < ROUND_SECONDS / 2:
        count *= 2
    return sorted(timed(operation, count) / count * 1e9 for _ in range(ROUNDS))


def measure_all(where, nothing, operations):
    loop = measure(nothing)[0]
    for name, operation in operations.items():
        rounds = measure(operation)
        print(f"engine python {where} {name} {rounds[0] - loop:.0f} {statistics.median(rounds) - loop:.0f}")


window, nothing, operations = cases()
gc.collect()
window.batch(lambda document: measure_all("direct", nothing, operations))
measure_all("handed over", nothing, operations)
