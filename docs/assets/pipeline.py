#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
"""Draw the README's pipeline graphic: four steps, the crates of each, and what you get if you stop there.

    python3 docs/assets/pipeline.py      # writes pipeline-{light,dark}.svg and pipeline-narrow-{light,dark}.svg

There are two layouts of the same table. The wide one puts the four steps on one line. The narrow one stacks them in a
column for a phone, where the wide one would be scaled down until its text could not be read; the README picks one
with a media query. Only the user-facing crates in crates/ are drawn. Colours are the brand pack's (docs/assets/brand/brand/colors.json).
The text uses the brand fonts when the viewer has them, and a close system font otherwise (an SVG shown as an image
cannot load fonts).
"""
from pathlib import Path
from xml.sax.saxutils import escape

HERE = Path(__file__).resolve().parent

THEMES = {
    "dark": {"ink": "#F4F1E7", "muted": "#8E9585", "accent": "#B6DE39", "line": "#353C2D", "planned": "#5E6556"},
    "light": {"ink": "#181B17", "muted": "#7A7F70", "accent": "#536F0A", "line": "#DCD8C8", "planned": "#B3B6A8"},
}
HEAD = "Poppins, 'Segoe UI', Helvetica, Arial, sans-serif"
BODY = "Inter, 'Segoe UI', Helvetica, Arial, sans-serif"
MONO = "'JetBrains Mono', ui-monospace, SFMono-Regular, Menlo, Consolas, monospace"

# (step, [(crate, planned)], what you have if you stop here)
STEPS = [
    ("Document", [("htmlparse", False), ("markdom", False), ("domtree", False), ("svgdom", False)], "a DOM"),
    ("Style", [("cssparse", False), ("cssstyle", False), ("animtimeline", False)], "computed styles"),
    ("Layout", [("rendertree", False), ("boxlayout", False)], "boxes and lines"),
    ("Paint", [("boxpaint", False), ("paintlist", False), ("pixpaint", False)], "pixels"),
]

W, COL, LEFT = 680, 168, 0
TRACK_Y = 30

# The narrow layout: one column, 360 units wide. Every step is a block with the same inner layout.
NW = 360
N_TRACK_X = 14       # the vertical line through the dots
N_TEXT_X = 40        # where the text starts, to the right of the line
N_COLUMN_X = 190     # the second column of crate names
N_CRATE_PITCH = 24
N_BLOCK_GAP = 28


def t(x, y, s, size, fill, family, weight=400, anchor="start", spacing=0):
    ls = f' letter-spacing="{spacing}"' if spacing else ""
    return (f'<text x="{x}" y="{y}" font-family="{family}" font-size="{size}" font-weight="{weight}" fill="{fill}" '
            f'text-anchor="{anchor}"{ls}>{escape(s)}</text>')


def build(theme):
    c = THEMES[theme]
    out = []
    xs = [LEFT + i * COL + 8 for i in range(len(STEPS))]
    # The track: one line through every stop, ending in an arrow past the last.
    out.append(f'<line x1="{xs[0]}" y1="{TRACK_Y}" x2="{W - 14}" y2="{TRACK_Y}" stroke="{c["line"]}" stroke-width="2"/>')
    out.append(f'<path d="M{W - 14} {TRACK_Y - 5} L{W - 4} {TRACK_Y} L{W - 14} {TRACK_Y + 5} Z" fill="{c["line"]}"/>')
    rows = max(len(crates) for _, crates, _ in STEPS)
    for i, (step, crates, gives) in enumerate(STEPS):
        x = xs[i]
        out.append(f'<circle cx="{x}" cy="{TRACK_Y}" r="7" fill="{c["accent"]}"/>')
        out.append(t(x, 12, f"{i + 1:02d}", 13, c["muted"], MONO, 500))
        out.append(t(x, 76, step, 24, c["ink"], HEAD, 700))
        for j, (name, planned) in enumerate(crates):
            label = f"{name} · planned" if planned else name
            out.append(t(x, 108 + j * 27, label, 17, c["planned"] if planned else c["ink"], MONO, 400))
        y = 108 + rows * 27 + 12
        out.append(t(x, y, "stop here for", 13.5, c["muted"], BODY))
        out.append(t(x, y + 24, gives, 18, c["accent"], HEAD, 600))
    height = 108 + rows * 27 + 12 + 26 + 8
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {height}" width="{W}" height="{height}" role="img">'
            '<title>The Margen pipeline in four steps, document, style, layout and paint; stop at any step: a DOM, '
            'computed styles, boxes and lines, or pixels</title>' + "".join(out) + "</svg>\n")


def build_narrow(theme):
    """The steps stacked top to bottom, with the track running down the left edge and ending in an arrow."""
    c = THEMES[theme]
    out = []
    dots = []
    y0 = 4
    for i, (step, crates, gives) in enumerate(STEPS):
        out.append(t(N_TEXT_X, y0 + 11, f"{i + 1:02d}", 12, c["muted"], MONO, 500))
        out.append(t(N_TEXT_X, y0 + 36, step, 22, c["ink"], HEAD, 700))
        dots.append(y0 + 29)
        for j, (name, planned) in enumerate(crates):
            label = f"{name} · planned" if planned else name
            x = N_TEXT_X if j % 2 == 0 else N_COLUMN_X
            out.append(t(x, y0 + 64 + (j // 2) * N_CRATE_PITCH, label, 15, c["planned"] if planned else c["ink"], MONO, 400))
        y = y0 + 64 + ((len(crates) - 1) // 2) * N_CRATE_PITCH + 30
        out.append(f'<text x="{N_TEXT_X}" y="{y}" font-family="{BODY}" font-size="13.5" fill="{c["muted"]}">stop here for '
                   f'<tspan font-family="{HEAD}" font-size="17" font-weight="600" fill="{c["accent"]}" dx="4">{escape(gives)}</tspan></text>')
        y0 = y + N_BLOCK_GAP
    height = y0 - N_BLOCK_GAP + 14
    track = [f'<line x1="{N_TRACK_X}" y1="{dots[0]}" x2="{N_TRACK_X}" y2="{height - 12}" stroke="{c["line"]}" stroke-width="2"/>',
             f'<path d="M{N_TRACK_X - 5} {height - 12} L{N_TRACK_X} {height - 2} L{N_TRACK_X + 5} {height - 12} Z" fill="{c["line"]}"/>']
    track += [f'<circle cx="{N_TRACK_X}" cy="{cy}" r="7" fill="{c["accent"]}"/>' for cy in dots]
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {NW} {height}" width="{NW}" height="{height}" role="img">'
            '<title>The Margen pipeline in four steps, document, style, layout and paint; stop at any step: a DOM, '
            'computed styles, boxes and lines, or pixels</title>' + "".join(track + out) + "</svg>\n")


def main():
    for theme in THEMES:
        for name, draw in (("pipeline", build), ("pipeline-narrow", build_narrow)):
            (HERE / f"{name}-{theme}.svg").write_text(draw(theme))
            print(f"wrote docs/assets/{name}-{theme}.svg")


if __name__ == "__main__":
    main()
