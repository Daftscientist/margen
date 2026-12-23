# Colours: rec2020 with gamma 2.4, and Lab colours as light as white

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-gfx-colour-conversions`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 18 (18 WPT reftests); the list is [tests/gfx-colour-conversions.txt](tests/gfx-colour-conversions.txt) |
| First goal (stage) | paint |
| Crates | `gfxtypes` |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |
| Result | Done. 18 of 18 pass with the package's changes outside its paths, 0 without them. |

### Cause

CSS Color 4 changed the transfer function of `rec2020` to a plain gamma of 2.4, and a Lab, LCH, Oklab or Oklch colour with a lightness of 100% or more is white, whatever its hue.

### Brief

Both are small changes in header files, and part of `gap-paint.needs-outside.patch`. `oklab-l-almost-1` and the tests like it ask for the same colour just below 100%, so the comparison has room for rounding.

### Done when

- every test of [tests/gfx-colour-conversions.txt](tests/gfx-colour-conversions.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/internal/gfxtypes/native/Source/WebCore/platform/graphics/`
