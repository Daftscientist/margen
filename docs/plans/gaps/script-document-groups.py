#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""Sorts failing script tests of the document crates into the groups of the conformance gap list, in two areas:

  css  every failure of css/css-syntax/, css/cssom/ and the CSS parsing directories              script-css-parsing.md
  dom  the failures of dom/, domparsing/, html/syntax/ and html/dom/ that did not reach the      script-dom-members.md
       engine: a member that is missing, a frame, a setting, layout, or a page that never ended

The other failures of the second area, where the engine gave another answer than the test expects, are sorted by
scripts/verify/wpt-bun/script-groups.py (script-dom-html.md).

A rule assigns a failure by its page, and sometimes by its name and message. The rules were written after reading the tests and
the engine's code, so a new failure on a known page lands in that page's group and has to be read before the group is believed.
There is no rule for "anything else": a failure that no rule knows is printed, and makes the program fail.

  script-document-groups.py css RESULT/wpt/bun-pages.jsonl              print the table
  script-document-groups.py css RESULT/wpt/bun-pages.jsonl --write      also write it into the page of the area
  script-document-groups.py css RESULT/wpt/bun-pages.jsonl --list 420   print the tests of a group

bun-pages.jsonl is in the artifact script-test-results of the engine workflow. Exit status 1 when a failure is in no group.
"""
import argparse
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "scripts", "verify", "wpt-bun"))
import run  # noqa: E402  (which pages count, and the cause that a message shows)

BEGIN, END = "<!-- groups:begin -->", "<!-- groups:end -->"

# number: (what the group is, who can make the tests pass)
CSS_GROUPS = {
    410: ("Style sheets that are loaded: `<link>`, `@import`, `@charset`", "`loader-2`"),
    411: ("`adoptedStyleSheets` and `CSSStyleSheet.replace()`", "C interface"),
    412: ("Interfaces and members of the CSSOM that are not in the C interface", "C interface"),
    413: ("Values that `getComputedStyle()` takes from the layout", "layout"),
    414: ("Gap decorations: lists, insets, breaks and visibility of rules", "done: `gap-decorations`"),
    415: ("Border radius of a side, `border-clip`, `border-shape`, longhands of `box-shadow`", "not in WebKit 2.54.3"),
    416: ("`color-layers()`", "`crate-settings`"),
    417: ("Colours: the last digits of a conversion", "`gfxtypes`"),
    418: ("Properties and keywords that WebKit's property table does not have", "`cssparse` and `cssstyle`"),
    419: ("`::scroll-button()`, `::column`, `::search-text`, `::marker` of generated content", "`cssparse` and `cssstyle`"),
    420: ("Shape functions: `polygon(round)`, `path()` and `shape()` in `shape-outside`", "`cssparse` and `cssstyle`"),
    421: ("Computed values that `cssstyle` writes in another way", "`cssstyle`"),
    422: ("Container units in `calc()` with `sign()`", "`cssstyle` ([group 52](css-math-container-units.md))"),
    423: ("How a value or a selector is written", "`cssparse`"),
    424: ("Frames, `matchMedia`, other realms and SVG pages under Bun", "test layer"),
}

# (group, page, name or message or None), the first that matches decides.
CSS_RULES = [
    (422, r"", r"sign\(\d+cq|cqw"),
    (410, r"css-syntax/charset/|HTMLLinkElement-|cssimportrule|CSSImportRule|link-element-stylesheet-title|ttwf-cssom-doc-ext|HTMLStyleElement-load|insertRule-charset-no-index|StyleSheet-properties|medialist-mutation", None),
    (410, r"cssom/", r"CSSImportRule|<link>|linkSheet|linkPlainSheet|sheet_property"),
    (411, r"cssom/(CSSStyleSheet-(constructable|replace|template)|adoptedstylesheets|StyleSheetList-constructable)", None),
    (424, r"cssom/", r"contentDocument|contentWindow|DOMParser|matchMedia|customElements|fetch\(\)"),
    (424, r"(style-attr-update-across-documents|caretPositionFromPoint-with-transformation|setproperty-null-undefined|cssom/escape|CSSStyleSheet-modify-after|style-set-property)", None),
    (424, r"\.svg$", None),
    (412, r"cssom/(CSSFontFeatureValuesRule|CSSKeyframesRule|CSSStyleDeclaration-indexed|cssom-fontfacerule|cssstyledeclaration-cssfontrule|page-descriptors|computed-style-set-property|serialize-values|CSSStyleSheet-constructable-baseURL|system-color-lowercase)", r"undefined|own_property|unicode-range|webkitTransition|NotAllowedError|expected true got false|page-orientation"),
    (412, r"cssom/(page-descriptors|cssom-fontfacerule|CSSKeyframesRule)", None),
    (418, r"cssom/serialize-values", None),
    (421, r"getComputedStyle-(resolved-min-size-auto|margins-roundtrip|insets-absolute-roundtrip)|mask-computed|webkit-box-computed|vertical-align-computed|position-visibility-computed|line-height|white-space-shorthand", None),
    (418, r"grid-lanes-shorthand|canonical-order-outline|font-face-|font-palette-values|keyframe-selectors", None),
    (423, r"transform-valid|transform-invalid|css-display/parsing/tentative/display-(valid|computed)|serialize-consecutive", None),
    (423, r"cssom/(cssstyledeclaration-csstext|flex-serialization|font-family-serialization-001)", None),
    (423, r"css-content/parsing/content-computed", r"conic-gradient\(from 1\.5708rad"),
    (413, r"cssom/(getComputedStyle|computed-style|caret|resolved-border-width)", None),
    (413, r"css-grid/|css-grid/.*subgrid", r"get-set-multiple|computes to|computed|subgrid"),
    (414, r"css-gaps/|css-multicol/parsing/column-rule", None),
    (415, r"css-borders/tentative/", None),
    (416, r"", r"color-layers"),
    (417, r"css-color/|css-color-hdr/", None),
    (419, r"scroll-button|column-pseudo|search-text|tree-abiding", None),
    (420, r"(clip-path|offset-path|shape-outside)", None),
    (413, r"transform-computed|perspective-origin|transform-origin|css-grid/.*(computed|resolution|get-set)", None),
    (418, r"", r"should set the property value|is a supported value|doesn't seem to be supported|should be a valid selector|should set|canonical"),
]
DOM_GROUPS = {
    322: ("[`document.someName`](script-dom-html.md#322)", "C interface"),
    323: ("[Event classes and `createEvent()` for them](script-dom-html.md#323)", "`pagerun`, which compiles the UI events"),
    330: ("[Elements Margen leaves out](script-dom-html.md#330): their attributes", "left out on purpose"),
    331: ("[Loading and running](script-dom-html.md#331): pages that wait for a file or a script", "left out on purpose"),
    332: ("[Needs layout or rendering](script-dom-html.md#332): scrolling, mostly", "layout"),
    333: ("[Needs simulated keys and mouse, or WPT's server](script-dom-html.md#333)", "test layer"),
    343: ("[Streaming and positional HTML insertion](script-dom-html.md#343)", "not in WebKit 2.54.3"),
    344: ("[Observables](script-dom-html.md#344)", "not in WebKit 2.54.3"),
    345: ("[Smaller features and newer text of the standard](script-dom-html.md#345)", "not in WebKit 2.54.3"),
    346: ("[Attributes of processing instructions](script-dom-html.md#346)", "not in WebKit 2.54.3"),
    425: ("[`getSelection()`](#425)", "`pagerun`, which compiles the selection"),
    426: ("[`DOMParser`, `XMLSerializer` and XPath](#426)", "left out on purpose"),
    427: ("[Documents in frames and other windows](#427)", "left out on purpose"),
    428: ("[`createValueRange()`](#428)", "not in WebKit 2.54.3"),
    429: ("[Switched off by a setting: `moveBefore()`, `enterkeyhint`, `switch`, `download`](#429)", "`crate-settings`"),
    430: ("[`customElements`](#430)", "left out on purpose"),
    431: ("[Single members](#431)", "C interface"),
}

# The first rules go by the page: there the feature under test is missing, whatever each message names first.
DOM_RULES = [
    (346, r"dom/nodes/processing-instruction-attributes", None),
    (344, r"dom/observable/", None),
    (428, r"dom/ranges/tentative/OpaqueRange", None),
    (343, r"domparsing/(.*stream-|positional-|html-unsafe-external|html-insertion-methods)|html/dom/partial-updates/", None),
    (322, r"html/dom/documents/dom-tree-accessors/nameditem-", None),
    (429, r"", r"disabled by a runtime setting"),
    (429, r"dom/nodes/moveBefore/moveBefore-(disconnected|name|shadow|image)", None),
    (330, r"html/dom/reflection-", r"^(audio|canvas|dialog|embed|frame|frameset|iframe|marquee|object|param|script|source|track|video)\."),
    (345, r"html/dom/reflection-embedded", r"^area\.(hreflang|type)\b"),
    (331, r"html/dom/(render-blocking/|documents/dom-tree-accessors/Document.currentScript)|html/syntax/speculative-parsing/", None),
    (427, r"dom/ranges/Range-(clone|extract|delete)Contents\.html|dom/nodes/(Document-createElement(NS|-namespace)?\.html|node-(creation-)?realm|insertion-removing-steps/.*(iframe|frame))", None),
    # Then by what is missing.
    (425, r"", r"getSelection"),
    (426, r"", r"DOMParser|XMLSerializer|XPath|XMLHttpRequest"),
    (430, r"", r"customElements"),
    (333, r"", r"action_sequence|testdriver|test_driver|fetch\(\) URL is invalid"),
    (332, r"", r"the Layout engine|(offset|client|scroll)(Left|Top|Width|Height)|scroll(To|By|IntoView)|getClientRects"),
    (323, r"dom/(events/Event-subclasses-constructors|nodes/Document-createEvent)", None),
    (323, r"", r"(Mouse|Focus|Keyboard|UI|Pointer|Wheel|Touch|HashChange)Event\b"),
    (427, r"", r"contentDocument|contentWindow|frames\[|window\.open|doc\.(open|createElement|documentElement)|inner[A-Z]?\w*\.|otherWindow|new rendered document|eventListenerGlobalObject"),
    # What is left, page by page.
    (427, r"dom/events/event-global-extra|dom/nodes/((Comment|Text)-constructor|Node-parentNode|Document-cloneNode-base-url)|domparsing/outerhtml-03", None),
    (427, r"html/syntax/parsing/(the-end|truncated-markup-declaration-at-eof|parser-text-node-coalescing-and-mutations)", None),
    (426, r"dom/nodes/MutationObserver-textContent", None),
    (427, r"dom/nodes/Node-isEqualNode-xhtml|html/dom/elements/global-attributes/cdata-dir_auto", None),
    (345, r"html/dom/documents/resource-metadata-management/document-promises", None),
    (331, r"html/dom/documents/resource-metadata-management/document-readyState", None),
    (331, r"dom/nodes/insertion-removing-steps/|domparsing/createContextualFragment-external|html/syntax/parsing/ambiguous-ampersand", None),
    (330, r"", r"HTMLFrameSetElement|showModal|namespaced src attribute"),
    (333, r"dom/events/(scrolling/|pointer-event-document-move|Event-dispatch-redispatch)|moveBefore/fullscreen-preserve", None),
    (322, r"html/dom/(historical|elements/global-attributes/dir-auto-dynamic-changes)", None),
    (431, r"dom/events/(webkit-(animation|transition)|shadow-relatedTarget|event-global-event-targets|passive-by-default-non-node|Event-isTrusted|window-composed-path|CustomEvent|EventTarget-|Event-(constructors|init-while|dispatch-(listener-order|on-disabled)))", None),
    (431, r"dom/nodes/namespaced-attribute-mutations|domparsing/parsed-document-origin|html/dom/(usvstring-reflection|documents/resource-metadata-management/document-cookie|aria-element-reflection-disconnected)", None),
]

# name: (which pages, the page to write into, groups, rules)
AREAS = {
    "css": (r"css/(css-syntax/|cssom/|(.*/)?parsing/)", "script-css-parsing.md", CSS_GROUPS, CSS_RULES),
    "dom": (r"(dom|domparsing|html/syntax|html/dom)/", "script-dom-members.md", DOM_GROUPS, DOM_RULES),
}


def failures(area, path):
    """(group or None, page, name, message) of every failing test of the area."""
    scope, _, _, rules = AREAS[area]
    rules = [(group, re.compile(page), re.compile(text) if text else None) for group, page, text in rules]
    with open(path, encoding="utf-8") as lines:
        for line in lines:
            page = json.loads(line)
            if not re.match(scope, page["page"]) or (area == "dom" and not run.is_enrolled(page)):
                continue
            for test in page["tests"]:
                if test["status"] == "PASS" or (area == "dom" and run.cause_of(test) in (run.OTHER, run.ANIMATIONS)):
                    continue
                name, message = test["name"], test.get("message") or test["status"]
                text = name + "\n" + message
                group = next((g for g, p, t in rules if p.search(page["page"]) and (t is None or t.search(text))), None)
                yield group, page["page"], name, message


def table(area, counts):
    rows = ["| Group | What | Whose | Tests failing |", "|---|---|---|---|"]
    link = "[{0}](#{0})" if area == "css" else "{0}"
    rows += [f"| {link.format(g)} | {what} | {whose} | {counts[g]:,} |" for g, (what, whose) in AREAS[area][2].items()]
    return "\n".join(rows + [f"| | **All** | | **{sum(counts.values()):,}** |"])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("area", choices=AREAS)
    parser.add_argument("pages")
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--list", type=int)
    arguments = parser.parse_args()
    found = list(failures(arguments.area, arguments.pages))
    if arguments.list:
        for group, page, name, message in found:
            if group == arguments.list:
                print(f"{page}\t{name}\t{message[:200]}".replace("\n", " "))
        return 0
    counts = collections.Counter(group for group, *_ in found)
    missing = counts.pop(None, 0)
    print(table(arguments.area, counts))
    if arguments.write:
        document = os.path.join(HERE, AREAS[arguments.area][1])
        with open(document, encoding="utf-8") as source:
            text = source.read()
        before, rest = text.split(BEGIN)
        after = rest.split(END)[1]
        with open(document, "w", encoding="utf-8") as target:
            target.write(f"{before}{BEGIN}\n{table(arguments.area, counts)}\n{END}{after}")
    if missing:
        for group, page, name, message in found:
            if group is None:
                print(f"{page}\t{name}\t{message[:200]}".replace("\n", " "), file=sys.stderr)
        print(f"{missing} failures are in no group", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
