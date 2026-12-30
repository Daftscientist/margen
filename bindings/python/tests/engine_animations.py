"""Runs the shared animation cases (bindings/conformance/animations.json) through the Python package, against the engine, and
tests what is Python's own: the shapes of keyframes, `ready` and `finished`.

The test double has no animations, so this file is not one of the `test_*.py` that run against it.
bindings/conformance/run-engine.sh runs it, with MARGEN_LIBRARY naming libmargen.
"""

import asyncio
import json
import os
import re
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "src"))

import margen  # noqa: E402

CASES = json.loads((HERE.parents[1] / "conformance" / "animations.json").read_text(encoding="utf-8"))["cases"]
ENGINES = {"Style": margen.Style, "Layout": margen.Layout, "Animations": margen.Animations}
EVENTS = ["animationstart", "animationiteration", "animationend", "animationcancel", "transitionrun", "transitionstart", "transitionend", "transitioncancel"]


def snake(name):
    return re.sub(r"[A-Z]", lambda c: "_" + c.group().lower(), name)


def keyframe(given):
    """A keyframe of the shared cases, whose properties have the web's names (`marginLeft`), as Python writes it."""
    properties = {name if name.startswith("--") else snake(name): value for name, value in given["properties"].items()}
    return {**{name: value for name, value in given.items() if name != "properties"}, **properties}


def animate(element, step):
    keyframes = [keyframe(given) for given in step.get("keyframes", [])]
    if "duration" in step:
        return element.animate(keyframes, step["duration"])
    return element.animate(keyframes, **step.get("options", {}))


class Case:
    """One case: its window, and the animation of its last "animate" or "animationOf" step."""

    def __init__(self, test, case):
        self.test = test
        engines = [ENGINES[name]() for name in case.get("engines", ["Style", "Animations"])]
        self.window = margen.Window(html=case["html"], engines=engines)
        self.document = self.window.document
        self.animation = None
        self.heard = []
        for name in EVENTS:
            self.document.add_event_listener(name, lambda event: self.heard.append(f"{event.type} {event.target.id}"))
        for step in case["steps"]:
            for name, value in step.items():
                getattr(self, f"step_{name}")(value)

    def find(self, selector):
        element = self.document.query_selector(selector)
        self.test.assertIsNotNone(element, f"no element matches {selector}")
        return element

    def near(self, got, want, what):
        if isinstance(want, float):
            self.test.assertAlmostEqual(got, want, msg=what)
        else:
            self.test.assertEqual(got, want, what)

    def step_advance(self, milliseconds):
        self.window.advance(milliseconds)

    def step_attribute(self, step):
        self.find(step["selector"]).set_attribute(step["name"], step["value"])

    def step_scroll(self, step):
        self.find(step["selector"]).scroll_top = step["top"]

    def step_style(self, step):
        style = self.window.get_computed_style(self.find(step["selector"]), step.get("pseudo"))
        self.test.assertEqual(style.get_property_value(step["property"]), step["is"], step["property"])

    def step_width(self, step):
        self.test.assertEqual(self.find(step["selector"]).get_bounding_client_rect().width, step["is"])

    def step_animate(self, step):
        self.animation = animate(self.find(step["selector"]), step)

    def step_animationOf(self, selector):
        self.animation = self.find(selector).get_animations()[0]

    def step_animation(self, want):
        for name, value in want.items():
            self.near(getattr(self.animation, snake(name)), value, name)

    def step_timing(self, want):
        timing = self.animation.effect.get_computed_timing()
        for name, value in want.items():
            self.near(timing[snake(name)], value, name)

    def step_keyframes(self, want):
        own = {"offset", "computed_offset", "easing", "composite"}
        got = [[k["offset"], k["computed_offset"], k["easing"], len(k.keys() - own)] for k in self.animation.effect.get_keyframes()]
        self.test.assertEqual(got, want)

    def step_events(self, want):
        self.test.assertEqual(self.heard, want)
        self.heard.clear()

    def step_count(self, want):
        self.test.assertEqual(len(self.document.get_animations()), want)

    def step_currentTime(self, value):
        self.animation.current_time = value

    def step_updateTiming(self, timing):
        self.animation.effect.update_timing(**timing)

    def step_call(self, name):
        getattr(self.animation, name)()

    def step_fails(self, want):
        with self.test.assertRaises(Exception) as raised:
            if want["what"] == "advance":
                self.window.advance(0)
            elif want["what"] == "getAnimations":
                self.find(want["selector"]).get_animations()
            else:
                animate(self.find(want["selector"]), want)
        error = raised.exception
        self.test.assertEqual(getattr(error, "name", type(error).__name__), want["name"], error)
        for part in want["says"]:
            self.test.assertIn(part, str(error))


class SharedCases(unittest.TestCase):
    maxDiff = None

    def test_the_shared_cases(self):
        self.assertTrue(CASES)
        for case in CASES:
            with self.subTest(case["id"]):
                Case(self, case)


class Own(unittest.TestCase):
    """What the C API has no form for."""

    def setUp(self):
        self.window = margen.Window(html="<p id=p>text</p>", engines=[margen.Style(), margen.Animations()])
        self.document = self.window.document
        self.p = self.document.query_selector("#p")

    def style(self, name):
        return self.window.get_computed_style(self.p).get_property_value(name)

    def test_keyframes_are_lists_of_dicts_or_a_dict_of_lists(self):
        by_property = self.p.animate({"margin_left": ["0px", "10px", "40px"], "opacity": 0, "easing": "linear", "offset": [0, 0.5]}, 100)
        got = [(k["offset"], k["margin_left"], k.get("opacity")) for k in by_property.effect.get_keyframes()]
        self.assertEqual(got, [(0, "0px", None), (0.5, "10px", None), (None, "40px", "0")])
        self.window.advance(75)
        self.assertEqual(self.style("margin-left"), "25px")
        by_property.cancel()
        self.p.animate([{"margin-left": "7px"}, {"margin_left": "9px"}], duration=100, fill="forwards")
        self.window.advance(100)
        self.assertEqual(self.style("margin-left"), "9px")
        self.assertEqual(self.p.animate(None, 5).effect.get_keyframes(), [])
        with self.assertRaises(TypeError):
            self.p.animate(5)

    def test_ready_and_finished_settle_when_advance_says_so(self):
        animation = self.p.animate({"opacity": [0, 1]}, 100)
        ready, finished = animation.ready, animation.finished
        self.assertIs(animation.ready, ready)
        self.assertEqual((ready.done(), finished.done()), (False, False))
        self.window.advance(10)
        self.assertEqual((ready.done(), finished.done()), (True, False))
        self.window.advance(90)
        self.assertIs(finished.result(0), animation)

    def test_finish_and_a_change_of_the_timing_settle_finished_at_once(self):
        first = self.p.animate({"opacity": [0, 1]}, 100)
        finished = first.finished
        first.finish()
        self.assertIs(finished.result(0), first)
        second = self.p.animate({"opacity": [0, 1]}, 100)
        second.current_time = 50
        over = second.finished
        second.effect.update_timing(duration=20)
        self.assertIs(over.result(0), second)

    def test_cancel_fails_with_an_abort_error(self):
        animation = self.p.animate({"opacity": [0, 1]}, 100)
        finished = animation.finished
        animation.cancel()
        self.assertIsInstance(finished.exception(0), margen.AbortError)
        self.assertIsNot(animation.finished, finished)
        animation.play()
        self.window.advance(100)
        self.assertIs(animation.finished.result(0), animation)

    def test_finished_can_be_awaited(self):
        async def main():
            animation = self.p.animate({"opacity": [0, 1]}, 100)

            async def frames():
                while not animation.finished.done():
                    self.window.advance(20)
                    await asyncio.sleep(0)

            task = asyncio.ensure_future(frames())
            self.assertIs(await animation.finished, animation)
            await task

        asyncio.run(main())
        self.assertEqual(self.document.timeline.current_time, 100)

    def test_constructors_take_the_document_first(self):
        effect = margen.KeyframeEffect(self.document, self.p, {"opacity": [0, 1]}, duration=100)
        animation = margen.Animation(self.document, effect)
        animation.play()
        self.window.advance(50)
        self.assertEqual(self.style("opacity"), "0.5")
        self.assertEqual(animation.timeline, self.document.timeline)
        self.assertIsNone(margen.Animation(self.document, effect, None).timeline)
        self.assertEqual(len(margen.KeyframeEffect(effect).get_keyframes()), 2)
        self.assertEqual(margen.DocumentTimeline(self.document, origin_time=20).current_time, 30)

    def test_an_animation_keeps_its_class(self):
        window = margen.Window(html="<style>@keyframes a { to { opacity: 0 } } p { animation: a 1s }</style><p>text</p>", engines=[margen.Style(), margen.Animations()])
        [animation] = window.document.get_animations()
        self.assertIsInstance(animation, margen.CSSAnimation)
        self.assertIsInstance(animation.effect, margen.KeyframeEffect)
        self.assertEqual(animation.animation_name, "a")


if __name__ == "__main__":
    if not os.environ.get("MARGEN_LIBRARY"):
        sys.exit("set MARGEN_LIBRARY to libmargen: the test double has no animations")
    unittest.main()
