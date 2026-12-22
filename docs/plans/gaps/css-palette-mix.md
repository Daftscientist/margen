# font-palette: palette-mix()

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-palette-mix`. Rank 8 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 78 (78 WPT cases); the list is [tests/css-palette-mix.txt](tests/css-palette-mix.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `textshape` |
| Effort estimate | 2 days |
| Status | written (2026-12-22, `gap-css-d`), in the package's patch to files outside its paths (`gap-css-d.needs-outside.patch`); not run in the engine job yet |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

font-palette does not accept palette-mix(in &lt;color-space>, &lt;palette> &lt;percentage>?, &lt;palette> &lt;percentage>?), so every value with it is rejected, both when set and when asked for as a computed value.

One of the 78 cases is not like the others: `palette-mix(in oklab, light calc(sign(1rem - 1px) * 10%), dark calc(sign(1rem - 1px) * 40%))` also needs the percentages to be `calc()` values with `sign()` of a relative length, which resolve to `10%` and `40%` in the computed value. The case reader did not see it until the comment-removal fix (group 3) stopped a comment from hiding it.

### Brief

1. Add a palette-mix consumer (colour space, two or more palettes, percentages with the normalisation rules of the spec) and a FontPalette representation that keeps the mix.
2. Serialize the computed value as the tests expect (percentages resolved).
3. Mixing the actual colours of a COLR palette can follow; record it in docs/STUBS.md if it does.

### What was done

All of it is in the patch, because the keyword and the grammar are in `CSSValueKeywords.in` and `CSSProperties.json`:

1. `consumePaletteMixFunction` (`CSSPropertyParserConsumer+Font.cpp`) reads one or more palettes with optional percentages, an optional interpolation method, and nested functions up to 64 deep. The percentages are normalized as those of `color-mix()` are.
2. `WebCore::FontPalette` (it is in `crates/internal/fontvalues` now, not in `textshape`) has a `Mix` type that points to a shared `FontPaletteMix`: the interpolation method and the palettes with their percentages.
3. The computed value resolves every percentage, `calc()` included, and leaves them out when all are the default.

`StyleExtractorCustom.h` needs no change. Fonts are not painted with the mixed colours: a font with such a palette uses its default palette. The patch adds the row to docs/STUBS.md.

### Done when

- every test of [tests/css-palette-mix.txt](tests/css-palette-mix.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Font.cpp`
- `crates/support/textshape/native/Source/WebCore/platform/graphics/FontPalette.h`
- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
