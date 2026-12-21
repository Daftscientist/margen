#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Draw the first Margen logo and its social preview card.

These pictures are from before the brand pack (docs/assets/brand). The README
no longer shows them: its header is the brand pack's lockup and its graphic is
drawn by docs/assets/pipeline.py. This script is kept so that the files it
wrote can still be rebuilt until they are removed:

    python3 docs/assets/build.py            # writes logo-light.svg, logo-dark.svg, mark.svg and social-preview.svg
    python3 docs/assets/build.py --png      # also renders social-preview.png (needs Chrome or Chromium)

The logo exists once here and is written out in a light and a dark variant, so
the two cannot drift apart. The output is deterministic: no dates, no random ids.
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

# The gradient of the first logo runs from HTML's orange to CSS's purple.
BRAND = ("#ff8a3d", "#f0447c", "#7c3aed")

THEMES = {
    # "light" is the variant shown on a light page, so its ink is dark.
    "light": {
        "ink": "#1f2328",        # main text
        "muted": "#59636e",      # secondary text
    },
    "dark": {
        "ink": "#f0f6fc",
        "muted": "#9198a1",
    },
}

SANS = "-apple-system, BlinkMacSystemFont, 'Segoe UI', 'Noto Sans', Helvetica, Arial, sans-serif"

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
