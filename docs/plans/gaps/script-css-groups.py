#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""Sorts the failing script tests of CSS syntax, the CSSOM and the CSS parsing directories into gap groups 410 to 424.

The groups are described in script-css-parsing.md. A rule assigns a failure by its page, and sometimes by its name and message.
The rules were written after reading the tests and the engine's code, so a new failure on a known page lands in that page's
group and has to be read before the group is believed.

  script-css-groups.py RESULT/wpt/bun-pages.jsonl              print the table
  script-css-groups.py RESULT/wpt/bun-pages.jsonl --write      also write it into script-css-parsing.md
  script-css-groups.py RESULT/wpt/bun-pages.jsonl --list 420   print the tests of a group

bun-pages.jsonl is in the artifact script-test-results of the engine workflow. Exit status 1 when a failure is in no group.
"""
import argparse
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PAGE = os.path.join(HERE, "script-css-parsing.md")
BEGIN, END = "<!-- script-css-groups:begin -->", "<!-- script-css-groups:end -->"
SCOPE = re.compile(r"^css/(css-syntax/|cssom/|(.*/)?parsing/)")

# number: (what the group is, who can make the tests pass)
GROUPS = {
    410: ("Style sheets that are loaded: `<link>`, `@import`, `@charset`", "`loader-2`"),
    411: ("`adoptedStyleSheets` and `CSSStyleSheet.replace()`", "C interface"),
    412: ("Interfaces and members of the CSSOM that are not in the C interface", "C interface"),
    413: ("Values that `getComputedStyle()` takes from the layout", "layout"),
    414: ("Gap decorations: lists, insets, breaks and visibility of rules", "not in WebKit 2.54.3"),
    415: ("Border radius of a side, `border-clip`, `border-shape`, longhands of `box-shadow`", "not in WebKit 2.54.3"),
    416: ("`color-layers()`", "`crate-settings`"),
    417: ("Colours: precision of a conversion, and values that need the style of an element", "`cssparse`"),
    418: ("Properties and keywords that WebKit's property table does not have", "`cssparse` and `cssstyle`"),
    419: ("`::scroll-button()`, `::column`, `::search-text`, `::marker` of generated content", "`cssparse` and `cssstyle`"),
    420: ("Shape functions: `polygon(round)`, one radius in `ellipse()`, `path()` and `shape()` in `shape-outside`", "`cssparse` and `cssstyle`"),
    421: ("Computed values that `cssstyle` writes in another way", "`cssstyle`"),
    422: ("Container units in `calc()` with `sign()`", "`cssstyle` ([group 52](css-math-container-units.md))"),
    423: ("How a value or a selector is written", "`cssparse`"),
    424: ("Frames, `matchMedia`, other realms and SVG pages under Bun", "test layer"),
}

# (group, page, name or message or None), the first that matches decides.
RULES = [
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
    (423, r"transform-valid|perspective-(in)?valid|transform-invalid|display-(valid|computed)|text-box|serialize-consecutive", None),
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
    (423, r"", None),
]
COMPILED = [(group, re.compile(page), re.compile(text) if text else None) for group, page, text in RULES]


def failures(path):
    """(group or None, page, name, message) of every failing test in the scope."""
    with open(path, encoding="utf-8") as lines:
        for line in lines:
            page = json.loads(line)
            if not SCOPE.match(page["page"]):
                continue
            for test in page["tests"]:
                if test["status"] == "PASS":
                    continue
                name, message = test["name"], test.get("message") or ""
                text = name + "\n" + message
                group = next((g for g, p, t in COMPILED if p.search(page["page"]) and (t is None or t.search(text))), None)
                yield group, page["page"], name, message


def table(counts):
    rows = ["| Group | What | Whose | Tests failing |", "|---|---|---|---|"]
    rows += [f"| [{g}](#{g}) | {what} | {whose} | {counts[g]:,} |" for g, (what, whose) in GROUPS.items()]
    return "\n".join(rows + [f"| | **All** | | **{sum(counts.values()):,}** |"])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("pages")
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--list", type=int)
    arguments = parser.parse_args()
    found = list(failures(arguments.pages))
    if arguments.list:
        for group, page, name, message in found:
            if group == arguments.list:
                print(f"{page}\t{name}\t{message[:200]}".replace("\n", " "))
        return 0
    counts = collections.Counter(group for group, *_ in found)
    missing = counts.pop(None, 0)
    print(table(counts))
    if arguments.write:
        with open(PAGE, encoding="utf-8") as source:
            text = source.read()
        before, rest = text.split(BEGIN)
        after = rest.split(END)[1]
        with open(PAGE, "w", encoding="utf-8") as target:
            target.write(f"{before}{BEGIN}\n{table(counts)}\n{END}{after}")
    if missing:
        print(f"{missing} failures are in no group", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
