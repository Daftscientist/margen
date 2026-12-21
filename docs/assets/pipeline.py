#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
"""Draw the README's pipeline graphic: four steps on one line, the crates of each, and what you get if you stop there.

    python3 docs/assets/pipeline.py      # writes docs/assets/pipeline-light.svg and pipeline-dark.svg

Only the user-facing crates in crates/ are drawn. Colours are the brand pack's (docs/assets/brand/brand/colors.json).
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


def main():
    for theme in THEMES:
        (HERE / f"pipeline-{theme}.svg").write_text(build(theme))
        print(f"wrote docs/assets/pipeline-{theme}.svg")


if __name__ == "__main__":
    main()
