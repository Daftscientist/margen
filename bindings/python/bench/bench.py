"""Per-call overhead of the Python package: what one crossing into the library costs.

Run it with bench.sh (builds the C test double first), or by hand with MARGEN_LIBRARY set. Prints one line per case:

    bench python <case> <nanoseconds per operation>

The cases are the same in every language (bindings/bench.py explains them). The test double does almost no work, so
the numbers are the cost of the binding itself: argument conversion, the foreign call and wrapping the result.
"""

import gc
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))

import margen  # noqa: E402
from margen import _runtime  # noqa: E402

TARGET_SECONDS = 0.25


def measure(operation, unit=1):
    """Nanoseconds per `unit` for a function that runs a batch: it takes the number of repetitions."""
    count = 1000
    while True:
        started = time.perf_counter()
        operation(count)
        elapsed = time.perf_counter() - started
        if elapsed >= TARGET_SECONDS / 4:
            break
        count *= 4
    best = elapsed / count
    for _ in range(3):
        started = time.perf_counter()
        operation(count)
        best = min(best, (time.perf_counter() - started) / count)
    return best * 1e9 / unit


def main():
    margen.load()
    abi_version = _runtime.Function("margen_abi_version", [], _runtime.c_int32)
    document = margen.Document()
    element = document.create_element("div")
    document.append_child(element)
    target = document.create_element("span")
    target.add_event_listener("ping", margen.EventListener(lambda event: None))
    event = margen.Event(document, "ping")

    def no_op(count):
        call = abi_version
        for _ in range(count):
            call()

    def string_round_trip(count):
        for _ in range(count):
            element.id = "hello, world"
            element.id

    def retain_release(count):
        for _ in range(count):
            document.first_child

    def callback(count):
        for _ in range(count):
            target.dispatch_event(event)

    gc.collect()
    results = [
        ("no-op call", measure(no_op)),
        ("string round trip", measure(string_round_trip)),
        ("handle retain and release", measure(retain_release)),
        ("callback", measure(callback)),
    ]
    for name, nanoseconds in results:
        print(f"bench python {name} {nanoseconds:.0f}")


main()
