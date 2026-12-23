#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
"""Draw the README's "One test suite, five languages" graphic: a web-platform-tests page runs once in Bun on the
engine, and the calls it made are replayed through Python, Rust, C and C++.

    python3 docs/assets/replay.py        # writes replay-{light,dark}.svg and replay-narrow-{light,dark}.svg

Drawn like pipeline.py, with its colours and fonts: a wide layout, and a narrow one for a phone that the README picks
with a media query.
"""
from pathlib import Path
from xml.sax.saxutils import escape

HERE = Path(__file__).resolve().parent

THEMES = {
    "dark": {"ink": "#F4F1E7", "muted": "#8E9585", "accent": "#B6DE39", "line": "#353C2D"},
    "light": {"ink": "#181B17", "muted": "#7A7F70", "accent": "#536F0A", "line": "#DCD8C8"},
}
HEAD = "Poppins, 'Segoe UI', Helvetica, Arial, sans-serif"
BODY = "Inter, 'Segoe UI', Helvetica, Arial, sans-serif"
MONO = "'JetBrains Mono', ui-monospace, SFMono-Regular, Menlo, Consolas, monospace"

# (name, two lines of what happens there)
RUN = [
    ("WPT page", ("a testharness.js test,", "as written")),
    ("Bun", ("runs its scripts with", "Margen's window and document")),
    ("Engine", ("answers every call;", "each one goes in the trace")),
]
LANGUAGES = ["Python", "Rust", "C", "C++"]
REPLAY = ("the same calls through each language's own API:", "the same results, errors, callbacks and objects")
TITLE = ("One test suite, five languages: a web-platform-tests page runs once in Bun on the engine, and the trace of "
         "its calls is replayed through Python, Rust, C and C++, which must get the same results")

W = 680
COL = 226
TRACK_Y = 30
LANG_COL = 168


def t(x, y, s, size, fill, family, weight=400, anchor="start"):
    return (f'<text x="{x}" y="{y}" font-family="{family}" font-size="{size}" font-weight="{weight}" fill="{fill}" '
            f'text-anchor="{anchor}">{escape(s)}</text>')


def svg(width, height, body):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" width="{width}" height="{height}" '
            f'role="img"><title>{escape(TITLE)}</title>' + "".join(body) + "</svg>\n")


def arrow_right(c, x1, x2, y):
    return [f'<line x1="{x1}" y1="{y}" x2="{x2 - 10}" y2="{y}" stroke="{c["line"]}" stroke-width="2"/>',
            f'<path d="M{x2 - 10} {y - 5} L{x2} {y} L{x2 - 10} {y + 5} Z" fill="{c["line"]}"/>']


def arrow_down(c, x, y1, y2):
    return [f'<line x1="{x}" y1="{y1}" x2="{x}" y2="{y2 - 10}" stroke="{c["line"]}" stroke-width="2"/>',
            f'<path d="M{x - 5} {y2 - 10} L{x} {y2} L{x + 5} {y2 - 10} Z" fill="{c["line"]}"/>']


def build(theme):
    c = THEMES[theme]
    out = []
    xs = [8 + i * COL for i in range(len(RUN))]
    out += arrow_right(c, xs[0], xs[-1] - 9, TRACK_Y)
    for i, (name, lines) in enumerate(RUN):
        x = xs[i]
        out.append(f'<circle cx="{x}" cy="{TRACK_Y}" r="7" fill="{c["accent"]}"/>')
        out.append(t(x, 12, f"{i + 1:02d}", 13, c["muted"], MONO, 500))
        out.append(t(x, 76, name, 24, c["ink"], HEAD, 700))
        for j, line in enumerate(lines):
            out.append(t(x, 102 + j * 20, line, 14, c["muted"], BODY))
    # The trace leaves the engine and is replayed in each language.
    ex, top, bus = xs[-1], 140, 196
    out.append(f'<line x1="{ex}" y1="{top}" x2="{ex}" y2="{bus}" stroke="{c["line"]}" stroke-width="2"/>')
    out.append(t(ex + 14, 172, "the trace", 15, c["accent"], MONO, 500))
    lx = [8 + i * LANG_COL for i in range(len(LANGUAGES))]
    out.append(f'<line x1="{lx[0]}" y1="{bus}" x2="{max(ex, lx[-1])}" y2="{bus}" stroke="{c["line"]}" stroke-width="2"/>')
    for x, name in zip(lx, LANGUAGES):
        out += arrow_down(c, x, bus, bus + 30)
        out.append(f'<circle cx="{x}" cy="{bus + 44}" r="7" fill="{c["accent"]}"/>')
        out.append(t(x + 16, bus + 52, name, 22, c["ink"], HEAD, 700))
    y = bus + 92
    out.append(t(8, y, REPLAY[0], 14, c["muted"], BODY))
    out.append(t(8, y + 24, REPLAY[1], 17, c["accent"], HEAD, 600))
    return svg(W, y + 34, out)


def build_narrow(theme):
    """The same, top to bottom: the run down the left edge, then the four languages in two columns."""
    c = THEMES[theme]
    nw, track_x, text_x = 360, 14, 40
    out, dots = [], []
    y0 = 4
    for i, (name, lines) in enumerate(RUN):
        out.append(t(text_x, y0 + 11, f"{i + 1:02d}", 12, c["muted"], MONO, 500))
        out.append(t(text_x, y0 + 36, name, 22, c["ink"], HEAD, 700))
        dots.append(y0 + 29)
        for j, line in enumerate(lines):
            out.append(t(text_x, y0 + 60 + j * 19, line, 13.5, c["muted"], BODY))
        y0 += 60 + 19 + 30
    out.append(t(text_x, y0 + 8, "the trace", 14, c["accent"], MONO, 500))
    arrow_end = y0 + 22
    track = [f'<line x1="{track_x}" y1="{dots[0]}" x2="{track_x}" y2="{arrow_end - 10}" stroke="{c["line"]}" stroke-width="2"/>',
             f'<path d="M{track_x - 5} {arrow_end - 10} L{track_x} {arrow_end} L{track_x + 5} {arrow_end - 10} Z" fill="{c["line"]}"/>']
    track += [f'<circle cx="{track_x}" cy="{cy}" r="7" fill="{c["accent"]}"/>' for cy in dots]
    y = arrow_end + 30
    for i, name in enumerate(LANGUAGES):
        x = track_x if i % 2 == 0 else 190
        row = y + (i // 2) * 36
        out.append(f'<circle cx="{x}" cy="{row - 7}" r="7" fill="{c["accent"]}"/>')
        out.append(t(x + 16, row, name, 20, c["ink"], HEAD, 700))
    y += 2 * 36 + 6
    out.append(t(track_x, y, "the same calls through each language's API:", 13.5, c["muted"], BODY))
    out.append(t(track_x, y + 22, "the same results, errors, callbacks", 16, c["accent"], HEAD, 600))
    out.append(t(track_x, y + 42, "and objects", 16, c["accent"], HEAD, 600))
    return svg(nw, y + 52, track + out)


def main():
    for theme in THEMES:
        for name, draw in (("replay", build), ("replay-narrow", build_narrow)):
            (HERE / f"{name}-{theme}.svg").write_text(draw(theme))
            print(f"wrote docs/assets/{name}-{theme}.svg")


if __name__ == "__main__":
    main()
