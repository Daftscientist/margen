"""The compiled members (margen._native, bindings/python/native) do exactly what the same members do through ctypes.

`python3 test_native.py --describe` prints what every member of a page's objects gives, with and without good arguments;
the test runs that twice, with the compiled module and without, and compares. The module is optional: where it was not built
these tests are skipped.
"""

import gc
import inspect
import os
import random
import subprocess
import sys
import threading
import unittest
from pathlib import Path

from test_dom import Common, live_objects, margen
from margen import _runtime, web

PAGE = """<!doctype html><html lang=en><head><title>T</title><style>p { color: red } @media print { p { margin: 0 } }</style></head>
<body><article class="card big" id=ada data-status=off title="é &#x1F600;"><a href="/x" tabindex=3>Profile</a><!--c--></article>
<form name=f><input name=q value=one maxlength=5><select><option>a<option selected>b</select><textarea rows=4>t</textarea></form>
<table><tr><td colspan=2>1</table><svg viewBox="0 0 1 1"><a/></svg><p>text</p><unknown-thing></unknown-thing><nonsense></nonsense></body></html>"""

# Arguments to call every method with: none at all, some that fit many, some that fit none.
ARGUMENTS = [(), ("title",), ("p",), ("title", "\udc80 é"), ("bad name", "x"), (0,), (-1,), (2 ** 40,), (True,), (1.5,), (None,), (None, None),
             ("a", "b", "c"), ("a", "b", "c", "d"), (b"title",), (object,)]

# What a member that destroys the page or measures time would make different from one run to the next.
LEFT_OUT = {"time_stamp", "last_modified", "write", "writeln", "close", "normalize"}


def shown(value):
    if isinstance(value, _runtime.Handle):
        return type(value).__name__
    if isinstance(value, (list, tuple)):
        return [shown(item) for item in value]
    return repr(value)


def outcome(call):
    try:
        return shown(call())
    except Exception as error:  # noqa: BLE001 - what is raised is part of the outcome
        return f"{type(error).__name__}: {error}"


def own_members(cls):
    for base in cls.__mro__:
        if base.__module__ == web.__name__:
            for name, member in sorted(vars(base).items()):
                if not name.startswith("_") and not name.endswith("_async") and name not in LEFT_OUT:
                    yield base, name, member


def describe():
    """Reads every attribute and calls every method of one object of each class that a page gives."""
    for name, cls in sorted(vars(web).items()):
        if inspect.isclass(cls) and issubclass(cls, _runtime.Handle):
            for base, member_name, member in own_members(cls):
                if base is cls and callable(member) and not isinstance(member, (staticmethod, type)):
                    signature = str(inspect.signature(member)).replace("(self, /", "(self")   # a compiled method has no keyword `self`
                    print(name, member_name, signature, inspect.getdoc(member))
                elif base is cls and hasattr(member, "__doc__") and not callable(member):
                    print(name, member_name, member.__doc__)

    def objects():
        window = margen.Window(html=PAGE, base_url="https://example.com/", engines=[margen.Style()])
        document = window.document
        found = {}
        todo = [document, margen.Event("click"), margen.Range(document), window.get_computed_style(document.query_selector("p"))]
        while todo:
            item = todo.pop(0)
            if type(item) in found or item is None:
                continue
            found[type(item)] = item
            for _, name, member in own_members(type(item)):
                if not callable(member):
                    try:
                        value = getattr(item, name)
                    except Exception:  # noqa: BLE001 - shown below
                        continue
                    if isinstance(value, _runtime.Handle):
                        todo.append(value)
                        if hasattr(value, "item") and hasattr(value, "length"):
                            todo.extend(x for x in list(value)[:20] if isinstance(x, _runtime.Handle))
        for element in document.query_selector_all("*"):
            found.setdefault(type(element), element)
        return window, found

    window, found = objects()
    for cls, item in sorted(found.items(), key=lambda pair: pair[0].__name__):
        for _, name, member in own_members(cls):
            if not callable(member):
                print(cls.__name__, name, outcome(lambda: getattr(item, name)))
    # Each class on a page of its own, since the methods change it.
    for cls in sorted(found, key=lambda cls: cls.__name__):
        window, fresh = objects()
        item = fresh[cls]
        for _, name, member in own_members(cls):
            if callable(member):
                for arguments in ARGUMENTS:
                    print(cls.__name__, name, arguments, outcome(lambda: getattr(item, name)(*arguments)).__str__())
                print(cls.__name__, name, "keyword", outcome(lambda: getattr(item, name)(qualified_name="title", value="v")))
            else:
                for value in ("é", "", None, 3, 2 ** 33, -1, True, 2.5, b"x"):
                    print(cls.__name__, name, "=", value, outcome(lambda: setattr(item, name, value)), outcome(lambda: getattr(item, name)))
                print(cls.__name__, name, "deleted", outcome(lambda: delattr(item, name)))


class OldPython(unittest.TestCase):
    def test_python_before_3_10_goes_through_ctypes(self):
        """Even where the compiled module could be loaded: nothing tests it there."""
        program = ("import sys, types\n"
                   "sys.path[:0] = [sys.argv[1]]\n"
                   "sys.modules['margen._native'] = types.ModuleType('margen._native')\n"
                   "sys.version_info = (3, 9, 0, 'final', 0)\n"
                   "from margen import _runtime\n"
                   "print(_runtime._native)")
        environment = {name: value for name, value in os.environ.items() if name != "MARGEN_NATIVE"}
        done = subprocess.run([sys.executable, "-c", program, str(Path(margen.__file__).parent.parent)], env=environment, capture_output=True, text=True)
        self.assertEqual((done.stdout.strip(), done.returncode), ("None", 0), done.stderr)


@unittest.skipIf(_runtime._native is None, "the compiled module is not built (bindings/python/native/build.sh)")
class Compiled(Common):
    @unittest.skipUnless(web._c.find("margen_document_query_selector"), "needs the real library")
    def test_every_member_does_what_it_does_through_ctypes(self):
        def run(native):
            done = subprocess.run([sys.executable, __file__, "--describe"], env={**os.environ, "MARGEN_NATIVE": native}, capture_output=True, text=True)
            self.assertEqual(done.returncode, 0, done.stderr[-3000:])
            return done.stdout.splitlines()

        compiled, through_ctypes = run("1"), run("0")
        self.assertGreater(len(compiled), 20000)
        different = [f"compiled: {a}\nctypes:   {b}" for a, b in zip(compiled, through_ctypes) if a != b]
        self.assertEqual(different[:20], [])
        self.assertEqual(len(compiled), len(through_ctypes))

    def test_a_member_taken_off_its_class_refuses_other_objects(self):
        document = margen.Window().document
        for wrong in (document, margen.Event("x"), object(), None):
            with self.assertRaises(TypeError):
                vars(web.Element)["tag_name"].__get__(wrong)
            with self.assertRaises(TypeError):
                vars(web.Element)["get_attribute"](wrong, "id")

    def test_there_is_no_wrapper_without_an_object(self):
        """The compiled members pass the address on without looking at it."""
        for make in (object.__new__, _runtime.Handle.__new__, _runtime._native.Handle.__new__, lambda cls: cls()):
            with self.assertRaises(TypeError):
                make(web.Element)

        class Derived(web.Element):
            pass

        with self.assertRaises(TypeError):
            object.__new__(Derived)

    def test_wrappers_keep_their_identity_while_others_come_and_go(self):
        document = margen.Window().document
        before = live_objects()
        parents, order = [], random.Random(7)
        for _ in range(3000):
            parent = document.create_element("div")
            parent.append_child(document.create_element("span"))
            parents.append(parent)
        for _ in range(3):
            children = [parent.first_child for parent in parents]
            for parent, child in zip(parents, children):
                self.assertIs(parent.first_child, child)
            order.shuffle(children)
            while children:
                children.pop()
        del parent, child
        parents.clear()
        gc.collect()
        self.assertEqual(live_objects(), before)

    def test_a_dying_wrapper_is_not_handed_out_again(self):
        """A weak reference's callback runs while the wrapper dies; reading the object there gives a new wrapper."""
        import weakref

        document = margen.Window().document
        parent = document.create_element("div")
        parent.append_child(document.create_element("span"))
        seen = []
        child = parent.first_child
        reference = weakref.ref(child, lambda _: seen.append(parent.first_child))
        del child
        self.assertIsNone(reference())
        self.assertIs(seen[0], parent.first_child)
        self.assertEqual(seen[0].tag_name.lower(), "span")

    def test_threads_share_wrappers(self):
        window = margen.Window()
        document = window.document
        parent = document.create_element("div")
        parent.append_child(document.create_element("span"))
        before, failures = live_objects(), []

        def work():
            try:
                for i in range(400):
                    made = document.create_element("p")
                    made.id = f"n{i}"
                    if made.id != f"n{i}" or parent.first_child is not parent.first_child:
                        failures.append(i)
            except Exception as error:  # noqa: BLE001 - shown by the assertion
                failures.append(error)

        threads = [threading.Thread(target=work) for _ in range(6)]
        for thread in threads:
            thread.start()
        for _ in range(20):
            window.batch(lambda document: [document.create_element("i").tag_name for _ in range(50)])
        for thread in threads:
            thread.join()
        gc.collect()
        self.assertEqual(failures, [])
        self.assertEqual(live_objects(), before)


if __name__ == "__main__":
    if sys.argv[1:] == ["--describe"]:
        sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))
        describe()
    else:
        unittest.main()
