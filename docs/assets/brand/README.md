# Margen — Brand pack

The mark represents a nested layout boundary: the space between its two arches is the margin; the clipped inner corner gives the geometry its own signature. This is a vector interpretation of the approved concept.

## Identity
- Display name: **margen** (lowercase in the wordmark; Margen in running text).
- Tagline: **HTML & CSS, without the browser.**
- Descriptor: A native, modular layout engine.
- Typeface: Poppins Bold for headlines and the outlined wordmark; Inter Regular for body copy.
- Acid green `#B6DE39` on charcoal `#181B17`.
- Warm ivory `#F4F1E7` for text on charcoal; moss green `#536F0A` for a visible mark on white or ivory.
- Use the monochrome variants when one-color artwork is needed.

## Assets
| Directory | Contents |
|---|---|
| logos | Transparent SVG and PNG symbols and lockups, dark/light and monochrome |
| github | 1280 × 640 social preview plus transparent theme-aware README header |
| social | Square avatar, 1500 × 500 wide banner, square social share graphic |
| favicons | SVG, ICO and PNG sizes 16, 32, 48, 180, 192 and 512 px |
| brand | Visual overview and CSS/JSON color tokens |
| fonts | Unmodified, OFL-licensed Poppins and Inter font files |

The SVGs are self-contained; wordmark text has been converted to outlines.

## Clear space and sizing
Leave at least one outer-stroke width (15% of the symbol width) around the symbol or lockup. Keep the aspect ratio intact. Prefer the standalone symbol below 120 px display width; test at 16 px as a favicon. Never stretch it, rotate it, add shadows, apply gradients or redraw its cutout. On light backgrounds, use the moss or charcoal variant rather than acid green on white.

## GitHub
Upload `github/margen-github-social.png` as the repository social preview. For the README, copy the two SVGs into the repository's `assets/` directory:

```html
<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/margen-readme-dark.svg">
    <img src="assets/margen-readme-light.svg" alt="Margen — HTML and CSS, without the browser" width="720">
  </picture>
</p>
```

The SVGs in `logos/` can also be used for a package website, documentation, stickers or presentations.

This is an original visual design, not a trademark clearance opinion.
