"""The whole web API through Python: what only the real engine has (the test double implements a small part of the DOM).

Run against libmargen: MARGEN_LIBRARY=.../libmargen.so python3 -m unittest discover -s tests -p test_web.py
Without it the tests that need the engine are skipped. bindings/conformance/run-engine.sh runs them in CI.
"""

import ast
import builtins
import dataclasses
import datetime
import dis
import gc
import inspect
import os
import subprocess
import sys
import types
import unittest
from pathlib import Path

from test_dom import ROOT, Common, live_objects, margen
from margen import _web_abi, web
from margen.cssstyle import Style

ENGINE = web._c.find("margen_document_query_selector") is not None
PAGE = """<!doctype html>
<style>.card { width: 50%; color: red } @media (min-width: 1px) { p { color: blue } }</style>
<article class="card big" id="ada" data-status="offline"><h2>Ada</h2><a href="/users/ada">Profile</a></article>
<form><input name="q" value="one"><select><option>a<option selected>b</select></form><p>text</p>"""


# What a member of a class can be: written in Python, or compiled (margen._native).
MEMBER_TYPES = (property, staticmethod, types.FunctionType, types.GetSetDescriptorType, types.MethodDescriptorType)


class TheModule(unittest.TestCase):
    """The generated files agree with each other; no library is needed."""

    def test_the_stubs_declare_exactly_what_the_module_has(self):
        tree = ast.parse(Path(web.__file__).with_suffix(".pyi").read_text(encoding="utf-8"))
        stubs = {n.name: {m.name for m in n.body if isinstance(m, (ast.FunctionDef, ast.AsyncFunctionDef))}
                 for n in tree.body if isinstance(n, ast.ClassDef)}
        classes = {n: c for n, c in vars(web).items() if inspect.isclass(c) and c.__module__ == web.__name__ and not issubclass(c, dict)}
        self.assertGreater(len(classes), 130)
        for name, cls in classes.items():
            members = {m for m, v in vars(cls).items() if isinstance(v, MEMBER_TYPES)}
            members -= {"__new__", "__bool__"}
            declared = stubs[name] - {"__init__", "downcast"}
            if name == "DOMStringMap":
                declared -= {"__getitem__", "__setitem__", "__delitem__"}   # from the runtime's Named
            self.assertEqual(members, declared, name)

    def test_every_c_function_has_a_member_that_calls_it(self):
        source = Path(web.__file__).read_text(encoding="utf-8")
        for function in _web_abi.SIGNATURES:
            if function.endswith("_result_clear"):
                self.assertIn(f'ResultDictionary(_c, "{function}"', source)  # called by the dictionary it belongs to
            elif not function.endswith(("_retain", "_release", "_downcast", "_default", "_new")):
                self.assertIn(f"_c.{function}", source)

    def test_every_name_the_module_uses_exists(self):
        """A name that is wrong in the generated code fails only when that member is called."""
        def missing(code):
            for instruction in dis.get_instructions(code):
                name = instruction.argval
                if instruction.opname == "LOAD_GLOBAL" and not hasattr(web, name) and not hasattr(builtins, name):
                    yield name
            for constant in code.co_consts:
                if isinstance(constant, types.CodeType):
                    yield from missing(constant)

        code = compile(Path(web.__file__).read_text(encoding="utf-8"), web.__file__, "exec")
        self.assertEqual(sorted(set(missing(code))), [])


@unittest.skipUnless(ENGINE, "needs the real library: set MARGEN_LIBRARY to libmargen")
class Engine(Common):
    def setUp(self):
        super().setUp()
        self.window = margen.Window(html=PAGE, base_url="https://example.com/", width=800, height=600, engines=[Style()])
        self.document = self.window.document
        self.card = self.document.query_selector(".card")

    def tearDown(self):
        del self.window, self.document, self.card
        super().tearDown()

    def test_the_example_of_the_documentation(self):
        card, window = self.card, self.window
        self.assertEqual(card.query_selector("a").href, "https://example.com/users/ada")
        card.class_list.add("active")
        self.assertIn("active", card.class_list)
        card.dataset["status"] = "online"
        self.assertEqual(card.get_attribute("data-status"), "online")
        del card.dataset["status"]
        self.assertFalse(card.has_attribute("data-status"))
        self.assertEqual(window.get_computed_style(card).color, "rgb(255, 0, 0)")
        self.assertEqual(window.get_computed_style(card, "::before").content, "none")
        self.assertTrue(window.has_engine(margen.Style))
        self.assertFalse(window.has_engine(margen.Layout))

    def test_an_assignment_to_a_forwarding_attribute(self):
        """`element.style = text` sets `element.style.css_text`, as on the web."""
        card = self.card
        card.style = "color: red"
        self.assertEqual((card.style.css_text, card.get_attribute("style")), ("color: red;", "color: red;"))
        card.class_list = "a b"
        self.assertEqual((card.class_name, list(card.class_list)), ("a b", ["a", "b"]))
        media = self.document.style_sheets[0].css_rules[1]
        media.media = "print"
        self.assertEqual(media.media.media_text, "print")
        with self.assertRaises(TypeError):
            card.style = 5

    def test_objects_are_of_their_most_specific_class(self):
        kinds = {
            "a": margen.HTMLAnchorElement, "input": margen.HTMLInputElement, "article": margen.HTMLElement,
            "form": margen.HTMLFormElement, "h2": margen.HTMLHeadingElement,
        }
        for selector, cls in kinds.items():
            self.assertIs(type(self.document.query_selector(selector)), cls)
            self.assertIs(type(self.document.query_selector(selector)), cls, "again, from what was learned")
        svg = self.document.create_element_ns("http://www.w3.org/2000/svg", "a")
        self.assertIs(type(svg), margen.Element, "an SVG a is no HTMLAnchorElement")
        self.assertIsInstance(self.document, margen.HTMLDocument)
        self.assertIs(type(self.card.first_child.first_child), margen.Text)
        self.assertIs(type(self.document.create_comment("x")), margen.Comment)
        self.assertIs(type(self.document.create_document_fragment()), margen.DocumentFragment)
        self.assertIs(type(self.card.get_attribute_node("id")), margen.Attr)
        self.assertIsInstance(self.card.style, margen.CSSStyleProperties)

    def test_one_node_is_one_object(self):
        self.assertIs(self.document.query_selector("#ada"), self.card)
        self.assertIs(self.card.owner_document, self.document)
        self.assertIs(self.card.query_selector("h2").parent_node, self.card)

    def test_lists(self):
        children = self.card.children
        self.assertEqual([c.tag_name for c in children], ["H2", "A"])
        self.assertEqual(len(children), 2)
        self.assertIs(children[-1], children[1])
        self.assertEqual([c.tag_name for c in children[:1]], ["H2"])
        with self.assertRaises(IndexError):
            children[2]
        with self.assertRaises(TypeError):
            children["a"]
        self.assertEqual([a.name for a in self.card.attributes], ["class", "id", "data-status"])
        self.assertTrue(self.document.create_element("form"), "an empty form is not false")

    def test_the_css_object_model(self):
        sheet = self.document.style_sheets[0]
        rule, media = sheet.css_rules
        self.assertIsInstance(rule, margen.CSSStyleRule)
        self.assertIsInstance(media, margen.CSSMediaRule)
        self.assertEqual(rule.selector_text, ".card")
        rule.style.color = "green"
        rule.style.background_color = "white"
        self.assertEqual(self.window.get_computed_style(self.card).color, "rgb(0, 128, 0)")
        self.assertEqual(sheet.insert_rule("i { top: 0 }"), 0)
        self.assertEqual(len(sheet.css_rules), 3)
        with self.assertRaises(margen.DOMSyntaxError):
            sheet.insert_rule("{")
        self.assertTrue(margen.CSS.supports(self.document, "color", "red"))
        self.assertTrue(margen.CSS.supports(self.document, "(color: red)"))
        self.assertEqual(margen.CSS.escape("a b"), "a\\ b")

    def test_overloads_and_optional_arguments(self):
        field = self.document.query_selector("input")
        field.value = "one"   # set, not only written in the page: see docs/STUBS.md, "setRangeText"
        field.set_selection_range(0, 0)
        field.set_range_text("two")
        self.assertEqual(field.value, "twoone")
        field.set_range_text("X", 0, 3)
        self.assertEqual(field.value, "Xone")
        select = self.document.query_selector("select")
        select.remove(0)
        self.assertEqual(select.length, 1)
        select.remove()
        self.assertIsNone(self.document.query_selector("select"))
        with self.assertRaises(TypeError):
            field.set_range_text()

    def test_scrolling_takes_options_or_two_numbers(self):
        """A window does not scroll yet, so a call that is right ends in NotSupportedError, and one that is not in TypeError."""
        for method in (self.card.scroll, self.card.scroll_to, self.card.scroll_by):
            for call in (method, lambda: method(top=5), lambda: method(behavior="smooth", left=1), lambda: method(0, 5), lambda: method(y=5, x=0)):
                with self.assertRaises(margen.NotSupportedError):
                    call()
            for call in (lambda: method(5), lambda: method(y=5), lambda: method(0, 5, behavior="smooth"), lambda: method("a", 5), lambda: method(up=1)):
                with self.assertRaises(TypeError):
                    call()

    def test_geometry_needs_the_layout_engine(self):
        with self.assertRaisesRegex(margen.NotSupportedError, "MARGEN_ENGINE_LAYOUT"):
            self.card.get_bounding_client_rect()
        with self.assertRaisesRegex(margen.NotSupportedError, "MARGEN_ENGINE_LAYOUT"):
            self.card.offset_top

    def test_matrices(self):
        """Numbers that may be left out: `scale(2)` is not `scale(2, 0)`."""
        matrix = margen.DOMMatrix(self.document, [1, 0, 0, 1, 10, 20])
        self.assertEqual((matrix.e, matrix.f, matrix.is_2d), (10, 20, True))
        parts = lambda m: (m.a, m.b, m.c, m.d, m.e, m.f)   # noqa: E731
        self.assertEqual(parts(matrix.scale(2)), (2, 0, 0, 2, 10, 20))
        self.assertEqual(parts(matrix.scale(2, 3)), (2, 0, 0, 3, 10, 20))
        self.assertEqual(parts(matrix.scale(2, 3, 1, 1, 1)), (2, 0, 0, 3, 9, 18))
        self.assertEqual([round(x, 9) for x in parts(matrix.rotate(90))], [0, 1, -1, 0, 10, 20])
        self.assertEqual([round(x, 9) for x in parts(matrix.rotate(0, 0, 90))], [0, 1, -1, 0, 10, 20])
        self.assertEqual(margen.DOMMatrix(self.document, "translate(5px, 6px)").e, 5)

    def test_unions_and_enumerations(self):
        card = self.card
        self.assertIs(card.hidden, False)
        card.hidden = "until-found"
        self.assertEqual(card.hidden, "until-found")
        card.append("text", self.document.create_element("b"))
        self.assertEqual(card.last_child.node_name, "B")
        with self.assertRaises(TypeError):
            card.append(5)
        root = self.document.create_element("div").attach_shadow({"mode": "open"})
        self.assertEqual(root.mode, "open")
        with self.assertRaisesRegex(TypeError, "use one of"):
            card.attach_shadow({"mode": "ajar"})
        with self.assertRaisesRegex(TypeError, "needs 'mode'"):
            card.attach_shadow({})
        self.assertEqual(self.document.ready_state, "complete")

    def test_a_union_as_a_result(self):
        form = self.document.create_element("form")
        form.inner_html = "<input name=q><input type=radio name=r value=1><input type=radio name=r value=2 checked>"
        self.assertIs(form.elements.named_item("q"), form.first_child)
        choices = form.elements.named_item("r")
        self.assertIsInstance(choices, margen.RadioNodeList)
        self.assertEqual((len(choices), choices.value), (2, "2"))
        self.assertIsNone(form.elements.named_item("nothing"))

    def test_a_filter_answers_and_its_error_reaches_the_caller(self):
        walker = self.document.create_tree_walker(
            self.card, margen.NodeFilter.SHOW_ELEMENT,
            lambda node: margen.NodeFilter.FILTER_SKIP if node.node_name == "H2" else margen.NodeFilter.FILTER_ACCEPT)
        self.assertEqual(walker.next_node().node_name, "A")

        def broken(node):
            raise ZeroDivisionError("in the filter")

        walker = self.document.create_tree_walker(self.card, margen.NodeFilter.SHOW_ELEMENT, broken)
        with self.assertRaisesRegex(ZeroDivisionError, "in the filter"):
            walker.next_node()
        self.assertIs(walker.current_node, self.card, "the walker did not move")
        self.assertEqual(self.card.node_name, "ARTICLE", "the error is raised once")

    def test_a_date_is_a_datetime(self):
        field = self.document.create_element("input")
        field.type = "date"
        field.value = "2026-12-29"
        utc = datetime.timezone.utc
        self.assertEqual(field.value_as_date, datetime.datetime(2026, 12, 29, tzinfo=utc))
        field.value_as_date = datetime.datetime(2027, 1, 2, 23, tzinfo=datetime.timezone(datetime.timedelta(hours=-5)))
        self.assertEqual(field.value, "2027-01-03", "the day in UTC")
        field.value_as_date = datetime.datetime(2027, 1, 2)
        self.assertEqual(field.value, "2027-01-02", "without a time zone it is UTC")
        field.value_as_date = None
        self.assertEqual((field.value, field.value_as_date), ("", None))
        with self.assertRaises(TypeError):
            field.value_as_date = "2027-01-02"

    def test_the_entries_of_a_form(self):
        data = margen.FormData(self.document, self.document.query_selector("form"))
        data.append("tag", "a")
        data.append("tag", "b")
        self.assertEqual(list(data), [("q", "one"), ("tag", "a"), ("tag", "b")])
        self.assertEqual(data.entries(), list(data))
        self.assertEqual((data.get_all("tag"), data.get("nothing")), (["a", "b"], None))

    def test_the_window_keeps_a_media_query_that_someone_listens_to(self):
        """The program lets go of the list and of the function; both live until the window closes."""
        heard = []
        wide = self.window.match_media("(min-width: 700px)")
        wide.add_event_listener("change", lambda event: heard.append((type(event), event.matches, event.media)))
        self.assertTrue(wide.matches)
        del wide
        gc.collect()
        margen.drain_release_queue()
        self.window.resize_to(500, 600)
        self.window.resize_to(400, 600)
        self.assertEqual(heard, [(margen.MediaQueryListEvent, False, "(min-width: 700px)")])
        self.assertEqual((self.window.inner_width, self.window.inner_height), (400, 600))

    def test_the_callback_of_an_observer_gets_the_records_and_the_observer(self):
        calls = []
        observer = margen.MutationObserver(self.document, lambda records, observer: calls.append(([r.type for r in records], observer)))
        observer.observe(self.card, child_list=True, attributes=True)
        self.card.append_child(self.document.create_element("i"))
        self.card.id = "bea"
        self.assertEqual(calls, [], "nothing runs by itself")
        self.assertTrue(self.window.run_tasks())
        self.assertEqual(calls, [(["childList", "attributes"], observer)])
        self.assertFalse(self.window.run_tasks())
        observer.disconnect()

    def test_objects_alive_when_the_program_ends_say_nothing(self):
        """What a program still holds in its modules dies while Python takes itself apart, and prints nothing then."""
        page = """
import margen
window = margen.Window(html="<title>T</title><p>text")
document = window.document
observer = margen.MutationObserver(document, lambda records, observer: None)
observer.observe(document, child_list=True, subtree=True)
"""
        loop = """
class Holder: pass
holder = Holder()
holder.itself, holder.document = holder, document
"""
        programs = {
            "an observer": page,
            "a change it recorded": page + "document.body.append_child(document.create_element('i'))",
            "a loop that only the collector finds": page + loop,
            "an observer in a loop": page + loop + "holder.observer = margen.MutationObserver(document, lambda records, observer: holder)",
            "a listener": page + "document.body.add_event_listener('click', lambda event: None)",
        }
        for name, program in programs.items():
            with self.subTest(name):
                done = subprocess.run([sys.executable, "-c", program], capture_output=True, text=True,
                                      env={**os.environ, "PYTHONPATH": str(ROOT / "python" / "src")})
                self.assertEqual((done.returncode, done.stdout, done.stderr), (0, "", ""))

    def test_mutation_records(self):
        observer = margen.MutationObserver(self.document, lambda records, observer: None)
        observer.observe(self.card, child_list=True, attributes=True, attribute_old_value=True)
        self.card.id = "new"
        self.card.append("tail")
        attribute, children = observer.take_records()
        self.assertEqual((attribute.type, attribute.attribute_name, attribute.old_value), ("attributes", "id", "ada"))
        self.assertEqual(children.added_nodes[0].data, "tail")
        self.assertIs(children.target, self.card)
        observer.disconnect()

    def test_events(self):
        order = []
        listener = lambda event: order.append((event.type, event.target.node_name, event.event_phase))   # noqa: E731
        body = self.document.body
        body.add_event_listener("ping", listener)
        link = self.document.query_selector("a")
        link.dispatch_event(margen.Event("ping", bubbles=True))
        body.remove_event_listener("ping", listener)
        link.dispatch_event(margen.Event("ping", bubbles=True))
        self.assertEqual(order, [("ping", "A", margen.Event.BUBBLING_PHASE)])
        self.assertIsInstance(margen.Event("x").time_stamp, float)

    def test_the_method_of_a_listener_is_looked_up_at_each_call(self):
        heard = []

        class Listener:
            def handle_event(self, event):
                heard.append("first")

        listener = Listener()
        ping = lambda: self.card.dispatch_event(margen.Event("ping"))   # noqa: E731
        self.card.add_event_listener("ping", listener)
        ping()
        listener.handle_event = lambda event: heard.append("second")
        ping()
        self.card.remove_event_listener("ping", listener)
        ping()
        self.assertEqual(heard, ["first", "second"])

    def test_removing_a_listener_finds_it_by_identity(self):
        @dataclasses.dataclass(unsafe_hash=True)
        class Counter:
            count: int = 0

            def handle_event(self, event):
                self.count += 1

            def heard(self, event):
                self.count += 1

        first, second = Counter(), Counter()
        ping = lambda: self.card.dispatch_event(margen.Event("ping"))   # noqa: E731
        # Twice: the second registration must not find anything of the first.
        for _ in range(2):
            first.count = second.count = 0   # equal, with one hash, when they are added
            self.card.add_event_listener("ping", first)
            self.card.add_event_listener("ping", second)
            ping()
            self.assertEqual((first.count, second.count), (1, 1))
            self.card.remove_event_listener("ping", first)   # its hash is no longer the one it was added with
            ping()
            self.assertEqual((first.count, second.count), (1, 2))
            self.card.remove_event_listener("ping", second)
        # `first.heard` and `seen.append` are new objects each time they are read, and still the same listener.
        seen, other = [], []
        self.card.add_event_listener("ping", first.heard)
        self.card.add_event_listener("ping", seen.append)
        self.card.add_event_listener("ping", other.append)
        self.card.remove_event_listener("ping", first.heard)
        self.card.remove_event_listener("ping", seen.append)
        ping()
        self.assertEqual((first.count, len(seen), len(other)), (1, 0, 1))
        self.card.remove_event_listener("ping", other.append)   # `other` holds an event, and the event holds the card

    def test_constructors_take_the_document_the_web_gets_from_the_page(self):
        text = margen.Text(self.document, "hello")
        self.assertEqual(text.data, "hello")
        self.assertIs(text.owner_document, self.document)
        with self.assertRaises(TypeError):
            margen.Text("hello")
        self.assertIs(margen.Range(self.document).start_container, self.document)
        with self.assertRaises(TypeError):
            margen.HTMLElement()

    def test_null_and_left_out_strings(self):
        self.card.text_content = None
        self.assertEqual(self.card.text_content, "")
        self.card.inner_html = None
        self.assertEqual(self.card.inner_html, "")
        with self.assertRaises(TypeError):
            self.card.id = None

    def test_nothing_is_left_after_much_use(self):
        def visit(element):
            element.parent_node, element.attributes, element.class_list
            for child in element.children:
                visit(child)

        for _ in range(200):
            visit(self.document.document_element)
        gc.collect()
        self.assertLess(live_objects(), 20)

    def test_a_quad_takes_four_corners(self):
        """The last one is a corner like the others, not the call's options."""
        corners = [{"x": 1, "y": 2}, {"x": 11, "y": 3}, {"x": 12, "y": 23}, {"x": 4, "y": 25}]
        for quad in (web.DOMQuad(*corners), web.DOMQuad(p4=corners[3], p1=corners[0], p2=corners[1], p3=corners[2])):
            self.assertEqual([{"x": p.x, "y": p.y} for p in (quad.p1, quad.p2, quad.p3, quad.p4)], corners)
        self.assertEqual(web.DOMQuad().p4.x, 0)
        with self.assertRaises(TypeError):
            web.DOMQuad(corners[0], x=1)

    # What the engine frees when a page goes. Each runs in a process of its own, because what a page leaves behind would fail
    # the tests after it. An expected failure is something the engine does not free yet, in any language. When the engine is
    # fixed the test succeeds unexpectedly: then remove its mark.

    def left_behind(self, html, statement):
        program = (f"import sys; sys.path[:0] = [{str(Path(__file__).parent)!r}]\n"
                   "from test_dom import live_objects, margen\n"
                   f"document = margen.Window(html={html!r}).document\n"
                   f"{statement}\ndel document\nprint(live_objects())")
        result = subprocess.run([sys.executable, "-c", program], capture_output=True, text=True, check=True)
        return int(result.stdout)

    def test_a_page_is_freed(self):
        self.assertEqual(self.left_behind("<p class=a>", "document.query_selector_all('p.a')[0]"), 0)

    def test_a_page_with_a_title_is_freed(self):
        self.assertEqual(self.left_behind("<title>Users</title><p>", "document.body"), 0)

    @unittest.expectedFailure
    def test_a_page_is_freed_after_query_selector_all(self):
        """docs/STUBS.md, "querySelectorAll keeps the page alive"."""
        self.assertEqual(self.left_behind("<p class=a>", "document.query_selector_all('p')[0]"), 0)


if __name__ == "__main__":
    unittest.main()
