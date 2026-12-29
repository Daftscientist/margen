#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""Sorts failing script tests into groups by what has to change for them to pass: those of the DOM and HTML, and those of
animations.

The runner (run.py) sorts failures by their message. The largest of its causes, "The engine gave another answer than the test
expects", says little: behind it are defects of the engine, limits of the test layer, features left out on purpose and
features WebKit does not have. This tool gives every such failure of an area one of the groups of the area's page:

  dom-html     the pages of DIRECTORIES                     docs/plans/gaps/script-dom-html.md
  animations   the pages about animations, and every other  docs/plans/gaps/script-animations.md
               failure that run.py puts down to animations

A group was made by reading tests and code; the rules below assign a test to it by its page, its name and its message, so a
new failure on a known page lands in that page's group and has to be checked by hand.

  script-groups.py RESULT/wpt/bun-pages.jsonl                    print the groups and their counts
  script-groups.py AFTER.jsonl --before BEFORE.jsonl --write     also write the tables into the documents
  script-groups.py AFTER.jsonl --list 305                        print the tests of a group
  script-groups.py AFTER.jsonl --area animations ...             the same for the animations (the default is dom-html)

bun-pages.jsonl is in the artifact script-test-results of the engine workflow. Exit status 1 when a failure is in no group.
"""
import argparse
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import animation_groups  # noqa: E402
import run  # noqa: E402  (run.py next to this file: which pages count, and the cause of a failure)

GAPS = os.path.join(ROOT, "docs", "plans", "gaps")
GAP_LIST = os.path.join(ROOT, "docs", "plans", "conformance-gaps.md")
DIRECTORIES = ("dom/", "html/syntax/", "html/dom/", "html/semantics/", "domparsing/", "shadow-dom/")

ENGINE, LAYER, API, LAYOUT = "engine", "test layer", "C interface", "layout"
PURPOSE, WEBKIT = "left out on purpose", "not in WebKit 2.54.3"

# number: (what the group is, whose the cause is, days of work left; None where nothing is to be done here)
GROUPS = {
    300: ("A window's document did not count as active: focus, popovers, forms", ENGINE, 1),
    301: ("The window's document has WebCore's bare settings: no date, time, colour, month and week inputs", ENGINE, 0.5),
    302: ('`popover="hint"` is switched off', ENGINE, 0.2),
    303: ("`<template shadowrootmode>` in a window's HTML makes no shadow tree", ENGINE, 0.2),
    304: ("Tasks and rendering updates of the engine: `toggle`, `slotchange`, transient observers, focus on what is hidden", API, 1),
    305: ("Single defects", ENGINE, 2),
    306: ("A click activated more than one element of its path", ENGINE, 1),
    310: ("Event handlers, the window as an event target, `window.event`", LAYER, 0.5),
    311: ("Names and conversions of JavaScript bindings", LAYER, 0.5),
    312: ("Limits of the layer: lone surrogates, other realms, page variants", LAYER, None),
    321: ("`event.composedPath()`", API, 0.5),
    322: ("`document.someName`", API, 0.5),
    323: ("Event classes and `createEvent()` for them: `view` and `TouchEvent` are left out", PURPOSE, None),
    324: ("Single members: `relList` of SVG and MathML elements and `files` of an input are left out", PURPOSE, None),
    330: ("Elements Margen leaves out: media, frames, plug-ins, `<canvas>`, `<marquee>`; the source of scripts", PURPOSE, None),
    331: ("Loading and running: images, style sheets, scripts, cookies, navigation", PURPOSE, None),
    332: ("Needs layout or rendering", LAYOUT, None),
    333: ("Needs simulated keys and mouse, or WPT's server", LAYER, None),
    334: ("Decoding bytes, HTTP headers, and parsing with scripts switched on", PURPOSE, None),
    335: ("Events of devices, messages, storage and touch", PURPOSE, None),
    336: ("`<dialog>` and the Fullscreen API", PURPOSE, None),
    340: ("ARIA attributes reflected as enumerations", WEBKIT, None),
    341: ("Customizable `<select>`", WEBKIT, None),
    342: ("Drafts: reference targets, interest invokers, heading offsets, reading flow, focus groups", WEBKIT, None),
    343: ("Streaming and positional HTML insertion", WEBKIT, None),
    344: ("Observables", WEBKIT, None),
    345: ("Smaller features and newer text of the standard", WEBKIT, None),
    346: ("Attributes of processing instructions", WEBKIT, None),
}

INPUT = r"html/semantics/forms/the-input-element/"
ABSENT = r"(iframe|object|video|audio|frame|track|embed|marquee|param|frameset|canvas)"

# (group, pattern in the page, pattern in "<test name> => <message>"); the first rule that fits decides.
RULES = [
    (333, r"", r"testdriver|\{\{(host|ports|domains)|action_sequence\(\)|get_computed_(role|label)|bad config: file=null|idl_test setup|getEvent is not"),
    (333, r"radio-focus-navigation", r""),   # fails after a test of the same page that presses keys
    (304, r"popover-shadowhost-focus|the-fieldset-element/disabled-003|toggleevent-source", r""),
    (312, r"form-named-items-non-descendant", r"after a lookup => .*property 0"),   # a script that runs while the page is parsed
    (312, r"selection-not-application", r"input\[type=\]"),   # the page with the types in its address
    (331, r"the-link-element/|document-lastModified", r""),   # when style sheets load, and the address and age of the page
    (345, r"innerhtml-01", r""),              # refuses to write a tree that is not well-formed XML
    (345, r"button-type", r""),               # a button with a command has the type "button"
    (345, r"commandfor-shadow-host", r""),    # a command event stays in its shadow tree
    (345, r"popover-remove-attribute|popover-events", r""),   # popovers closed while they open: one toggle event each
    (305, r"event-post-dispatch-listenerless|imperative-slot-api-(cross|disconnected)", r""),
    (306, r"button-click-submits", r""),
    (312, r"MutationObserver-xml|parsed-document-origin|Event-constructors", r""),
    (332, r"mouse-event-retarget|wrapping-transformation|popover-attribute-all", r""),
    (324, r"valueasdate", r""),
    (330, r"nameditem", r"(?i)iframe|embed|object|named-property collection|tree order"),   # with <object> elements
    (330, r"DOMTokenList-coverage", r"^iframe"),
    (330, r"canvas-descendants-focusability", r""),
    (332, r"col-span-limits", r""),
    (334, r"the-input-byte-stream|the-lang-attribute-(003|011)", r""),
    (345, r"SubmitEvent", r"remains set after dispatch"),
    (340, r"aria-attribute-reflection-enumerated", r""),
    (341, r"customizable-|filterable-select|the-select-element/(select-popover|select-option-focusable)|selectedcontent"
          r"|on-scroll-behavior|fullscreen-behavior|details-toggle-source-commandfor", r""),
    (336, r"dialog", r""),
    (336, r"/reflection-", r"^dialog\."),
    (336, r"popover|Node-cloneNode|html/semantics/interfaces", r"(?i)dialog|fullscreen"),
    (342, r"reference-target|interestfor|interest|headingoffset|reading-flow|focus-?group|/openable|permission-element"
          r"|html/dom/partial-updates|focus-menu-elements|tentative/focus-(navigation-)?scroller|Range-expand-shadow", r""),
    (343, r"stream-html|/streaming|positional-methods|domparsing/.*[Ss]tream|domparsing/(tentative/)?(positional|all-stream)", r""),
    (344, r"observable/", r""),
    (345, r"pattern_attribute_v_flag|email-value-idn|access-key-label|checkbox-defaultIndeterminate|shadowrootadoptedstylesheets"
          r"|parser-reparented|input-checkbox-switch|no-browsing-context|dom/historical|document-promises", r""),
    (345, r"patternMismatch", r"`v`|regular expression"),
    (345, r"/reflection-", r"^(area|HTMLAreaElement)\.(hreflang|type)|^link\.(as|blocking|fetchPriority|imageS)"
                           r"|^script\.(blocking|fetchPriority)|^(source|img)\.fetchP"),
    (303, r"", r"\.shadowRoot\.|shadowRoot\.(querySelector|getElementById)'|Should have a shadow tree|'outerRoot\.|Multiple roots"),
    (302, r"popover-invoking-attribute|popover.*hint", r""),
    (302, r"popover", r"hint"),
    (346, r"processing-instruction-attributes", r""),
    (321, r"composed-path|composedPath|Extensions-to-Event|event-composed\.|event-with-related|event-post-dispatch|event-inside"
          r"|event-dispatch-order|capturing-and-bubbling", r""),
    (322, r"nameditem-|dom-tree-accessors/nameditem", r""),
    (335, r"Document-createEvent|EventTarget-dispatchEvent", r"(?i)devicemotion|deviceorientation|message|storage|touch"),
    (323, r"Document-createEvent|Event-subclasses|synthetic-events-cancelable|EventTarget-dispatchEvent|Event-init-while"
          r"|event-interface\.html|Event-constructors", r""),
    (324, r"newline-normalization|constructing-form-data-set|/files\.html|formdata|dom-domstringmap|parsed-document-origin"
          r"|innerhtml-01|StaticRange-constructor|DOMTokenList-coverage|aria-element-reflection", r""),
    (332, r"innertext|scroll-|scrollend|visibility-hidden-scrolls|display-none|select-multiple-resize|imperative-slot-initial-fallback"
          r"|popover-focus|popover-light-dismiss|popover-attribute-basic", r""),
    (331, r"naturalWidth|relevant-mutations|svg-img-density|/img[.-]|delay-load|image-loading|invisible-image|picture-loading"
          r"|current-request|update-src|update-the-image|dimension-getter|implicit-sizes|the-img-element/(?!srcset/parse)"
          r"|link-(style-error|multiple|rel)|stylesheet-|LinkStyle|style_load|render-blocking|interactions-of-styling"
          r"|insertion-removing-steps|post-connection|currentScript|document-cookie|readyState|the-end|DOMContentLoaded"
          r"|remove-next-sibling|html5lib_write|ambiguous-ampersand|MutationObserver-document|rellist-feature"
          r"|ProcessingInstruction-escapes|controls-inside-link|createContextualFragment\.html|unclosed-script", r""),
    (330, r"/reflection-", r"^" + ABSENT + r"\.|^script\.(src|crossOrigin)"),
    (330, r"html/semantics/interfaces|Node-cloneNode|Document\.body|Body-FrameSet|name-content-attribute|clicking-interactive"
          r"|willValidate|nameditem|window-frames|form-elements-filter", r""),
    (334, r"html/syntax/charset|meta-inhead|quotes-in-meta|noscript|tokenizer-modes-001|escaping\.html|serializing\.html", r""),
    (312, r"surrogate|TreeWalker-realm|querySelector-escapes|createProcessingInstruction|usvstring|Range-in-shadow-after", r""),
    (331, r"single-activation", r"_link"),   # needs a link that navigates
    (304, r"single-activation", r"<details"),
    (306, r"single-activation", r""),
    (301, r"type-change-state|/color|month|week|stepup|stepdown|input-step|valueasnumber|valueasdate|/time|/date|datetime"
          r"|default-type|leading-zeroes|valueMode|inrange-outofrange|form-validation-(checkValidity|validity)"
          r"|input-type-change-value|selection-not-application|" + INPUT + r"selection|dir-auto-form|selection-start-end|input-seconds", r""),
    (301, r"/reflection-forms", r"^input\.type"),
    (304, r"slotchange|transient-registered|toggle-source|toggleEvent|toggle-event|imperative-slot-api|MutationObserver-xml"
          r"|popover-(toggle|events)|activation-behavior|popover-remove-attribute", r""),
    (303, r"shadow-dom/|declarative", r"shadowRoot|[Ss]hadow root|template|adopted|opt-in|leftover|TypeError: null|declarative"),
    (310, r"passive-by-default|handler|event-global|activation|Event-dispatch|signal|the-body", r""),
    (311, r"dataset|aria-|createElementNS|createDocument|namespaced-attribute|Node-textContent|stringifier|insertBefore"
          r"|moveBefore/Node|form-nameditem|attributes\.html|srcset/parse|HTMLCollection|Element-children|live-coll"
          r"|domstringmap|Node-appendChild|webkit|url|property-names|unscopable|prototype|imperative-invokers"
          r"|TreeWalker|NodeIterator", r""),
    (300, r"popover|focus|activeElement|form|command|submit|reset|disabled|button|label|select|textfield|output|details"
          r"|inert|fieldset|input-element|textarea", r""),
    (305, r"", r""),
]


class Area:
    """Groups of failures, the rules that assign them, and the documents that hold their tables."""

    def __init__(self, groups, rules, holds, brief, marker):
        self.groups, self.rules = groups, rules
        self.holds = holds                                   # (page, cause) -> whether the area has the failure
        self.brief = os.path.join(GAPS, brief)               # the page with the table of groups
        self.marker = marker                                 # the marks around the short table in GAP_LIST

    def group_of(self, page, name, message):
        text = "%s => %s" % (name, message)
        return next((group for group, in_page, in_text in self.rules if re.search(in_page, page) and re.search(in_text, text)), None)

    def failures(self, path):
        """(group, page, test name, message) of each failure of the area in a run's bun-pages.jsonl."""
        with open(path, encoding="utf-8") as f:
            for line in f:
                result = json.loads(line)
                page = result["page"]
                if not run.is_enrolled(result):
                    continue
                for test in result["tests"]:
                    if test["status"] != "PASS" and self.holds(page, run.cause_of(test)):
                        message = test.get("message") or ""
                        yield self.group_of(page, test["name"], message), page, test["name"], message

    def count(self, path):
        return collections.Counter(group for group, *_ in self.failures(path))


def about_animations(page, cause):
    return cause == run.ANIMATIONS or (cause == run.OTHER and animation_groups.PAGES.search(page) is not None)


AREAS = {
    "dom-html": Area(GROUPS, RULES, lambda page, cause: cause == run.OTHER and page.startswith(DIRECTORIES) and not about_animations(page, cause),
                     "script-dom-html.md", "script-groups"),
    "animations": Area(animation_groups.GROUPS, animation_groups.RULES, about_animations, "script-animations.md", "script-groups-animations"),
}


def table(groups, before, after):
    lines = ["| Group | What | Whose | %sTests failing | Days left |" % ("Failed before | " if before else ""),
             "|---|---|---|%s---|---|" % ("---|" if before else "")]
    for number, (title, owner, days) in groups.items():
        old, new = before.get(number, 0) if before else 0, after.get(number, 0)
        left = "-" if days is None or not new else ("%g" % days)
        lines.append("| [%d](#%d) | %s | %s | %s%s | %s |" % (
            number, number, title, owner, "%s | " % format(old, ",") if before else "", format(new, ","), left))
    lines.append("| | **All** | | %s**%s** | |" % (
        "**%s** | " % format(sum(before.values()), ",") if before else "", format(sum(after.values()), ",")))
    return "\n".join(lines)


def table_by_owner(groups, before, after):
    lines = ["| Whose | Groups | %sTests failing |" % ("Failed before | " if before else ""),
             "|---|---|%s---|" % ("---|" if before else "")]
    owners = collections.OrderedDict()
    for number, (_, owner, _) in groups.items():
        owners.setdefault(owner, []).append(number)
    for owner, numbers in owners.items():
        old, new = (sum(counts.get(n, 0) for n in numbers) for counts in (before or {}, after))
        lines.append("| %s | %s | %s%s |" % (
            owner[0].upper() + owner[1:], ", ".join(map(str, numbers)), "%s | " % format(old, ",") if before else "", format(new, ",")))
    lines.append("| **All** | | %s**%s** |" % (
        "**%s** | " % format(sum(before.values()), ",") if before else "", format(sum(after.values()), ",")))
    return "\n".join(lines)


def write_between_markers(path, marker, text):
    begin, end = "<!-- %s:begin -->" % marker, "<!-- %s:end -->" % marker
    with open(path, encoding="utf-8") as f:
        head, rest = f.read().split(begin)
    with open(path, "w", encoding="utf-8") as f:
        f.write("%s%s\n%s\n%s%s" % (head, begin, text, end, rest.split(end)[1]))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0].replace("\n", " "))
    ap.add_argument("pages", help="bun-pages.jsonl of a run")
    ap.add_argument("--area", choices=AREAS, default="dom-html", help="which failures (dom-html)")
    ap.add_argument("--before", help="bun-pages.jsonl of an earlier run, for a second column")
    ap.add_argument("--list", type=int, help="print the tests of this group")
    ap.add_argument("--write", action="store_true", help="write the tables into the area's page and docs/plans/conformance-gaps.md")
    args = ap.parse_args()
    area = AREAS[args.area]
    if args.list:
        for group, page, name, message in area.failures(args.pages):
            if group == args.list:
                print("%s | %s => %s" % (page, name, message.replace("\n", " ")[:200]))
        return 0
    before = area.count(args.before) if args.before else None
    after = area.count(args.pages)
    text = table(area.groups, before, after)
    print(text)
    if args.write:
        write_between_markers(area.brief, "script-groups", text)
        write_between_markers(GAP_LIST, area.marker, table_by_owner(area.groups, before, after))
    unknown = set(after) - set(area.groups)
    if unknown:
        print("failures in no group: %s" % after[None], file=sys.stderr)
    return 1 if unknown else 0


if __name__ == "__main__":
    sys.exit(main())
