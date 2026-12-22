# font-synthesis: position and oblique-only

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-font-synthesis-position`. Rank 19 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 29 (29 WPT cases); the list is [tests/css-font-synthesis-position.txt](tests/css-font-synthesis-position.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `textshape` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The font-synthesis shorthand knows weight, style and small-caps but not position, font-synthesis-position does not exist, and font-synthesis-style does not take oblique-only.

### Brief

1. Add font-synthesis-position (auto | none), the oblique-only value, and the position keyword in the shorthand with the minimal serialization.
2. Synthesizing superscripts is a text-shaping feature: parsing and computed value first, record the rest in docs/STUBS.md.

### Done when

- every test of [tests/css-font-synthesis-position.txt](tests/css-font-synthesis-position.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Font.cpp`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths

### Result (`gap-css-c`, 2026-12-22)

The cause was right. 29 of 29 tests pass in the engine job.

- `font-synthesis-position` is a longhand of `font-synthesis`, stored in the computed style and not in the font description, because font selection does not depend on it.
- `font-synthesis-style: oblique-only` was already in WebKit behind `CSSFontSynthesisStyleObliqueOnlyEnabled`; the engine turns it on (`Engine.cpp`).
- Superscript and subscript glyphs are not synthesized, so `font-synthesis-position` changes no glyph ([STUBS.md](../../STUBS.md#css-values-of-part-c-kept-for-the-computed-value-2026-12-22)).
- The value types, their storage and their conversions are outside the package's paths; they came as the package's needs-outside patch.
