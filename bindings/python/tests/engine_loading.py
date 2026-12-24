"""The Load engine through the Python package, against the engine: the shared page of bindings/conformance/loading, whose
parts a hook reads from that directory, and what a hook may do: be a coroutine, use the window, fail, never answer.

The test double loads nothing, so this file is not one of the `test_*.py` that run against it. bindings/conformance/run-engine.sh
runs it, with MARGEN_LIBRARY naming libmargen.
"""

import asyncio
import gc
import json
import sys
import threading
import time
import unittest
import weakref
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "src"))

import margen  # noqa: E402
from margen import loader  # noqa: E402
from margen.loader import Cache, Controls, Limits, Load, LoadError, Recording, Request, Response, Rule  # noqa: E402

SITE = HERE.parents[1] / "conformance" / "loading"
EXPECTED = json.loads((SITE / "expected.json").read_text(encoding="utf-8"))
URL = EXPECTED["base_url"]
SHEET = "<!doctype html><link rel=stylesheet href=a.css><p>x</p>"


def css(text):
    return Response(200, {"Content-Type": "text/css"}, text)


def make_window(html, load):
    if not isinstance(load, Load):
        load = Load(load)
    return margen.Window(html=html, base_url=URL, width=EXPECTED["width"], engines=[margen.Style(), margen.Layout(), load])


def width(window, selector="p"):
    return window.document.query_selector(selector).get_bounding_client_rect().width


class Errors:
    """What a hook raised, as `sys.unraisablehook` gets it."""

    def __enter__(self):
        self.outer, sys.unraisablehook = sys.unraisablehook, lambda error: self.seen.append(error.exc_value)
        self.seen = []
        return self.seen

    def __exit__(self, *_):
        sys.unraisablehook = self.outer


class Site:
    """The files of the shared page as a hook, with what was asked for and on which thread."""

    def __init__(self):
        self.asked = []
        self.threads = set()

    def __call__(self, request):
        name = request.url[len(URL):]
        self.asked.append(name)
        self.threads.add(threading.get_ident())
        file = SITE / name
        if not file.exists():
            return Response(404)
        return Response(200, {"Content-Type": EXPECTED["types"][file.suffix[1:]]}, file.read_bytes())


class Loading(unittest.TestCase):
    maxDiff = None

    def check_page(self, window):
        document = window.document
        rects = {}
        for selector in EXPECTED["boundingClientRect"]:
            r = document.query_selector(selector).get_bounding_client_rect()
            rects[selector] = [r.x, r.y, r.width, r.height]
        self.assertEqual(rects, EXPECTED["boundingClientRect"])
        images = {selector: document.query_selector(selector) for selector in EXPECTED["natural"]}
        self.assertEqual({s: [i.natural_width, i.natural_height] for s, i in images.items()}, EXPECTED["natural"])

    def test_the_shared_page_and_its_replay(self):
        html = (SITE / "index.html").read_text(encoding="utf-8")
        site = Site()
        recording = Recording()
        controls = Controls(site, record=recording)
        window = make_window(html, controls)
        self.assertEqual(window.document.ready_state, "interactive")
        self.assertEqual(site.asked, [])
        events = []
        window.add_event_listener("load", lambda event: events.append(event.type))
        for type_ in ("load", "error"):
            window.document.add_event_listener(type_, lambda event: events.append((event.type, event.target.tag_name)), True)
        window.loaded()
        self.assertEqual(window.document.ready_state, "complete")
        self.assertEqual(sorted(site.asked), EXPECTED["requests"])
        self.assertEqual(site.threads, {threading.get_ident()})
        for type_, tags in EXPECTED["events"].items():
            self.assertEqual(sorted(e[1] for e in events if e[0] == type_ and e[1] in ("LINK", "IMG")), sorted(tags))
        self.assertEqual(events[-1], "load")
        self.check_page(window)
        self.assertEqual({entry.status for entry in controls.log}, {200, 404})

        again = make_window(html, Recording.load(recording.save()).replay())
        again.loaded()
        self.check_page(again)
        self.assertEqual(len(site.asked), len(EXPECTED["requests"]))

    def test_a_coroutine_hook_runs_its_loads_together(self):
        waiting = 0
        most = 0

        async def hook(request):
            nonlocal waiting, most
            waiting += 1
            most = max(most, waiting)
            await asyncio.sleep(0.02)
            waiting -= 1
            return css("p { width: 90px }" if request.url.endswith("b.css") else "")

        html = "<!doctype html><link rel=stylesheet href=a.css><link rel=stylesheet href=b.css><p>x</p>"
        window = make_window(html, hook)
        window.loaded()   # no event loop: one is made for the call
        self.assertEqual(width(window), 90)
        self.assertEqual(most, 2)

        async def main():
            ticks = 0

            async def tick():
                nonlocal ticks
                while True:
                    await asyncio.sleep(0.001)
                    ticks += 1

            ticking = asyncio.create_task(tick())
            window = make_window(html, hook)
            with Errors() as seen:
                await window.loaded_async()
            self.assertEqual(seen, [])
            ticking.cancel()
            self.assertEqual(width(window), 90)
            self.assertGreater(ticks, 2)

        asyncio.run(main())

    def test_a_coroutine_hook_needs_loaded_async_inside_a_loop(self):
        async def hook(request):
            return css("p { width: 90px }")

        async def main():
            window = make_window(SHEET, hook)
            with Errors() as seen:
                window.loaded()
            self.assertIn("loaded_async", str(seen[0]))

        asyncio.run(main())

    def test_a_hook_may_use_the_window(self):
        def hook(request):
            window.document.query_selector("p").class_name = "asked"
            return css(".asked { width: 70px }")

        window = make_window(SHEET, hook)
        window.loaded()
        self.assertEqual(width(window), 70)

    def test_a_hook_that_fails_ends_that_load(self):
        for hook, reported in (
            (lambda request: 1 / 0, ZeroDivisionError),
            (lambda request: "p {}", TypeError),
            (lambda request: (_ for _ in ()).throw(LoadError("not today", "refused")), None),
        ):
            window = make_window(SHEET, hook)
            errors = []
            window.document.query_selector("link").add_event_listener("error", errors.append)
            with Errors() as seen:
                window.loaded()
            self.assertEqual(len(errors), 1)
            self.assertEqual([type(error) for error in seen], [reported] if reported else [])
            self.assertEqual(window.document.ready_state, "complete")

    def test_a_coroutine_that_never_answers_is_timed_out_and_cancelled(self):
        ended = []

        async def hook(request):
            try:
                await asyncio.sleep(60)
            except asyncio.CancelledError:
                ended.append("cancelled")
                raise

        started = time.monotonic()
        window = make_window(SHEET, Load(hook, limits=Limits(request_timeout=0.05)))
        window.loaded()
        self.assertLess(time.monotonic() - started, 10)
        self.assertEqual(window.document.ready_state, "complete")
        self.assertEqual(ended, ["cancelled"])

    def test_a_window_that_goes_while_its_page_loads(self):
        async def hook(request):
            await asyncio.sleep(0.01)
            return css("p {}")

        async def main():
            window = make_window(SHEET, hook)
            loading = asyncio.create_task(window.loaded_async())
            await asyncio.sleep(0)
            loading.cancel()
            with self.assertRaises(asyncio.CancelledError):
                await loading
            window.close()
            await asyncio.sleep(0.03)

        asyncio.run(main())
        gc.collect()

    def test_the_hook_is_let_go_with_its_windows(self):
        class Hook:
            def __call__(self, request):
                return css("")

        hook = Hook()
        seen = weakref.ref(hook)
        window = make_window(SHEET, hook)
        window.loaded()
        del hook, window
        gc.collect()
        margen.drain_release_queue()
        self.assertIsNone(seen())

    def test_controls_and_fetch(self):
        asked = []

        def hook(request):
            asked.append(request)
            return Response(200, {"X-Name": "a"}, request.url)

        cache = Cache()
        controls = Controls(hook, deny=[Rule(host="*.ads.example")], limits=Limits(requests=3), cache=cache, headers={"X-Added": "yes"})
        answer = loader.fetch(controls, Request("https://example.com/a.png", "image", headers={"Accept": "image/*"}))
        self.assertEqual((answer.status, answer.headers["x-name"], answer.text), (200, "a", "https://example.com/a.png"))
        self.assertEqual((asked[0].kind, asked[0].headers["accept"], asked[0].headers["x-added"]), ("image", "image/*", "yes"))
        for url, kind in (("https://x.ads.example/b.png", "refused"), ("http://127.0.0.1/", "refused"), ("https://example.com/c", "limit-exceeded")):
            with self.assertRaises(LoadError) as raised:
                loader.fetch(controls, Request(url))
            self.assertEqual(raised.exception.kind, kind, url)
        self.assertEqual([entry.loaded for entry in controls.log], [True, False, False, False])
        self.assertEqual(len(asked), 1)
        with self.assertRaises(margen.DOMException):
            Recording.load(b"not a recording")

    def test_load_checks_what_it_is_given(self):
        with self.assertRaises(TypeError):
            Load("https://example.com/")
        with self.assertRaises(ValueError):
            Limits(requests=-1)
        with self.assertRaises(ValueError):
            Rule(kind="script")
        self.assertTrue(make_window("", lambda request: Response()).has_engine(Load))
        margen.Window(html=SHEET).loaded()   # without the engine there is nothing to load


if __name__ == "__main__":
    unittest.main()
