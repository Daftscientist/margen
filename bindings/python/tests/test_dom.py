"""Tests of the Python package against the C test double (bindings/testdouble), which stands in for the real library.

Run from bindings/python:  python3 -m unittest discover -s tests -v
The test double is built by the test itself (needs `cc`). Set MARGEN_TESTDOUBLE to use a test double you built yourself,
or MARGEN_LIBRARY to test against another library (test/run-engine.sh runs the conformance suite against libmargen).
"""

import ctypes
import dataclasses
import gc
import os
import subprocess
import sys
import threading
import unittest
import weakref
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "python" / "src"))


def build_testdouble() -> str:
    given = os.environ.get("MARGEN_TESTDOUBLE")
    if given:
        return given
    out = subprocess.run([str(ROOT / "testdouble" / "build.sh")], check=True, capture_output=True, text=True)
    return out.stdout.strip()


# MARGEN_LIBRARY names the library to test (the real one, libmargen, in the engine's run); without it the test double is
# built and tested.
LIBRARY = os.environ.get("MARGEN_LIBRARY") or build_testdouble()
os.environ["MARGEN_LIBRARY"] = LIBRARY

import margen  # noqa: E402  (after the library is configured)
from margen import _runtime  # noqa: E402

# The test support functions (margen/abi.h, "Test support"), which the real library and the test double both have.
_td = ctypes.CDLL(LIBRARY)
for _name in ("live_objects", "pending_releases", "live_strings", "wrong_thread_calls"):
    getattr(_td, f"margen_testing_{_name}").restype = ctypes.c_int32
_td.margen_testing_enable()


def live_objects():
    """The engine's live objects once everything unreachable is gone: what the collector finds is released by the next
    call into the library, which this makes."""
    gc.collect()
    margen.drain_release_queue()
    return _td.margen_testing_live_objects()


class Common(unittest.TestCase):
    def setUp(self):
        margen.load()
        self.assertEqual(live_objects(), 0, "objects leaked by an earlier test")

    def tearDown(self):
        # An `await` of an `_async` call can return before the thread that made the call has dropped its last reference
        # to the arguments and the result. A job queued behind it finishes only after that thread has let go.
        executor = _runtime._async_executor
        if executor:
            executor.submit(lambda: None).result()
        self.assertEqual(live_objects(), 0, "this test leaked objects")
        self.assertEqual(_td.margen_testing_live_strings(), 0, "this test leaked strings")
        self.assertEqual(_td.margen_testing_wrong_thread_calls(), 0)


class LibraryTests(unittest.TestCase):
    def test_abi_version_matches(self):
        self.assertEqual(margen.ABI_VERSION, 1)
        self.assertIs(margen.load(), margen.load())

    def test_missing_library_is_reported(self):
        saved = _runtime._library
        _runtime._library = None
        try:
            with self.assertRaises(margen.LibraryNotFoundError):
                _runtime.load("/nonexistent/libmargen.so")
        finally:
            _runtime._library = saved


class HandleTests(Common):
    def test_create_and_navigate(self):
        document = margen.Window().document
        self.assertEqual(document.node_name, "#document")
        self.assertFalse(document.has_child_nodes())
        self.assertIsNone(document.first_child)
        div = document.create_element("div")
        self.assertEqual(div.tag_name, "DIV")
        returned = document.append_child(div)
        self.assertIs(returned, div, "one object has one wrapper")
        self.assertTrue(document.has_child_nodes())
        self.assertIs(document.first_child, div)

    def test_handles_are_released_when_dropped(self):
        document = margen.Window().document
        self.assertEqual(live_objects(), 1)
        div = document.create_element("div")
        self.assertEqual(live_objects(), 2)
        del div
        self.assertEqual(live_objects(), 1, "an element nobody holds is freed")
        del document
        self.assertEqual(live_objects(), 0)

    def test_the_tree_keeps_children_alive(self):
        document = margen.Window().document
        document.append_child(document.create_element("p"))
        gc.collect()
        self.assertEqual(live_objects(), 2, "the document owns the paragraph")
        child = document.first_child
        del document
        gc.collect()
        self.assertEqual(live_objects(), 1, "the wrapper alone keeps the detached element alive")
        self.assertEqual(child.node_name, "P")

    def test_downcast(self):
        document = margen.Window().document
        document.append_child(document.create_element("span"))
        node = document.first_child   # declared as Node; the wrapper has the object's own class
        self.assertIsInstance(node, margen.Element)
        self.assertIs(margen.Element.downcast(node), node)
        self.assertIsNone(margen.Element.downcast(document), "a document is not an element")
        self.assertIs(margen.Document.downcast(document), document)
        with self.assertRaises(TypeError):
            margen.Element.downcast("span")
        self.assertEqual(live_objects(), 2)

    def test_one_object_has_one_wrapper_however_often_it_is_returned(self):
        document = margen.Window().document
        div = document.append_child(document.create_element("div"))
        for _ in range(500):   # more than the references a wrapper collects before it gives them back
            self.assertIs(document.first_child, div)
        del div
        self.assertEqual(live_objects(), 2, "the document still owns the element")
        del document
        self.assertEqual(live_objects(), 0, "every extra reference was given back")

    def test_an_element_is_a_node_and_an_event_target(self):
        document = margen.Window().document
        element = document.create_element("div")
        self.assertIsInstance(element, margen.Node)
        self.assertIsInstance(element, margen.EventTarget)
        self.assertEqual(element.node_name, "DIV")   # a Node member, through an Element
        document.append_child(element)

    def test_handles_cannot_be_made_directly(self):
        with self.assertRaises(TypeError):
            margen.Element()


class StringTests(Common):
    def test_attributes_round_trip_utf8(self):
        document = margen.Window().document
        div = document.create_element("div")
        text = "héllo 世界 \U0001F600"
        div.id = text
        self.assertEqual(div.id, text)
        div.set_attribute("data-x", "")
        self.assertEqual(div.get_attribute("data-x"), "", "empty is not null")

    def test_null_string(self):
        div = margen.Window().document.create_element("div")
        self.assertIsNone(div.get_attribute("missing"))

    def test_attribute_names_are_case_insensitive(self):
        div = margen.Window().document.create_element("div")
        div.set_attribute("Title", "t")
        self.assertEqual(div.get_attribute("TITLE"), "t")

    def test_strings_are_passed_with_their_length(self):
        document = margen.Window().document
        document.create_element("a")   # fine as a name
        # The test double checks every byte of a name. If the binding stopped at the NUL ("a") this would succeed.
        with self.assertRaises(margen.InvalidCharacterError):
            document.create_element("a\x00b")

    def test_lone_surrogate_does_not_fail(self):
        div = margen.Window().document.create_element("div")
        div.id = "a\ud800b"   # not encodable as UTF-8; passed through, the engine decides what it means
        self.assertEqual(div.id[0], "a")

    def test_sequences_of_strings(self):
        div = margen.Window().document.create_element("div")
        classes = div.class_list
        classes.add("a", "b", "a")
        self.assertEqual(classes.value, "a b")
        self.assertEqual(classes.length, 2)
        classes.add()
        self.assertEqual(div.get_attribute("class"), "a b", "the list is a live view of the attribute")


class ErrorTests(Common):
    def test_invalid_character(self):
        document = margen.Window().document
        with self.assertRaises(margen.InvalidCharacterError) as caught:
            document.create_element("not a name")
        error = caught.exception
        self.assertIsInstance(error, margen.DOMException)
        self.assertEqual(error.code, 5)
        self.assertEqual(error.name, "InvalidCharacterError")
        self.assertEqual(error.message, "The string contains invalid characters.")
        self.assertEqual(str(error), "InvalidCharacterError: The string contains invalid characters.")

    def test_hierarchy_request(self):
        document = margen.Window().document
        parent = document.create_element("div")
        child = document.create_element("div")
        parent.append_child(child)
        with self.assertRaises(margen.HierarchyRequestError):
            child.append_child(parent)

    def test_syntax_error_has_a_python_safe_name(self):
        div = margen.Window().document.create_element("div")
        with self.assertRaises(margen.DOMSyntaxError) as caught:
            div.class_list.add("")
        self.assertEqual(caught.exception.code, 12)
        self.assertEqual(caught.exception.name, "SyntaxError")

    def test_failed_call_changes_nothing(self):
        classes = margen.Window().document.create_element("div").class_list
        classes.add("ok")
        with self.assertRaises(margen.InvalidCharacterError):
            classes.add("fine", "has space")
        self.assertEqual(classes.value, "ok")

    def test_unknown_code_is_a_plain_exception(self):
        error = margen.errors.exception_for(9999, "Mystery", "unknown to these bindings")
        self.assertIs(type(error), margen.DOMException)
        self.assertEqual(error.code, 9999)

    def test_web_type_error_is_also_a_python_type_error(self):
        error = margen.errors.exception_for(200, "TypeError", "bad")
        self.assertIsInstance(error, TypeError)
        self.assertIsInstance(error, margen.DOMException)


class DictionaryAndUnionTests(Common):
    def test_event_init_dictionary(self):
        document = margen.Window().document
        plain = margen.Event("click")
        self.assertFalse(plain.bubbles, "no dictionary: the defaults")
        bubbling = margen.Event("click", bubbles=True)
        self.assertTrue(bubbling.bubbles)
        self.assertEqual(bubbling.type, "click")

    def test_union_accepts_dictionary_bool_or_none(self):
        document = margen.Window().document
        div = document.create_element("div")
        calls = []
        listener = lambda event: calls.append(event.type)
        div.add_event_listener("a", listener, margen.AddEventListenerOptions(once=True))
        div.add_event_listener("b", listener, True)
        div.add_event_listener("c", listener, None)
        div.add_event_listener("d", listener)
        for name in "aab":
            div.dispatch_event(margen.Event(name))
        self.assertEqual(calls, ["a", "b"], "'a' was once; 'b' ran once")

    def test_union_rejects_other_types(self):
        div = margen.Window().document.create_element("div")
        listener = lambda event: None
        with self.assertRaises(TypeError):
            div.add_event_listener("a", listener, "capture")

    def test_dictionaries_are_checked(self):
        make = margen.web.ADD_EVENT_LISTENER_OPTIONS.make
        self.assertTrue(make({"passive": True}).has_passive)
        self.assertFalse(make({}).has_passive, "a member without a default is absent unless given")
        self.assertFalse(make({"passive": None}).has_passive, "None leaves it out")
        self.assertGreater(make({}).struct_size, 0)
        with self.assertRaisesRegex(TypeError, "no member 'passiv'"):
            make({"passiv": True})
        with self.assertRaisesRegex(TypeError, "no member 'bubble'"):
            margen.Event("click", bubble=True)
        self.assertEqual(margen.EventInit(bubbles=True), {"bubbles": True}, "a dictionary is a plain dict")


class CallbackTests(Common):
    def test_listener_receives_the_event(self):
        document = margen.Window().document
        div = document.create_element("div")
        seen = []
        weak_div = weakref.ref(div)   # a closure holding its own target would be a cycle the engine cannot see

        def on_click(event):
            seen.append((event.type, event.current_target == weak_div(), type(event).__name__))

        listener = on_click
        div.add_event_listener("click", listener)
        self.assertTrue(div.dispatch_event(margen.Event("click")))
        self.assertEqual(seen, [("click", True, "Event")])

    def test_event_handle_may_be_kept_after_the_callback(self):
        document = margen.Window().document
        div = document.create_element("div")
        kept = []
        div.add_event_listener("x", kept.append)
        div.dispatch_event(margen.Event("x"))
        self.assertEqual(kept[0].type, "x", "the wrapper holds its own reference")

    def test_exception_in_listener_is_reported_and_dispatch_goes_on(self):
        document = margen.Window().document
        div = document.create_element("div")
        order = []

        def bad(event):
            order.append("bad")
            raise RuntimeError("boom")

        div.add_event_listener("x", bad)
        div.add_event_listener("x", lambda event: order.append("good"))
        import io
        import contextlib
        stderr = io.StringIO()
        with contextlib.redirect_stderr(stderr):
            div.dispatch_event(margen.Event("x"))
        self.assertEqual(order, ["bad", "good"])
        self.assertIn("RuntimeError: boom", stderr.getvalue())

    def test_callback_user_data_is_freed_once_with_the_listener(self):
        document = margen.Window().document
        div = document.create_element("div")
        before = len(_runtime._callbacks)
        listener = lambda event: None
        div.add_event_listener("x", listener)
        self.assertEqual(len(_runtime._callbacks), before + 1)
        del listener
        gc.collect()
        self.assertEqual(len(_runtime._callbacks), before + 1, "the target keeps the listener alive")
        del div
        gc.collect()
        self.assertEqual(len(_runtime._callbacks), before, "the engine freed the user data when the listener died")

    def test_the_same_function_is_the_same_listener(self):
        div = margen.Window().document.create_element("div")
        before = len(_runtime._callbacks)

        class Counter:
            count = 0

            def heard(self, event):
                self.count += 1

        counter = Counter()
        div.add_event_listener("x", counter.heard)
        div.add_event_listener("x", counter.heard)   # the web adds a listener once
        div.add_event_listener("y", counter.heard)
        self.assertEqual(len(_runtime._callbacks), before + 1)
        div.dispatch_event(margen.Event("x"))
        self.assertEqual(counter.count, 1)

    def test_equal_listeners_are_still_two_listeners(self):
        document = margen.Window().document
        first_div, second_div = document.create_element("div"), document.create_element("div")
        heard = []

        @dataclasses.dataclass(frozen=True)
        class Log:
            name: str

            def __call__(self, event):
                heard.append(id(self))

        first, second = Log("log"), Log("log")
        self.assertEqual(first, second)
        first_div.add_event_listener("x", first)
        first_div.add_event_listener("x", second)
        first_div.dispatch_event(margen.Event("x"))
        self.assertEqual(heard, [id(first), id(second)])
        second_div.add_event_listener("x", second)
        heard.clear()
        second_div.dispatch_event(margen.Event("x"))
        self.assertEqual(heard, [id(second)], "each element calls the listener it was given")

    def test_methods_of_equal_objects_are_different_listeners(self):
        div = margen.Window().document.create_element("div")
        first, second = [], []   # equal lists, so `first.append == second.append` depends on the version of Python
        div.add_event_listener("x", first.append)
        div.add_event_listener("x", second.append)
        div.add_event_listener("x", first.append)
        div.dispatch_event(margen.Event("x"))
        self.assertEqual((len(first), len(second)), (1, 1))

    def test_a_listener_may_change_its_hash_while_it_is_registered(self):
        document = margen.Window().document
        before = len(_runtime._callbacks)

        @dataclasses.dataclass(unsafe_hash=True)
        class Counter:
            count: int = 0

            def handle_event(self, event):
                self.count += 1

        counter = Counter()
        div = document.create_element("div")
        div.add_event_listener("x", counter)
        div.dispatch_event(margen.Event("x"))
        self.assertEqual(counter.count, 1)
        del div
        gc.collect()
        self.assertEqual(len(_runtime._callbacks), before, "the listener went with its element")
        counter.count = 0   # the hash it was first registered with: nothing of that registration may be left
        div = document.create_element("div")
        div.add_event_listener("x", counter)
        div.dispatch_event(margen.Event("x"))
        self.assertEqual(counter.count, 1)

    def test_a_listener_lives_while_it_is_registered(self):
        """The method may be a plain function that does not refer to the listener: the listener's id must not be used again."""
        div = margen.Window().document.create_element("div")
        heard = []

        class Listener:
            pass

        def register(name):
            listener = Listener()
            listener.handle_event = lambda event: heard.append(name)
            div.add_event_listener("x", listener)
            return weakref.ref(listener)

        listeners = [register(name) for name in range(20)]
        gc.collect()
        self.assertTrue(all(listener() is not None for listener in listeners))
        div.dispatch_event(margen.Event("x"))
        self.assertEqual(heard, list(range(20)))

    def test_listeners_are_callables_or_objects_with_handle_event(self):
        div = margen.Window().document.create_element("div")
        heard = []

        class Listener:
            def handle_event(self, event):
                heard.append(event.type)

        div.add_event_listener("x", Listener())
        div.dispatch_event(margen.Event("x"))
        self.assertEqual(heard, ["x"])
        with self.assertRaises(TypeError):
            div.add_event_listener("x", 5)

    def test_the_method_of_a_listener_is_looked_up_at_each_call(self):
        div = margen.Window().document.create_element("div")
        heard = []

        class Listener:
            def handle_event(self, event):
                heard.append("first")

        listener = Listener()
        div.add_event_listener("x", listener)
        div.dispatch_event(margen.Event("x"))
        listener.handle_event = lambda event: heard.append("second")
        div.dispatch_event(margen.Event("x"))
        div.remove_event_listener("x", listener)
        div.dispatch_event(margen.Event("x"))
        self.assertEqual(heard, ["first", "second"])

    def test_listener_may_mutate_the_tree(self):
        document = margen.Window().document
        div = document.create_element("div")
        # A closure that holds the document it is attached to would keep the pair alive forever (docs/BINDINGS.md,
        # section 2), so it holds the document weakly.
        weak_document = weakref.ref(document)

        def grow(event):
            event.current_target.append_child(weak_document().create_element("i"))

        div.add_event_listener("x", grow)
        div.dispatch_event(margen.Event("x"))
        self.assertTrue(div.has_child_nodes())


class ThreadTests(Common):
    def test_dropping_on_another_thread_releases_at_once(self):
        document = margen.Window().document
        div = document.create_element("div")
        self.assertEqual(live_objects(), 2)
        holder = [div]
        del div

        def drop():
            holder.clear()
            gc.collect()

        worker = threading.Thread(target=drop)
        worker.start()
        worker.join()
        self.assertEqual(_td.margen_testing_pending_releases(), 0, "nothing is queued: the release was handed over")
        self.assertEqual(live_objects(), 1, "the element is gone: only the document is left")
        self.assertEqual(margen.drain_release_queue(), 0)
        del document
        self.assertEqual(live_objects(), 0)


if __name__ == "__main__":
    unittest.main()
