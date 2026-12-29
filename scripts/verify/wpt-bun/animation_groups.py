# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""The groups of the failing script tests about animations, for script-groups.py: docs/plans/gaps/script-animations.md says
what each group is. The first rule that fits a failure decides."""
import re

ENGINE, LAYER, API, LAYOUT = "engine", "test layer", "C interface", "layout"
PURPOSE, WEBKIT = "left out on purpose", "not in WebKit 2.54.3"
FLAG = "switched off in WebKit"

# The pages about animations.
PAGES = re.compile(r"(^|/)animations?/|^css/css-(animations|transitions)/|^web-animations/|^scroll-animations/")

# number: (what the group is, whose the cause is, days of work left; None where nothing is to be done here)
GROUPS = {
    380: ("`calc-size()` and `interpolate-size`", WEBKIT, None),
    381: ("Rules in the gaps of a grid or a flex container", WEBKIT, None),
    382: ("Other properties and values that WebKit does not read", WEBKIT, None),
    383: ("Animation triggers and newer parts of scroll-driven animations", WEBKIT, None),
    395: ("Properties that WebKit reads only with a setting on", FLAG, None),
    384: ("WebKit animates the value in another way than the test asks", WEBKIT, None),
    385: ("Scroll and view timelines: nothing scrolls in a window", LAYOUT, None),
    386: ("Values that `getComputedStyle()` takes from the layout", LAYOUT, None),
    387: ("The `Layout` engine cannot lay the page out", LAYOUT, None),
    388: ("SVG's own animations (`<animate>`, `<set>`)", API, 3),
    389: ("CSS Typed OM: times, offsets and values as objects", API, None),
    390: ("When a style change starts, cancels or keeps a transition", WEBKIT, None),
    391: ("Animations of pseudo-elements", WEBKIT, None),
    392: ("Keyframes: offsets that are calculated, and clamping", WEBKIT, None),
    393: ("`<dialog>`, frames, the load event, simulated clicks", PURPOSE, None),
    394: ("Single defects", WEBKIT, None),
}

UNREAD = r"should be supported|property should be set|(is|be) a (supported|valid)|doesn't seem to be supported"

# (group, pattern in the page, pattern in "<test name> => <message>")
RULES = [
    (387, r"", r"cannot lay this document out"),
    (387, r"css-transitions/properties-value-003", r""),   # a container with columns stops the page, so no event comes
    (380, r"calc-size", r""),
    (381, r"css-gaps", r""),
    (388, r"^svg/", r""),
    (388, r"", r"pauseAnimations|setCurrentTime"),
    (383, r"animation-trigger|TimelineTrigger|timeline-names-ident", r""),
    (389, r"", r"CSS\.\w+ is not a function|CSSMathSum|CSSNumericValue|computedStyleMap|percentage of a scroll-driven|actual\.unit"
                r"|'actual' unit type|C API does not provide"),
    (385, r"^scroll-animations/", r""),
    (395, r"object-view-box|baseline-source|color-hdr", UNREAD),
    (382, r"", UNREAD),
    (393, r"dialog|iframe|before-load|display-none-transition-finished|document-timelines|container-queries/get-animations", r""),
    (391, r"pseudo|KeyframeEffect/target|KeyframeEffect-target", r""),
    (391, r"", r"pseudo-element|::(before|after|marker)"),
    (390, r"starting-style|after-change|reparent|disconnected-element|canceling|display-none|replacement|width\.html"
          r"|properties-value-002", r""),
    (392, r"clamping|KeyframeEffect/(constructor|setKeyframes|processing)|opacity-auto", r""),
    # WebKit fails these two like Margen: the rounding of an angle, and a matrix taken apart in another order.
    (384, r"/rotate-(composition|interpolation)|transform-interpolation-005", r""),
    (386, r"css-transforms/|transform|width-(interpolation|composition)|calc-interpolation|missing-values|box-sizing"
          r"|move-after|responsive/|iteration-composite|commitStyles", r""),
    (384, r"interpolation|composition|discrete|font-|text-decoration-inset|random|clip-path|aspect-ratio|outline", r""),
    (394, r"", r""),
]
