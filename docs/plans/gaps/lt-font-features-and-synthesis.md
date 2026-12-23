# Kerning, feature properties, synthetic bold, font collections, SVG-in-OpenType

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-font-features-and-synthesis`. Rank 59 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 8 (8 LayoutTests); the list is [tests/lt-font-features-and-synthesis.txt](tests/lt-font-features-and-synthesis.txt) |
| First goal (stage) | paint |
| Crates | `textshape` |
| Effort estimate | 3 days |
| How sure the cause is | checked (every test rendered next to its reference, and the engine code read; see the result below) |

### Cause

Separate causes, one for each feature. The result below names them.

### Brief

1. Nothing to build in the engine. Two tests need the drawing or the fonts of macOS, one a canvas and a script.

### Result

Worked through on 2026-12-23 (package `gap-text-fonts-g`): `font-kerning` passes, and `ch-unit-synthetic-bold` and `postscript-bold` since the test fonts. Three more pass with the package's changes outside its paths.

| Test | Cause | State |
|---|---|---|
| `font-kerning` | Two texts that differed only in `font-kerning` shared the cached widths and glyphs of the one that was shaped first. The key of the cache has the kerning now. | Passes. |
| `font-collection`, `font-collection-2` | `url(file.ttc#Name)` names a face of a collection. Over HTTP the memory cache drops the fragment, and it was read from there, so the first face was always used. The request keeps the fragment now. | Pass with the changes outside the package. |
| `multiple-feature-properties` | Two causes. `text-rendering: optimizeSpeed` did not turn off the ligatures that `font-variant-ligatures` asks for; it does now. The test needs WebKit's font `FontWithFeatures`, which only the macOS test runner installs. | Passes with the changes outside the package, which add the font to our runner. |
| `otsvg-spacing` | A script draws the text into a canvas, and the reftest runner runs no scripts. In a page, glyphs that a font draws with SVG were blank: the engine had Skia's decoder for them and did not install it. It does now. | Fails. |
| `synthetic-bold-transformed` | The reference is how Core Graphics makes a bold: the glyph drawn twice, one pixel apart. Skia thickens the outline. Both look bold, and the pixels differ. | Fails. |
| `international/synthesized-italic-vertical` | The glyph is slanted along the vertical line now, as the test asks. It checks that a rectangle stays empty, 32 pixels from the corner, and that needs a font with lines as high as its size, and the right vertical origin ([group 160](lt-upright-vertical-origin.md)). | Fails. |

`font-style: oblique` with an angle was fixed with this group: a face with no slope of its own is slanted by the angle of the page, also a small or a negative one. Before, every angle from 14 degrees up gave 14 degrees, and the others gave none.

### Done when

- every test of [tests/lt-font-features-and-synthesis.txt](tests/lt-font-features-and-synthesis.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `fonts-determinism` owns part of the same paths; start after it merges or coordinate the paths
