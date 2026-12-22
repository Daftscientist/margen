# cross-fade() images

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-cross-fade`. Rank 51 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 8 (8 WPT cases); the list is [tests/css-cross-fade.txt](tests/css-cross-fade.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `pixpaint` |
| Effort estimate | 2 days |
| Status | done (2026-12-22) |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The consumer read `cross-fade()` as `cross-fade( <image> , <image> , <number | percentage> )`, the grammar of the first draft that only `-webkit-cross-fade()` keeps. None of the seven valid cases is in it. The eighth case, `image-set(light-dark("light.png", "dark.png") 1x)`, was accepted because an image-set() option reads a bare string as a URL and `light-dark()` handed that permission on to its two images.

### What was done

1. `cross-fade( <cf-image># )` with `<cf-image> = <percentage [0,100]>? && [ <image> | <color> ]` is read by `consumeCrossFade`; the first-draft grammar stays in `consumeWebkitCrossFade`.
2. `CSSCrossfadeValue` keeps the entries (what the value serializes as) and derives the same blend as nested pairs with a progress, so `cssstyle` and the painter are unchanged. The weights follow CSS Images 4; the conversion and the three-argument form that the unprefixed function no longer reads are in [DECISIONS.md](../../DECISIONS.md#2026-12-22-cross-fade-and-alpha-follow-the-current-drafts-the-paint-model-keeps-two-images-gap-css-values). The computed value of a cross-fade of more than two images is a nested one, recorded in [STUBS.md](../../STUBS.md).
3. `light-dark()` strips the permission for bare strings before it reads its images.
4. Tests in `crates/cssparse/tests/parse.rs`: the valid and invalid forms, the prefixed form and the `image-set(light-dark(...))` cases.

Result in the engine job: all 8 cases pass, the five invalid cases that passed before still pass (web-platform-tests 14,433 to 14,466 of 16,146 with the 25 alpha() cases, +33 in all; LayoutTests unchanged at 926 of 1,108; no regression). The CSS Images reftests of `cross-fade()` (`css/css-images/cross-fade-*.html`) are not in the engine job's scope, so the painting of the nested pairs for the new forms was not run there.

### Done when

- every test of [tests/css-cross-fade.txt](tests/css-cross-fade.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Image.cpp`
- `crates/cssparse/native/Source/WebCore/css/CSSCrossfadeValue.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
