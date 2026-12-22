"""Python semantics: how the objects behave under Python's own rules, not only what the calls return. The suite of the
shared cases (test_conformance.py) checks that Python behaves like every other language; this checks what only Python
has: reference counting and the cycle collector, weak references, context managers, equality and hashing, errors as
exceptions, threads with and without a GIL (including free-threaded builds), and objects outliving their window.

Run with the rest: python3 -m unittest discover -s tests -v   (against the test double, or MARGEN_LIBRARY=libmargen).
"""

import gc
import sys
import threading
import unittest
import weakref

from test_dom import Common, _td, live_objects, margen


class Lifetime(Common):
    def test_reference_counting_releases_at_once_without_the_collector(self):
        gc.disable()
        try:
            document = margen.Window().document
            element = document.create_element("div")
            self.assertEqual(_live(), 2)
            del element
            self.assertEqual(_live(), 1, "the last reference went, so did the object, with no collection")
            del document
            self.assertEqual(_live(), 0)
        finally:
            gc.enable()

    def test_a_wrapper_in_a_cycle_waits_for_the_collector_and_is_then_released(self):
        gc.disable()
        try:
            document = margen.Window().document

            class Holder:
                pass

            holder = Holder()
            holder.element = document.create_element("div")
            holder.itself = holder
            del holder
            self.assertEqual(_live(), 2, "a cycle is not freed by reference counting")
            gc.collect()
            margen.drain_release_queue()   # what the collector finds is released by the next call into the library
            self.assertEqual(_live(), 1, "the cycle collector found it and the wrapper released its reference")
            del document
        finally:
            gc.enable()

    def test_a_listener_that_refers_to_its_target_weakly_does_not_keep_it(self):
        """A listener that captures its own target strongly makes a loop through the engine (element, its listener, the
        closure, the wrapper, the element) that Python's collector cannot see: capture a weak reference instead."""
        document = margen.Window().document
        element = document.create_element("div")
        weak = weakref.ref(element)
        names = []
        element.add_event_listener("ping", margen.EventListener(lambda event: names.append(weak().tag_name)))
        element.dispatch_event(margen.Event("ping"))
        self.assertEqual(names, ["DIV"])
        del element
        gc.collect()
        self.assertEqual(live_objects(), 1, "only the document is left")
        del document

    def test_weak_references_to_wrappers(self):
        document = margen.Window().document
        element = document.create_element("div")
        reference = weakref.ref(element)
        self.assertIs(reference(), element)
        del element
        self.assertIsNone(reference(), "the wrapper is gone, and its engine object with it")
        del document

    def test_an_object_outlives_the_window_that_made_it(self):
        window = margen.Window()
        document = window.document
        element = document.create_element("div")
        document.append_child(element)
        del window
        gc.collect()
        self.assertEqual(element.tag_name, "DIV")
        self.assertEqual(document.first_child, element)
        del element, document


class ContextManagers(Common):
    def test_with_closes_the_window_at_the_end_and_keeps_what_was_taken_from_it(self):
        with margen.Window(width=640, height=480) as window:
            self.assertEqual(window.inner_width, 640)
            document = window.document
        with self.assertRaises(ValueError):
            window.inner_width
        with self.assertRaises(ValueError):
            window.document
        window.close()   # closing twice is fine
        self.assertEqual(document.create_element("p").tag_name, "P")
        self.assertIn("closed", repr(window))
        del document

    def test_an_error_in_the_block_still_closes_the_window(self):
        window = margen.Window()
        with self.assertRaises(ZeroDivisionError):
            with window:
                1 / 0
        with self.assertRaises(ValueError):
            window.inner_width

    def test_a_window_that_is_closed_cannot_be_entered(self):
        window = margen.Window()
        window.close()
        with self.assertRaises(ValueError):
            with window:
                pass


class ObjectProtocol(Common):
    def test_equality_and_hashing_follow_the_engine_object(self):
        document = margen.Window().document
        a = document.create_element("div")
        b = margen.Element.downcast(a)
        c = document.create_element("div")
        self.assertEqual(a, b)
        self.assertIsNot(a, b)
        self.assertNotEqual(a, c)
        self.assertEqual(hash(a), hash(b))
        self.assertEqual(len({a, b, c}), 2)
        self.assertNotEqual(a, "div")
        del a, b, c, document

    def test_wrappers_cannot_be_copied_or_pickled(self):
        import copy
        import pickle

        document = margen.Window().document
        element = document.create_element("div")
        for attempt in (pickle.dumps, copy.copy, copy.deepcopy):
            with self.assertRaises(TypeError, msg=attempt.__name__):
                attempt(element)   # a copy would hold the same pointer and release it a second time
        with self.assertRaises(TypeError):
            pickle.dumps(margen.Window())
        del element
        gc.collect()
        self.assertEqual(live_objects(), 1)
        del document

    def test_errors_are_exceptions_with_the_webs_names(self):
        document = margen.Window().document
        with self.assertRaises(margen.InvalidCharacterError) as caught:
            document.create_element("bad name")
        self.assertIsInstance(caught.exception, margen.DomException)
        self.assertEqual(caught.exception.name, "InvalidCharacterError")
        self.assertEqual(document.create_element("fine").tag_name, "FINE", "the failure left the document usable")
        del caught, document


class Threads(Common):
    def test_the_same_behaviour_with_and_without_a_gil(self):
        """Eight threads, one document. On a free-threaded build they truly run at once; the library's hand-over keeps the
        engine single-threaded either way."""
        free_threaded = hasattr(sys, "_is_gil_enabled") and not sys._is_gil_enabled()
        document = margen.Window().document
        element = document.create_element("div")
        tokens = element.class_list
        barrier = threading.Barrier(8)
        errors = []

        def work(index):
            try:
                barrier.wait()
                for n in range(50):
                    tokens.add(f"t{index}-{n}")
                    element.set_attribute(f"data-{index}", str(n))
            except BaseException as error:   # noqa: BLE001
                errors.append(error)

        threads = [threading.Thread(target=work, args=(index,)) for index in range(8)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        self.assertEqual(errors, [])
        self.assertEqual(tokens.length, 8 * 50, f"every add arrived (free-threaded build: {free_threaded})")
        self.assertEqual(element.get_attribute("data-3"), "49")
        del tokens, element, document

    def test_wrappers_are_released_when_the_last_reference_dies_on_another_thread(self):
        document = margen.Window().document
        holder = [document.create_element("a") for _ in range(20)]
        thread = threading.Thread(target=holder.clear)
        thread.start()
        thread.join()
        gc.collect()
        self.assertEqual(live_objects(), 1)
        del document

    def test_a_callback_that_raises_is_reported_and_does_not_unwind_into_the_engine(self):
        import io
        import contextlib

        document = margen.Window().document
        element = document.create_element("div")
        calls = []

        def bad(event):
            calls.append(1)
            raise RuntimeError("from the listener")

        element.add_event_listener("ping", margen.EventListener(bad))
        element.add_event_listener("ping", margen.EventListener(lambda event: calls.append(2)))
        captured = io.StringIO()
        with contextlib.redirect_stderr(captured):
            element.dispatch_event(margen.Event("ping"))
        self.assertEqual(calls, [1, 2], "the second listener still ran")
        self.assertIn("from the listener", captured.getvalue())
        del element, document


def _live():
    """The engine's live objects now, without running the collector first (live_objects() does)."""
    return _td.margen_testing_live_objects()


if __name__ == "__main__":
    unittest.main()
