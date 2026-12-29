#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""Sorts the failing script tests of the style directories into gap groups 430 to 459.

The groups are described in script-style.md. A rule assigns a failure by its page, and sometimes by its name and message.
The rules were written after reading the results, so a new failure on a known page lands in that page's group and has to be
read before the group is believed.

  script-style-groups.py RESULT/wpt/bun-pages.jsonl              print the table
  script-style-groups.py RESULT/wpt/bun-pages.jsonl --write      also write it into script-style.md
  script-style-groups.py RESULT/wpt/bun-pages.jsonl --list 440   print the tests of a group

bun-pages.jsonl is in the artifact script-test-results of the engine workflow. Exit status 1 when a failure is in no group.
"""
import argparse
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PAGE = os.path.join(HERE, "script-style.md")
BEGIN, END = "<!-- script-style-groups:begin -->", "<!-- script-style-groups:end -->"

# The directories about style. The CSSOM and every parsing/ directory are groups 410 to 424 (script-css-parsing.md).
SCOPE = re.compile(
    r"^css/(css-variables|css-cascade|css-values|css-env|css-mixins|css-properties-values-api|css-pseudo|css-conditional"
    r"|css-color|css-color-hdr|css-color-adjust|css-ui|css-nesting|css-shadow|css-content|css-logical|selectors|mediaqueries)/"
    r"(?!(.*/)?parsing/)")

# number: (what the group is, who can make the tests pass)
GROUPS = {
    430: ("Calls that the C interface does not have: `matchMedia()`, `computedStyleMap()`, `pseudo()`, `@property` rules", "`margen-bindgen`"),
    431: ("Container size queries and container units", "layout"),
    432: ("`calc-size()` and `interpolate-size`", "layout ([group](css-calc-size.md))"),
    433: ("Values and sizes that come from the layout", "layout"),
    434: ("Frames, and pages that need the `Load` engine", "`navigate`; the test runner"),
    435: ("The pointer, the keyboard, focus, dialogs, canvas and other parts of a page", "`pagerun`"),
    436: ("Properties, values and selectors that the parser does not have", "`cssparse`"),
    437: ("Features that are off by default", "`crate-settings`"),
    438: ("Animations: interpolation and keyframes", "`animtimeline`"),
    439: ("How a value is written", "`cssparse`"),
    440: ("Properties that apply to `::first-line` and `::first-letter`", "`cssstyle`"),
    441: ("Highlight pseudo-elements inherit from the parent's highlight", "`cssstyle`"),
    442: ("`@scope`: implicit, nested and visited scoping roots", "`cssstyle`"),
    443: ("`var()`, `env()` and `attr()`: a name from a substitution, a fallback in braces", "`cssparse`"),
    444: ("`inherit()` and `ident()`", "`cssparse`"),
    445: ("Custom functions: units, typed parameters", "`cssstyle`"),
    446: ("System colours that the form controls do not have", "`domtree` (`html.css`)"),
    447: ("An empty custom property is written as a space", "`cssparse`"),
    448: ("Font-relative units in font properties and style queries", "`cssstyle`"),
    449: ("`random()` in custom properties, its keys, and `random-item()`", "`cssparse` and `crate-settings`"),
    450: ("Registered custom properties", "`cssstyle`"),
    452: ("`:has-slotted` looks at the nodes of a slot, not at the flattened ones", "`domtree`"),
    453: ("Single differences in computed values", "`cssstyle`"),
    454: ("Tests that expect something else than the specification or Margen's decisions", "left out"),
}

# (group, page, name or message or None), the first that matches decides.
RULES = [
    (430, r"", r"matchMedia|computedStyleMap|attributeStyleMap|\.pseudo\(|\.pseudo is not|matchContainer|CSSPseudoElement|rule\.(syntax|inherits|initialValue|style)|privateRule|StyleSheetList|adoptedStyleSheets"),
    (430, r"at-property(-cssom)?\.html|CSS-supports-CSSStyleDeclaration|getComputedStyle-listing|appearance-cssom|webkit-appearance|webkit-user-modify|mediaqueries/preferences-|match-container|register-property\.html|declaration-context|at-(supports|media)-matches\.html|css-nesting/cssom", None),
    (436, r"", r":host-context\(\)"),
    (430, r"layer-(replaceSync|stylesheet)|swash\.get|scope-implicit-constructed|scope-shadow|at-function-cssom", None),
    (431, r"function-conditionals", None),
    (433, r"function-invalidation|lh-rlh-on-root|random-unresolvable", None),
    (434, r"r(cap|ch|ex)-invalidation|style-range-dynamic", None),
    (435, r"accent-color-keyword-resolution|all-prop-initial-xml", None),
    (436, r"at-function-parsing|dashed-function-(named-arg|parsing)", None),
    (436, r"", r"::search-text|nested pseudo-element"),
    (438, r"accent-color-keyword-animation", None),
    (439, r"sibling-index-linear-gradient", None),
    (444, r"using-font-relative-units", r"ident\("),
    (454, r"font-property-unit-cycles|highlight-cascade-currentcolor-color-mix", None),
    (432, r"calc-size|interpolate-size", None),
    (434, r"url-resolution", None),
    (433, r"variable-reference-perspective-origin|trig-functions-with-runtime|selectors-case-sensitive", None),
    (431, r"set-selector-text", None),
    (439, r"calc-sibling-function-parsing|sibling-function-descriptors|cross-fade", None),
    (436, r"block-skipping|determine-registration|host-context|host-has-shadow-tree-element|forgiving-selector|lang-singleton"
          r"|class-prefix|featureless-006|before-marker", None),
    (454, r"variable-presentation-attribute|at-property-shadow|tree-scoped-sibling-function|has-slotted-functional-changing"
          r"|var-reference-registered-properties", None),
    (433, r"css-values/.*-serialize", r"as a computed value should serialize as 'matrix"),
    (431, r"mediaqueries/", r"@container"),
    (435, r"fullscreen|location-pseudo|media-pseudo-classes", None),
    (446, r"accent-color|system-color", None),
    (431, r"container-queries/(style-|query-style)", r"container units"),
    (448, r"container-queries/(style-range-dynamic|query-style-color)|font-property-unit-cycles|using-font-relative-units|lh-rlh-on-root|rlh-on-root-lengths|var-reference-unit-cycles|r(lh|ic|ex|ch|cap)-invalidation|update-subpixel-rem", None),
    (431, r"container-queries|container|scope-container", None),
    (435, r"canvas|focus|hover|active|user-(select|invalid|valid|action)|interactiv|resize-|toplayer|top-layer|modal|media/media-play|valid-invalid|open-pseudo|input-element-pseudo|view-transition|hit-test|events-on|pseudo-element-removal|inert-|scroll-button", None),
    (434, r"import|external|urls/|iframe|frame|recalc-on-font|after-font|font-face-00|lh-unit-003|layer-(font-face|media|rules)|layer-statement|idlharness|calc-in-media|scaled-viewport|viewport-units|at-media-matches|at-property-(media-query|viewport)|media-queries/", None),
    (434, r"", r"timed out|NOTRUN|contentDocument|contentWindow|DOMParser|frameDocument|FontFace|customElements"),
    (437, r"mixins/mixin|/mixins/|/private/|at-custom-media", None),
    (440, r"first-(line|letter)-(allowed|animate)", None),
    (441, r"highlight-", None),
    (442, r"scope-", None),
    (444, r"inherit-function|local-inherit|ident-function|explicit-inherit", None),
    (449, r"random-", None),
    (443, r"fallback-braces|name-substitution|var-parsing|indexed-env|env-parsing|env/syntax|env-fallback-substitution|variable-reference\.html|attr-(argument-grammar|cycle|all-types)", None),
    (447, r"variable-definition|empty-custom-property|variable-cssText|variable-substitution-variable-declaration", None),
    (445, r"css-mixins/", None),
    (452, r"css-shadow/(has-slotted|shadow-host|host-)|featureless|is-where-shadow", None),
    (436, r"css-color-hdr|forced-color-adjust|css-color-adjust/inheritance|caret-|css-ui/inheritance|css-content/inheritance|supports-(at-rule|named|details)|supports-at-rule|part/|slotted-parsing|url-request-modifiers|open-pseudo|percentage-without|var-ident", None),
    (438, r"animat|interpolation|transition|keyframe", None),
    (433, r"css-logical/|first-letter-punct|marker-(computed|intrinsic|display)|pseudo-replaced|percent|mixed-units|calc-nesting|presentational-hints", None),
    (433, r"css-values/", r"used values|used value|perty 0, expected|Layout engine"),
    (450, r"css-properties-values-api/", None),
    (439, r"css-values/(progress|hypot|round-mod|exp-log|minmax|calc-mix|calc-complex|signs-abs|clamp|typed|.*-serialize|if-conditionals|.*-invalid|calc-sibling|calc-infinity)", None),
    (453, r"", None),
]


def group_of(page, test):
    text = "%s\n%s" % (test["name"], test.get("message") or "")
    for number, page_rule, text_rule in RULES:
        if re.search(page_rule, page) and (text_rule is None or re.search(text_rule, text)):
            return number
    return None


def failures(path):
    with open(path, encoding="utf-8") as lines:
        for line in lines:
            page = json.loads(line)
            if not SCOPE.search(page["page"]):
                continue
            for test in page["tests"]:
                if test["status"] != "PASS":
                    yield page["page"], test


def table(counts):
    rows = ["| Group | What | Whose | Tests failing |", "|---|---|---|---|"]
    for number, (what, whose) in GROUPS.items():
        rows.append("| [%d](#%d) | %s | %s | %s |" % (number, number, what, whose, format(counts[number], ",")))
    rows.append("| | **All** | | **%s** |" % format(sum(counts.values()), ","))
    return "\n".join(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("results", help="bun-pages.jsonl of a run of the script tests")
    parser.add_argument("--write", action="store_true", help="write the table into script-style.md")
    parser.add_argument("--list", type=int, metavar="GROUP", help="print the tests of one group")
    options = parser.parse_args()

    counts, unknown = collections.Counter(), []
    for page, test in failures(options.results):
        number = group_of(page, test)
        if number is None:
            unknown.append((page, test["name"]))
            continue
        counts[number] += 1
        if options.list == number:
            message = (test.get("message") or test["status"]).replace("\n", " ")
            print("%s | %s | %s" % (page, test["name"].replace("\n", " ")[:100], message[:160]))
    if options.list is None:
        print(table(counts))
    if options.write:
        with open(PAGE, encoding="utf-8") as source:
            text = source.read()
        before, after = text.split(BEGIN)[0], text.split(END)[1]
        with open(PAGE, "w", encoding="utf-8") as target:
            target.write("%s%s\n%s\n%s%s" % (before, BEGIN, table(counts), END, after))
    for page, name in unknown:
        print("in no group: %s | %s" % (page, name), file=sys.stderr)
    return 1 if unknown else 0


if __name__ == "__main__":
    sys.exit(main())
