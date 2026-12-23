# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""The web-platform-tests cases that margen_wpt runs, read from a WPT checkout without running any JavaScript.

Each case is a dict with an "id" (the test file, " | ", and the subtest name as WPT names it, or as close as the data
allows), an "area" (the README's results table) and the fields margen_wpt reads for its "kind"
(webkit/Source/Margen/wpt.cpp describes them). tests/wpt/README.md explains what is read from where.
"""
import json
import os
import re

from jsliteral import NotLiteral, assignment_value, call_arguments
from wpt_animation_cases import animation_types_cases, page_script_cases

HTML5LIB_DIR = "html/syntax/parsing/resources"
QSA_TEST = "dom/nodes/ParentNode-querySelector-All.html"
QSA_CONTENT = "dom/nodes/ParentNode-querySelector-All-content.html"
SELECTORS_PARSING_DIR = "css/selectors/parsing"

# The README's name for the animation area: the parsing tests of the two animation modules, the tests of
# web-animations and the reftests of all three directories are counted under it, not under CSSOM and computed style.
ANIMATIONS_AREA = "Animations and transitions"
ANIMATION_MODULES = ["css-animations", "css-transitions"]

# The README's name for the SVG area: the reftests of svg/ and the parsing and computed-value tests of SVG's own
# properties (fill, stroke, the geometry properties, markers, gradients, text) in its subdirectories.
SVG_AREA = "SVG"
SVG_PARSING_DIRS = ["svg/geometry/parsing", "svg/interact/parsing", "svg/painting/parsing", "svg/path/parsing",
                    "svg/pservers/parsing", "svg/text/parsing"]

# The CSS modules whose parsing/ tests are read for the CSSOM (specified values) and computed-style areas.
CSS_PARSING_MODULES = [
    "CSS2", "css-align", "css-animations", "css-backgrounds", "css-box", "css-cascade", "css-color", "css-conditional",
    "css-display",
    "css-flexbox", "css-fonts", "css-grid", "css-lists", "css-logical", "css-overflow", "css-position", "css-sizing",
    "css-text", "css-transitions", "css-ui", "css-variables", "css-writing-modes", "cssom", "mediaqueries",
]


def _escape_for_name(text):
    """html/syntax/parsing/resources/test.js escapeForName: control characters as \\n, \\r, \\t or \\xNN."""
    out = []
    for ch in text:
        code = ord(ch)
        if code == 0x0A:
            out.append("\\n")
        elif code == 0x0D:
            out.append("\\r")
        elif code == 0x09:
            out.append("\\t")
        elif code < 0x20:
            out.append("\\x%02x" % code)
        else:
            out.append(ch)
    return "".join(out)


def parse_dat(text):
    """html5lib-tests .dat entries, read as test.js parseDat (and html5lib-python's TestData) read them."""
    if text.endswith("\n"):
        text = text[:-1]
    file_lines = text.split("\n")
    cases, data, key = [], None, None

    def normalise(obj):
        return {k: (v[:-1] if v.endswith("\n") else v) for k, v in obj.items()}

    for i, raw in enumerate(file_lines):
        line = raw + ("" if i == len(file_lines) - 1 else "\n")
        heading = line[1:].strip() if line.startswith("#") else None
        if heading:
            if data is not None and (heading == "description" or (heading == "data" and key != "description")):
                if key is not None and len(data[key]) > 0:
                    data[key] = data[key][:-1]
                cases.append(normalise(data))
                data = None
            if data is None:
                data = {}
            key = heading
            data[key] = ""
        elif key is not None:
            data[key] += line
    if data is not None:
        cases.append(normalise(data))
    return [{
        "description": c.get("description"),
        "data": c.get("data", ""),
        "document": c.get("document", ""),
        "fragment": c.get("document-fragment"),
        "script_on": "script-on" in c,
        "script_off": "script-off" in c,
    } for c in cases]


def html5lib_cases(wpt):
    """Tree-construction cases of the .dat files WPT's html5lib_url.html lists. The engine has no scripting, so the
    entries marked #script-on (which WPT runs) are left out and those marked #script-off (which WPT leaves out) are run."""
    wrapper = open(os.path.join(wpt, "html/syntax/parsing/html5lib_url.html"), encoding="utf-8").read()
    files = re.findall(r'<meta\s+name=["\']?variant["\']?\s+content=["\']\?file=([\w-]+)["\']', wrapper)
    cases = []
    for name in files:
        path = "%s/%s.dat" % (HTML5LIB_DIR, name)
        with open(os.path.join(wpt, path), encoding="utf-8", newline="") as f:
            entries = parse_dat(f.read())
        seen = set()
        for entry in entries:
            if entry["script_on"]:
                continue
            base = _escape_for_name(entry["data"])
            if entry["fragment"] is not None:
                base += " (innerHTML in %s)" % entry["fragment"]
            subtest = base + (": " + _escape_for_name(entry["description"]) if entry["description"] else "")
            if subtest in seen:
                continue
            seen.add(subtest)
            case = {"id": "%s | %s" % (path, subtest), "area": "HTML parsing", "input": entry["data"],
                    "expected": "#document\n" + entry["document"]}
            if entry["fragment"] is not None:
                case.update(kind="fragment", context=entry["fragment"])
            else:
                case["kind"] = "tree"
            cases.append(case)
    return cases


def qsa_cases(wpt):
    """The Selectors API cases of dom/nodes/ParentNode-querySelector-All.html, from dom/nodes/selectors.js.

    One case per selector and scope checks both querySelectorAll and querySelector (WPT counts them as two subtests).
    The order is the test's: invalid selectors in every scope, then valid ones in the document, detached and fragment
    scopes, then in the in-document element (after the test appends a marked copy of it to the body)."""
    src = open(os.path.join(wpt, "dom/nodes/selectors.js"), encoding="utf-8").read()
    constants = {"TEST_QSA": 0x01, "TEST_FIND": 0x04, "TEST_MATCH": 0x10}
    invalid = assignment_value(src, "invalidSelectors", constants)
    valid = assignment_value(src, "validSelectors", constants)
    cases = []
    scopes = [("document", "Document"), ("detached", "Detached Element"), ("fragment", "Fragment"),
              ("element", "In-document Element")]
    for scope, label in scopes + [("empty", "Empty Element")]:
        for s in invalid:
            cases.append({"id": "%s | %s: %s: %s" % (QSA_TEST, label, s["name"], s["selector"]), "area": "DOM",
                          "kind": "qsa-invalid", "page": QSA_CONTENT, "scope": scope, "selector": s["selector"]})
    for scope, label in scopes:
        for s in valid:
            exclude = s.get("exclude") or []
            if scope in exclude or "html" in exclude or not (int(s.get("testType", 0)) & constants["TEST_QSA"]):
                continue
            cases.append({"id": "%s | %s: %s: %s" % (QSA_TEST, label, s["name"], s["selector"]), "area": "DOM",
                          "kind": "qsa", "page": QSA_CONTENT, "scope": scope, "selector": s["selector"],
                          "expect": s["expect"]})
    return _unique(cases)


def _strings(value):
    """A helper's expected value: a string, or an array of permitted strings."""
    if isinstance(value, str):
        return [value]
    if isinstance(value, list) and value and all(isinstance(v, str) for v in value):
        return value
    raise NotLiteral("expected value")


def _dashed(prop):
    """element.style[prop] accepts camelCase names; setProperty wants the dashed form."""
    if prop == "cssFloat":
        return "float"
    if prop.startswith("--") or "-" in prop or prop.lower() == prop:
        return prop
    dashed = re.sub(r"[A-Z]", lambda m: "-" + m.group(0).lower(), prop)
    return "-" + dashed if dashed.startswith(("webkit-", "moz-")) else dashed


# A call with one literal argument; a font list with escapes or quotes in it is left alone.
FONTS_LOAD = re.compile(r"""\bdocument\.fonts\.load\(\s*["']([^"'\\]*)["']\s*\)""")
HELPER_CALL = re.compile(r"\b(test_valid_value|test_invalid_value|test_computed_value|test_valid_selector|"
                         r"test_invalid_selector|test_valid_forgiving_selector)\s*\(")


def strip_js_comments(text):
    """The script with its // and /* */ comments blanked out, so a call that is commented out is not read as a test.

    A browser never runs those calls (the specifications comment out the values that no browser supports yet), so they
    are not subtests and cannot pass. Comment characters inside a string or template literal are kept. The comment is
    replaced by spaces, newlines kept, so every other offset and line is unchanged. A page's markup is not JavaScript,
    but its apostrophes cannot start a string that outlasts its line (a quote that is not closed on its line ends there),
    so the scan cannot run away over the rest of the file."""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if c == "/" and text.startswith("//", i):
            end = text.find("\n", i)
            end = n if end < 0 else end
            out.append(" " * (end - i))
            i = end
        elif c == "/" and text.startswith("/*", i):
            end = text.find("*/", i + 2)
            end = n if end < 0 else end + 2
            out.append(re.sub(r"[^\n]", " ", text[i:end]))
            i = end
        elif c in "'\"`":
            j = i + 1
            while j < n and text[j] != c:
                if text[j] == "\\":
                    j += 1
                elif text[j] == "\n" and c != "`":
                    break  # an unterminated quote: markup text, not a string
                j += 1
            out.append(text[i:j + 1])
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def _loaded_fonts(text):
    """The fonts a test page loads with a literal document.fonts.load("...") call, in the order of the calls."""
    return [json.loads('"%s"' % font) for font in FONTS_LOAD.findall(text)]


def _helper_cases(path, text, area_for):
    """Cases for each call of a parsing or computed-value helper with literal arguments in the test file at path."""
    cases, skipped = [], 0
    text = strip_js_comments(text)
    fonts = _loaded_fonts(text)
    for m in HELPER_CALL.finditer(text):
        # The definitions of the helpers themselves (a test file may define its own) are not calls.
        if re.search(r"function\s*$", text[max(0, m.start() - 20):m.start()]):
            continue
        helper = m.group(1)
        try:
            args = call_arguments(text, m.end() - 1)
            case = _helper_case(path, helper, args)
        except (NotLiteral, IndexError, KeyError, ValueError):
            skipped += 1
            continue
        if case is None:
            skipped += 1
            continue
        case["area"] = area_for(case["kind"])
        if fonts:
            case["fonts"] = fonts
        cases.append(case)
    return cases, skipped


def _helper_case(path, helper, args):
    if any(a is NotLiteral for a in args):
        return None
    js = lambda value: json.dumps(value, ensure_ascii=False)
    if helper in ("test_valid_value", "test_invalid_value"):
        prop, value = args[0], args[1]
        if not isinstance(prop, str) or not isinstance(value, str):
            return None
        if helper == "test_invalid_value":
            return {"id": "%s | e.style['%s'] = %s should not set the property value" % (path, prop, js(value)),
                    "kind": "invalid", "page": path, "property": _dashed(prop), "value": value}
        if len(args) > 3:
            return None  # a comparison function, which only JavaScript can run
        expected = _strings(args[2]) if len(args) > 2 else []
        return {"id": "%s | e.style['%s'] = %s should set the property value" % (path, prop, js(value)),
                "kind": "valid", "page": path, "property": _dashed(prop), "value": value, "expected": expected}
    if helper == "test_computed_value":
        prop, specified = args[0], args[1]
        if not isinstance(prop, str) or not isinstance(specified, str) or len(args) > 4:
            return None
        expected = _strings(args[2]) if len(args) > 2 and args[2] not in (None, "") else []
        extra = args[3] if len(args) > 3 else None
        if extra is not None and not isinstance(extra, str):
            return None
        return {"id": "%s | Property %s value '%s'%s" % (path, prop, specified, " " + extra if extra else ""),
                "kind": "computed", "page": path, "property": _dashed(prop), "specified": specified, "expected": expected}
    selector = args[0]
    if not isinstance(selector, str):
        return None
    if helper == "test_invalid_selector":
        return {"id": "%s | %s should be an invalid selector" % (path, js(selector)), "kind": "selector-invalid",
                "page": path, "selector": selector}
    if len(args) > 2:
        return None  # options other than the forgiving flag
    expected = _strings(args[1]) if len(args) > 1 and args[1] is not None else []
    return {"id": "%s | %s should be a valid selector" % (path, js(selector)), "kind": "selector-valid", "page": path,
            "selector": selector, "expected": expected, "forgiving": helper == "test_valid_forgiving_selector"}


def css_helper_cases(wpt):
    """Cases from the CSS parsing helpers: returns (cases, number of helper calls left out as not literal)."""
    cases, skipped = [], 0

    def files(directory):
        full = os.path.join(wpt, directory)
        if not os.path.isdir(full):
            return []
        return sorted(os.path.join(directory, f) for f in os.listdir(full) if f.endswith((".html", ".htm", ".svg")))

    property_area = lambda kind: "Cascade and computed style" if kind == "computed" else "CSSOM"
    animation_area = lambda kind: ANIMATIONS_AREA
    directories = [("css/%s/parsing" % module, animation_area if module in ANIMATION_MODULES else property_area)
                   for module in CSS_PARSING_MODULES]
    directories += [(directory, lambda kind: SVG_AREA) for directory in SVG_PARSING_DIRS]
    for directory, area_for in directories:
        for path in files(directory):
            text = open(os.path.join(wpt, path), encoding="utf-8", errors="replace").read()
            if "/css/support/parsing-testcommon.js" not in text and "/css/support/computed-testcommon.js" not in text:
                continue
            found, left = _helper_cases(path, text, area_for)
            cases += [c for c in found if c["kind"] in ("valid", "invalid", "computed")]
            skipped += left
    for path in files(SELECTORS_PARSING_DIR):
        text = open(os.path.join(wpt, path), encoding="utf-8", errors="replace").read()
        if "/css/support/parsing-testcommon.js" not in text:
            continue
        found, left = _helper_cases(path, text, lambda kind: "Selectors")
        cases += [c for c in found if c["kind"].startswith("selector")]
        skipped += left
    return _unique(cases), skipped


def _unique(cases):
    """WPT names a repeated subtest once; so does this list (the first one is kept)."""
    seen, out = set(), []
    for case in cases:
        # Ids are one line of a tab-separated file.
        case["id"] = case["id"].replace("\t", "\\t").replace("\n", "\\n").replace("\r", "\\r")
        if case["id"] not in seen:
            seen.add(case["id"])
            out.append(case)
    return out


def all_cases(wpt):
    """Every case, in the order margen_wpt should run them, and the count of helper calls and tests left out."""
    css, skipped = css_helper_cases(wpt)
    animations, left_out = animation_types_cases(wpt)
    pages, left_out_pages = page_script_cases(wpt)
    return (_unique(html5lib_cases(wpt)) + qsa_cases(wpt) + css + _unique(animations) + _unique(pages),
            skipped + left_out + left_out_pages)


def _selftest():
    """Checks strip_js_comments and the reading of helper calls on a made-up test page (python3 wpt_cases.py --selftest)."""
    page = '\n'.join([
        '<script>',
        'test_valid_value("float", "left");',
        '// The following are not yet supported by browsers:',
        '// test_valid_value("float", "start");',
        '/* test_valid_value("float", "end");',
        '   test_valid_value("float", "top"); */',
        '// Tests basic parsing of the color function',
        'test_valid_value("float", "right"); // test_valid_value("float", "bottom");',
        'test_valid_value("content", "\'//\' attr(a)");',
        "test_valid_value('content', '\"/* not a comment */\"');",
        '</script>',
    ])
    cases, skipped = _helper_cases("t.html", page, lambda kind: "CSSOM")
    got = [(c["property"], c["value"]) for c in cases]
    want = [("float", "left"), ("float", "right"), ("content", "'//' attr(a)"), ("content", '"/* not a comment */"')]
    assert got == want and skipped == 0, "read %r (%d left out), expected %r" % (got, skipped, want)
    page = """<script>
      // await document.fonts.load("10px commented-out");
      await document.fonts.load("20px a-font");
      test_computed_value("float", "left");
    </script>"""
    cases, _ = _helper_cases("t.html", page, lambda kind: "CSSOM")
    assert [c["fonts"] for c in cases] == [["20px a-font"]], repr(cases)
    text = "a // b\n/* c\nd */ e 'f // g' \"h /* i */\"\n"
    stripped = strip_js_comments(text)
    assert len(stripped) == len(text) and stripped.count("\n") == text.count("\n"), "offsets and lines must be kept"
    assert stripped == "a     \n    \n     e 'f // g' \"h /* i */\"\n", repr(stripped)
    print("wpt_cases selftest: ok")


if __name__ == "__main__":
    import sys
    if sys.argv[1:] != ["--selftest"]:
        sys.exit("usage: wpt_cases.py --selftest")
    _selftest()
