#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Draw the README's pictures: the logo, the crate diagram and the social preview.

Each picture exists once here and is written out in a light and a dark variant,
so the two can never drift apart. Run it after changing a colour, a crate or a
crate's state, and commit the files it writes:

    python3 docs/assets/build.py            # writes the .svg files next to this script
    python3 docs/assets/build.py --png      # also renders social-preview.png (needs Chrome or Chromium)

The crate diagram is drawn from the CRATE_LAYERS table below. Keep that table in
step with the layer table in docs/ARCHITECTURE.md and the status table in the
README: the picture must never show a crate as further along than it is.

The output is deterministic: no dates, no random ids.
"""
import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent

# ---------------------------------------------------------------------------
# Colours
# ---------------------------------------------------------------------------

# The brand gradient runs from HTML's orange to CSS's purple.
BRAND = ("#ff8a3d", "#f0447c", "#7c3aed")

THEMES = {
    # "light" is the variant shown on a light page, so its ink is dark.
    "light": {
        "ink": "#1f2328",        # main text
        "muted": "#59636e",      # secondary text
        "chip": "#ffffff",       # fill of a crate chip
        "band_alpha": "0.10",    # how strongly a layer's colour tints its band
        "line": "#d1d9e0",       # neutral outlines
        "panel": "#f6f8fa",      # neutral panel fill
    },
    "dark": {
        "ink": "#f0f6fc",
        "muted": "#9198a1",
        "chip": "#0d1117",
        "band_alpha": "0.16",
        "line": "#3d444d",
        "panel": "#151b23",
    },
}

SANS = "-apple-system, BlinkMacSystemFont, 'Segoe UI', 'Noto Sans', Helvetica, Arial, sans-serif"
MONO = "ui-monospace, SFMono-Regular, 'SF Mono', Menlo, Consolas, 'Liberation Mono', monospace"

# ---------------------------------------------------------------------------
# The logo: a mark and the word "Margen", both drawn as strokes
# ---------------------------------------------------------------------------
#
# The mark is a rounded square (a box) holding an M, with a dashed inset line:
# the margin of the CSS box model, which is what "margen" means in Spanish.
# The wordmark is built from circles and straight stems with round ends, so it
# needs no font and looks the same on every machine.

MARK_SIZE = 96


def mark(gradient_id="brand"):
    """The mark, 96 by 96, with its top-left corner at the origin."""
    return f"""<defs>
    <linearGradient id="{gradient_id}" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="{BRAND[0]}"/>
      <stop offset="0.5" stop-color="{BRAND[1]}"/>
      <stop offset="1" stop-color="{BRAND[2]}"/>
    </linearGradient>
  </defs>
  <rect width="96" height="96" rx="24" fill="url(#{gradient_id})"/>
  <rect x="9" y="9" width="78" height="78" rx="16" fill="none" stroke="#ffffff" stroke-opacity="0.45" stroke-width="2" stroke-dasharray="5 5"/>
  <path d="M28 67V31l20 23 20-23v36" fill="none" stroke="#ffffff" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>"""


def wordmark(x, baseline):
    """Path data for "Margen" starting at x, and the x where it ends.

    All coordinates are stroke centre lines. Lower-case letters are built on a
    circle of radius R; the capital is CAP tall.
    """
    R = 19           # radius of the round letters (centre line)
    CAP = 56         # height of the capital M (centre line)
    GAP = 15         # space between the centre lines of neighbouring letters
    top = baseline - 2 * R
    mid = baseline - R
    d = []

    # M: two stems and a valley that stops short of the baseline.
    width = 50
    d.append(f"M{x} {baseline}V{baseline - CAP}l{width / 2} {CAP * 0.6:g} {width / 2} {-CAP * 0.6:g}V{baseline}")
    x += width + GAP + 3

    # a: a full circle with a stem on its right.
    d.append(circle(x + R, mid, R))
    d.append(f"M{x + 2 * R} {top}V{baseline}")
    x += 2 * R + GAP + 4

    # r: a stem and a short shoulder.
    d.append(f"M{x} {top}V{baseline}")
    d.append(f"M{x} {mid + 1}a{R} {R} 0 0 1 {R} {-R - 1}")
    x += R + GAP - 3

    # g: a circle, and a stem that drops below the baseline and hooks left.
    d.append(circle(x + R, mid, R))
    d.append(f"M{x + 2 * R} {top}V{baseline + 5}a{R} {R} 0 0 1 {-R} {R}h-9")
    x += 2 * R + GAP + 4

    # e: a circle open at the lower right, with a bar across the middle.
    open_x, open_y = R * 0.74, R * 0.67   # where the stroke stops, about 42 degrees below the bar
    d.append(f"M{x + 2 * R} {mid}a{R} {R} 0 1 0 {open_x - R:g} {open_y:g}")
    d.append(f"M{x} {mid}H{x + 2 * R}")
    x += 2 * R + GAP + 4

    # n: a stem and an arch.
    d.append(f"M{x} {top}V{baseline}")
    d.append(f"M{x} {mid}a{R} {R} 0 0 1 {2 * R} 0V{baseline}")
    x += 2 * R
    return "".join(d), x


def circle(cx, cy, r):
    return f"M{cx - r} {cy}a{r} {r} 0 1 0 {2 * r} 0a{r} {r} 0 1 0 {-2 * r} 0"


WORD_STROKE = 11


def logo(theme):
    """The mark with the wordmark to its right."""
    colours = THEMES[theme]
    pad = 8
    baseline = pad + 74
    letters, end = wordmark(pad + MARK_SIZE + 28, baseline)
    width = end + WORD_STROKE / 2 + pad
    height = MARK_SIZE + 2 * pad + 14        # room for the tail of the g
    return f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width:g} {height}" width="{width:g}" height="{height}" role="img" aria-labelledby="title">
  <title id="title">Margen</title>
  <g transform="translate({pad} {pad + 7})">
  {mark()}
  </g>
  <path d="{letters}" fill="none" stroke="{colours['ink']}" stroke-width="{WORD_STROKE}" stroke-linecap="round" stroke-linejoin="round"/>
</svg>
"""


def mark_only():
    return f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 96 96" width="96" height="96" role="img" aria-labelledby="title">
  <title id="title">Margen</title>
  {mark()}
</svg>
"""


# ---------------------------------------------------------------------------
# The crate diagram
# ---------------------------------------------------------------------------

BUILT, FIRST_PART, PLANNED = "built", "first part", "planned"

# Top to bottom, as drawn. A crate uses only crates in rows below its own.
# (layer name, what the layer is about, colour, [(crate, state), ...])
CRATE_LAYERS = [
    ("Extras", "live pages, snapshots", "#3b82f6",
     [("pagerun", PLANNED), ("axtree", PLANNED), ("docshot", FIRST_PART)]),
    ("Render", "boxes, layout, painting", "#6366f1",
     [("rendertree", FIRST_PART), ("boxlayout", FIRST_PART), ("stylecompose", PLANNED), ("paintcompose", PLANNED)]),
    ("Style", "cascade, animation", "#8b5cf6",
     [("cssstyle", FIRST_PART), ("animtimeline", FIRST_PART)]),
    ("Document", "the DOM", "#a855f7",
     [("domtree", BUILT), ("markdom", BUILT), ("svgdom", BUILT)]),
    ("Parsing", "CSS and HTML text", "#d946ef",
     [("cssparse", BUILT), ("htmlparse", BUILT)]),
    ("Graphics", "drawing, fonts, pixels", "#ec4899",
     [("paintlist", FIRST_PART), ("pixpaint", FIRST_PART), ("textshape", BUILT), ("imgcodec", BUILT), ("margen-skia", BUILT)]),
    ("Resources", "bytes you supply", "#f43f5e",
     [("resload", BUILT)]),
    ("Base", "strings, values, names", "#f97316",
     [("margen-wtf", BUILT), ("gfxtypes", BUILT), ("webdata", BUILT), ("webnames", BUILT)]),
]

LANGUAGES = ["Rust", "Python", "Node", "Go", "C#", "Swift"]

MONO_SIZE = 13
MONO_ADVANCE = 7.9      # width of one 13px monospace character, on the wide side


def status_dot(cx, cy, state, colour, chip_fill):
    """A small disc: full for built, half for first part, empty for planned."""
    r = 4.5
    ring = f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="{chip_fill}" stroke="{colour}" stroke-width="1.6"/>'
    if state == PLANNED:
        return ring
    if state == BUILT:
        return f'<circle cx="{cx}" cy="{cy}" r="{r + 0.8}" fill="{colour}"/>'
    half = f'<path d="M{cx} {cy - r}a{r} {r} 0 0 0 0 {2 * r}z" fill="{colour}"/>'
    return ring + half


def chip(x, y, name, state, colour, colours):
    """One crate: a rounded box with a status dot and the crate's name. Returns (svg, width)."""
    height = 30
    width = round(len(name) * MONO_ADVANCE + 40)
    dashed = ' stroke-dasharray="4 3"' if state == PLANNED else ""
    text_colour = colours["muted"] if state == PLANNED else colours["ink"]
    svg = (
        f'<rect x="{x}" y="{y}" width="{width}" height="{height}" rx="8" fill="{colours["chip"]}" '
        f'stroke="{colour}" stroke-width="1.5"{dashed}/>'
        + status_dot(x + 15, y + height / 2, state, colour, colours["chip"])
        + f'<text x="{x + 27}" y="{y + 19.5}" font-family="{MONO}" font-size="{MONO_SIZE}" fill="{text_colour}">{name}</text>'
    )
    return svg, width


def crate_stack(theme):
    colours = THEMES[theme]
    ink, muted, line = colours["ink"], colours["muted"], colours["line"]

    width = 980
    stack_x, stack_w = 0, 760
    side_x, side_w = 784, 196
    row_h, row_gap = 50, 8
    label_w = 158
    host_h = 44
    top = 6

    out = []
    y = top

    # Your program sits on top of everything: the crates have no window or network of their own.
    out.append(
        f'<rect x="{stack_x + 1}" y="{y + 1}" width="{width - 2}" height="{host_h - 2}" rx="12" fill="{colours["panel"]}" '
        f'stroke="{line}" stroke-width="1.5" stroke-dasharray="6 4"/>'
        f'<text x="{stack_x + 18}" y="{y + 27}" font-family="{SANS}" font-size="14" font-weight="600" fill="{ink}">Your program</text>'
        f'<text x="{stack_x + 132}" y="{y + 27}" font-family="{SANS}" font-size="13" fill="{muted}">'
        "owns the window, the event loop, input, the network and files, in any language</text>"
    )
    y += host_h + row_gap + 4
    stack_top = y

    for name, about, colour, crates in CRATE_LAYERS:
        out.append(
            f'<rect x="{stack_x}" y="{y}" width="{stack_w}" height="{row_h}" rx="12" fill="{colour}" fill-opacity="{colours["band_alpha"]}"/>'
            f'<rect x="{stack_x}" y="{y}" width="5" height="{row_h}" rx="2.5" fill="{colour}"/>'
            f'<text x="{stack_x + 18}" y="{y + 22}" font-family="{SANS}" font-size="14" font-weight="600" fill="{ink}">{name}</text>'
            f'<text x="{stack_x + 18}" y="{y + 38}" font-family="{SANS}" font-size="11" fill="{muted}">{about}</text>'
        )
        x = stack_x + label_w
        for crate, state in crates:
            svg, chip_w = chip(x, y + 10, crate, state, colour, colours)
            out.append(svg)
            x += chip_w + 8
        y += row_h + row_gap
    stack_bottom = y - row_gap

    # The side column: how the web APIs of the crates reach other languages.
    side_h = stack_bottom - stack_top
    cx = side_x + side_w / 2
    out.append(
        f'<rect x="{side_x + 1}" y="{stack_top + 1}" width="{side_w - 2}" height="{side_h - 2}" rx="12" fill="{colours["panel"]}" stroke="{line}" stroke-width="1.5"/>'
        f'<text x="{cx}" y="{stack_top + 28}" text-anchor="middle" font-family="{SANS}" font-size="14" font-weight="600" fill="{ink}">Web APIs, any language</text>'
        f'<text x="{cx}" y="{stack_top + 46}" text-anchor="middle" font-family="{SANS}" font-size="11" fill="{muted}">DOM, CSSOM, events, observers</text>'
    )

    def side_box(box_y, title, crate, state, caption):
        box_x, box_w, box_h = side_x + 16, side_w - 32, 76
        svg, chip_w = chip(0, 0, crate, state, BRAND[2], colours)
        return (
            f'<text x="{cx}" y="{box_y + 16}" text-anchor="middle" font-family="{SANS}" font-size="12" font-weight="600" fill="{ink}">{title}</text>'
            f'<g transform="translate({cx - chip_w / 2:g} {box_y + 26})">{svg}</g>'
            f'<text x="{cx}" y="{box_y + box_h - 2}" text-anchor="middle" font-family="{SANS}" font-size="11" fill="{muted}">{caption}</text>'
        ), box_y + box_h

    def arrow(from_y, to_y):
        return (
            f'<path d="M{cx} {from_y}V{to_y - 5}" stroke="{muted}" stroke-width="1.5" fill="none"/>'
            f'<path d="M{cx - 4.5} {to_y - 7}L{cx} {to_y - 1}L{cx + 4.5} {to_y - 7}" stroke="{muted}" stroke-width="1.5" fill="none" stroke-linecap="round" stroke-linejoin="round"/>'
        )

    cursor = stack_top + 64
    out.append(
        f'<text x="{cx}" y="{cursor + 14}" text-anchor="middle" font-family="{MONO}" font-size="13" fill="{ink}">WebIDL</text>'
        f'<text x="{cx}" y="{cursor + 31}" text-anchor="middle" font-family="{SANS}" font-size="11" fill="{muted}">the files that define them</text>'
    )
    cursor += 40
    out.append(arrow(cursor, cursor + 20))
    cursor += 26
    svg, cursor = side_box(cursor, "Generator", "margen-bindgen", BUILT, "writes the C ABI and wrappers")
    out.append(svg)
    cursor += 8
    out.append(arrow(cursor, cursor + 20))
    cursor += 26
    svg, cursor = side_box(cursor, "C ABI runtime", "margen-abi", BUILT, "handles, strings, callbacks")
    out.append(svg)
    cursor += 8
    out.append(arrow(cursor, cursor + 20))
    cursor += 30

    # The languages, as a grid of small pills, three to a row.
    columns, pill_w, pill_h, pill_gap = 3, 52, 26, 6
    grid_x = cx - (columns * pill_w + (columns - 1) * pill_gap) / 2
    for index, language in enumerate(LANGUAGES):
        px = grid_x + (index % columns) * (pill_w + pill_gap)
        py = cursor + (index // columns) * (pill_h + pill_gap)
        out.append(
            f'<rect x="{px:g}" y="{py}" width="{pill_w}" height="{pill_h}" rx="13" fill="{colours["chip"]}" stroke="{line}" stroke-width="1.5"/>'
            f'<text x="{px + pill_w / 2:g}" y="{py + 17.5}" text-anchor="middle" font-family="{SANS}" font-size="12" fill="{ink}">{language}</text>'
        )
    # Say plainly how far this path is: the packages exist, but nothing joins them to the engine crates yet.
    rows = -(-len(LANGUAGES) // columns)
    note_y = cursor + rows * (pill_h + pill_gap) + 14
    out.append(
        f'<text x="{cx}" y="{note_y}" text-anchor="middle" font-family="{SANS}" font-size="11" fill="{muted}">'
        "tested on a test double so far</text>"
    )

    # The legend.
    y = stack_bottom + 28
    legend = ((BUILT, "builds and passes its tests", 18), (FIRST_PART, "first part works, more to come", 214), (PLANNED, "planned", 428))
    for state, text, legend_x in legend:
        out.append(status_dot(stack_x + legend_x, y - 4.5, state, muted, "none"))
        out.append(f'<text x="{stack_x + legend_x + 12}" y="{y}" font-family="{SANS}" font-size="12" fill="{muted}">{text}</text>')
    out.append(
        f'<text x="{width - 4}" y="{y}" text-anchor="end" font-family="{SANS}" font-size="12" fill="{muted}">'
        "A crate uses only crates in the rows below it.</text>"
    )
    height = y + 12

    body = "\n  ".join(out)
    return f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" width="{width}" height="{height}" role="img" aria-labelledby="title desc">
  <title id="title">The Margen crates, as a stack of layers</title>
  <desc id="desc">From the bottom up: Base (margen-wtf, gfxtypes, webdata, webnames), Resources (resload), Graphics (paintlist, pixpaint, textshape, imgcodec, margen-skia), Parsing (cssparse, htmlparse), Document (domtree, markdom, svgdom), Style (cssstyle, animtimeline), Render (rendertree, boxlayout, and the planned stylecompose and paintcompose) and Extras (docshot, and the planned pagerun and axtree). Your program sits on top. On the side, margen-bindgen turns WebIDL into a C ABI that margen-abi supports at run time, for Rust, Python, Node, Go, C# and Swift; that path has been tested on a test double so far, not on the engine crates.</desc>
  {body}
</svg>
"""


# ---------------------------------------------------------------------------
# The social preview (the card shown when the repository is linked somewhere)
# ---------------------------------------------------------------------------

def social_preview():
    """A 1280 by 640 card: the dark logo, the headline and the pitch."""
    letters, end = wordmark(MARK_SIZE + 28, 74)
    logo_w = end + WORD_STROKE / 2
    scale = 1.7
    logo_x = (1280 - logo_w * scale) / 2
    ink = THEMES["dark"]["ink"]
    return f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1280 640" width="1280" height="640">
  <defs>
    <radialGradient id="glow" cx="0.5" cy="0" r="0.9">
      <stop offset="0" stop-color="#2a1747"/>
      <stop offset="1" stop-color="#0d1117"/>
    </radialGradient>
    <linearGradient id="rule" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0" stop-color="{BRAND[0]}"/>
      <stop offset="0.5" stop-color="{BRAND[1]}"/>
      <stop offset="1" stop-color="{BRAND[2]}"/>
    </linearGradient>
  </defs>
  <rect width="1280" height="640" fill="url(#glow)"/>
  <rect y="632" width="1280" height="8" fill="url(#rule)"/>
  <g transform="translate({logo_x:g} 96) scale({scale})">
    <g transform="translate(0 7)">
    {mark("brand")}
    </g>
    <path d="{letters}" fill="none" stroke="{ink}" stroke-width="{WORD_STROKE}" stroke-linecap="round" stroke-linejoin="round"/>
  </g>
  <text x="640" y="372" text-anchor="middle" font-family="{SANS}" font-size="46" font-weight="700" fill="{ink}">HTML and CSS as a native software primitive.</text>
  <text x="640" y="438" text-anchor="middle" font-family="{SANS}" font-size="40" font-weight="400" fill="#c9d1d9">Any language. Any renderer. No browser required.</text>
  <text x="640" y="540" text-anchor="middle" font-family="{SANS}" font-size="27" fill="{THEMES['dark']['muted']}">WebKit's HTML and CSS engine, split into Rust crates you link</text>
</svg>
"""


# ---------------------------------------------------------------------------

def render_png(svg_path, png_path, width, height):
    """Render an SVG to a PNG of exactly width by height with headless Chrome."""
    chrome = next((found for name in ("google-chrome", "chromium", "chromium-browser")
                   if (found := shutil.which(name))), None)
    if not chrome:
        sys.exit("build.py: --png needs google-chrome or chromium on PATH")
    with tempfile.TemporaryDirectory() as profile:
        page = Path(profile) / "page.html"
        page.write_text(
            "<!doctype html><style>html,body{margin:0;overflow:hidden}img{display:block}</style>"
            f'<img src="{svg_path.as_uri()}" width="{width}" height="{height}">', encoding="utf-8")
        subprocess.run(
            [chrome, "--headless", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
             f"--user-data-dir={profile}", f"--window-size={width},{height}",
             f"--screenshot={png_path}", page.as_uri()],
            check=True, capture_output=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--png", action="store_true", help="also render social-preview.png")
    args = parser.parse_args()

    files = {
        "logo-light.svg": logo("light"),
        "logo-dark.svg": logo("dark"),
        "mark.svg": mark_only(),
        "crate-stack-light.svg": crate_stack("light"),
        "crate-stack-dark.svg": crate_stack("dark"),
        "social-preview.svg": social_preview(),
    }
    for name, text in files.items():
        (HERE / name).write_text(text, encoding="utf-8")
        print(f"wrote docs/assets/{name}")
    if args.png:
        render_png(HERE / "social-preview.svg", HERE / "social-preview.png", 1280, 640)
        print("wrote docs/assets/social-preview.png")
    return 0


if __name__ == "__main__":
    sys.exit(main())
