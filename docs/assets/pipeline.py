#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
"""Draw the README's pipeline graphic: the crates people use, step by step, in the brand colours.

    python3 docs/assets/pipeline.py      # writes docs/assets/pipeline-light.svg and pipeline-dark.svg

Only the user-facing crates in crates/ are drawn. The support and internal crates are not: they come in with these.
Colours are the brand pack's (docs/assets/brand/brand/colors.json). The text uses the brand fonts when the viewer has
them, and a close system sans otherwise (an SVG shown as an image cannot load fonts).
"""
from pathlib import Path
from xml.sax.saxutils import escape

HERE = Path(__file__).resolve().parent

THEMES = {
    "dark": {
        "card": "#181B17", "card_line": "#353C2D", "title": "#F4F1E7", "text": "#B5BBAA",
        "accent": "#B6DE39", "on_accent": "#181B17", "crate": "#B6DE39", "planned": "#6F7766",
        "rail": "#353C2D", "chip": "#20241E",
    },
    "light": {
        "card": "#F4F1E7", "card_line": "#E2DDCB", "title": "#181B17", "text": "#5C6152",
        "accent": "#536F0A", "on_accent": "#F4F1E7", "crate": "#536F0A", "planned": "#9A9E8F",
        "rail": "#D9D4C0", "chip": "#FBF9F3",
    },
}

HEAD = "Poppins, 'Segoe UI', Helvetica, Arial, sans-serif"
BODY = "Inter, 'Segoe UI', Helvetica, Arial, sans-serif"
MONO = "'JetBrains Mono', ui-monospace, SFMono-Regular, Menlo, Consolas, monospace"

# (title, what the step does, [(crate, what it gives, planned)])
STEPS = [
    ("Document", "HTML into a DOM", [
        ("htmlparse", "tokens", False), ("markdom", "a document", False),
        ("domtree", "the DOM", False), ("svgdom", "SVG elements", False)]),
    ("Style", "CSS into computed styles", [
        ("cssparse", "style sheets", False), ("cssstyle", "computed styles", False),
        ("animtimeline", "animations", False), ("stylecompose", "live restyling", True)]),
    ("Layout", "Styles into boxes", [
        ("rendertree", "the box tree", False), ("boxlayout", "positions and sizes", False)]),
    ("Paint", "Boxes into pixels", [
        ("paintcompose", "the page's drawing", True), ("paintlist", "a display list", False),
        ("pixpaint", "pixels", False)]),
]
EXTRAS = [("docshot", False), ("pagerun", True), ("axtree", True)]

W = 640
PAD = 20
CARD_X = 64
CARD_W = W - CARD_X - PAD
CHIP_H = 48
CHIP_GAP = 8
COLS = 2


def text(x, y, s, size, colour, family, weight=400, anchor="start", spacing=0):
    extra = f' letter-spacing="{spacing}"' if spacing else ""
    return (f'<text x="{x}" y="{y}" font-family="{family}" font-size="{size}" font-weight="{weight}" '
            f'fill="{colour}" text-anchor="{anchor}"{extra}>{escape(s)}</text>')


def chip(x, y, w, name, gives, planned, c):
    dash = ' stroke-dasharray="4 4"' if planned else ""
    colour = c["planned"] if planned else c["crate"]
    label = f"{gives} · planned" if planned else gives
    return "".join([
        f'<rect x="{x}" y="{y}" width="{w}" height="{CHIP_H}" rx="10" fill="{c["chip"]}" '
        f'stroke="{c["card_line"]}"{dash}/>',
        text(x + 14, y + 20, name, 15, colour, MONO, 600),
        text(x + 14, y + 37, label, 12.5, c["text"], BODY),
    ])


def build(theme):
    c = THEMES[theme]
    out = []
    y = PAD
    centres = []

    # Input.
    out.append(f'<rect x="{CARD_X}" y="{y}" width="{CARD_W}" height="44" rx="22" fill="none" stroke="{c["card_line"]}"/>')
    out.append(text(CARD_X + 22, y + 28, "HTML and CSS in", 16, c["title"], HEAD, 600))
    out.append(text(CARD_X + CARD_W - 22, y + 28, "from your program, any language", 13.5, c["text"], BODY, anchor="end"))
    centres.append(y + 22)
    y += 44 + 16

    for number, (title, what, crates) in enumerate(STEPS, 1):
        rows = (len(crates) + COLS - 1) // COLS
        h = 62 + rows * CHIP_H + (rows - 1) * CHIP_GAP + 18
        out.append(f'<rect x="{CARD_X}" y="{y}" width="{CARD_W}" height="{h}" rx="16" fill="{c["card"]}" stroke="{c["card_line"]}"/>')
        out.append(text(CARD_X + 22, y + 34, title, 21, c["title"], HEAD, 700))
        out.append(text(CARD_X + CARD_W - 22, y + 33, what, 14, c["text"], BODY, anchor="end"))
        chip_w = (CARD_W - 44 - CHIP_GAP * (COLS - 1)) / COLS
        for i, (name, gives, planned) in enumerate(crates):
            cx = CARD_X + 22 + (i % COLS) * (chip_w + CHIP_GAP)
            cy = y + 52 + (i // COLS) * (CHIP_H + CHIP_GAP)
            out.append(chip(round(cx, 1), cy, round(chip_w, 1), name, gives, planned, c))
        centres.append(("step", number, y + 30))
        y += h + 16

    # Output.
    out.append(f'<rect x="{CARD_X}" y="{y}" width="{CARD_W}" height="44" rx="22" fill="{c["accent"]}"/>')
    out.append(text(CARD_X + 22, y + 28, "Pixels out", 16, c["on_accent"], HEAD, 700))
    out.append(text(CARD_X + CARD_W - 22, y + 28, "or a display list for your own renderer", 13.5, c["on_accent"], BODY, anchor="end"))
    centres.append(y + 22)
    y += 44 + 18

    # Extras, quietly.
    extras = "   ".join(f"{n} (planned)" if p else n for n, p in EXTRAS)
    out.append(text(CARD_X + 22, y + 10, "Extras", 12.5, c["title"], HEAD, 600))
    out.append(text(CARD_X + 80, y + 10, extras, 12.5, c["text"], MONO))
    height = y + 10 + PAD

    # The rail on the left joining the steps, with numbered stops.
    first, last = centres[0], centres[-1]
    rail = [f'<line x1="32" y1="{first}" x2="32" y2="{last}" stroke="{c["rail"]}" stroke-width="2"/>']
    rail.append(f'<circle cx="32" cy="{first}" r="6" fill="{c["card"]}" stroke="{c["accent"]}" stroke-width="2"/>')
    for item in centres[1:-1]:
        _, number, cy = item
        rail.append(f'<circle cx="32" cy="{cy}" r="14" fill="{c["accent"]}"/>')
        rail.append(text(32, cy + 5, str(number), 13, c["on_accent"], HEAD, 700, anchor="middle"))
    rail.append(f'<circle cx="32" cy="{last}" r="6" fill="{c["accent"]}"/>')

    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {height}" width="{W}" height="{height}" role="img">'
            '<title>The Margen pipeline: HTML and CSS in, through document, style, layout and paint crates, to pixels '
            'or your own renderer</title>' + "".join(rail) + "".join(out) + "</svg>\n")


def main():
    for theme in THEMES:
        (HERE / f"pipeline-{theme}.svg").write_text(build(theme))
        print(f"wrote docs/assets/pipeline-{theme}.svg")


if __name__ == "__main__":
    main()
