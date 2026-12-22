# Relative colour syntax: the alpha() function

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-color-alpha-function`. Rank 26 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 25 (25 WPT cases); the list is [tests/css-color-alpha-function.txt](tests/css-color-alpha-function.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 2 days |
| Status | done (2026-12-22) |
| How sure the cause is | checked (the failure lines of all 25 cases and the engine code read) |

### Cause

Two causes, both in `cssparse`:

- **Computed values (20 cases).** alpha() was parsed and resolved as its own function, but the result was `origin.colorWithAlpha(alpha)`: for an origin kept as 8-bit sRGB (`red`, `rgb(...)`, `rebeccapurple`) the result was again 8-bit sRGB and serialized as `rgb()`/`rgba()`, with the alpha rounded to 1/255 (`0.501961` after a round trip through `rgb(from alpha(from red / 0.5) r g b / alpha)`), and `none` could not be stored (`alpha(from red / none)` became `rgba(255, 0, 0, 0)`). The `alpha` keyword also read a missing alpha as 0, so `alpha(from rgb(0 255 0 / none) / alpha)` lost the `none`. The five cases that already passed had an origin in a color space with floating point components.
- **Invalid forms (5 cases).** The parser accepted `alpha(from <color>)` with no `/ <alpha-value>` (it stored an empty alpha and the result was the origin), so `alpha(from red)`, `alpha(from rgba(255, 0, 0, 0.3))`, `alpha(from currentcolor)` and the two nested forms were valid.

### What was done

1. The parser requires `/ <alpha-value>` (`consumeRelativeAlphaColorFunction`).
2. `CSSRelativeAlphaColorResolver.cpp` replaces the alpha of the origin in the origin's own color space and components, widening 8-bit sRGB to floating point sRGB first, and sets the color() serialization flag. When the new alpha is exactly the `alpha` keyword the origin's alpha is handed on as it is, `none` included; inside an expression it reads as 0, as the channel keywords of the other relative colors do. The choice is in [DECISIONS.md](../../DECISIONS.md#2026-12-22-cross-fade-and-alpha-follow-the-current-drafts-the-paint-model-keeps-two-images-gap-css-values).
3. Tests in `crates/cssparse/tests/parse.rs` (`alpha_function_needs_an_origin_color_and_a_slash_and_an_alpha`).

Result in the engine job: all 25 cases pass (web-platform-tests 14,436 to 14,469 of 16,112 with the 8 cross-fade cases, +33 in all; LayoutTests unchanged at 926 of 1,108; no regression). `crates/cssstyle/.../StyleExtractorCustom.h` needed no change.

### Done when

- every test of [tests/css-color-alpha-function.txt](tests/css-color-alpha-function.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Color.cpp`
- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
