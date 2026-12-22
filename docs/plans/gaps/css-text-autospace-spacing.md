# CSS Text 4: text-autospace values, text-spacing and text-autospace-size

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-text-autospace-spacing`. Rank 7 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 79 (79 WPT cases); the list is [tests/css-text-autospace-spacing.txt](tests/css-text-autospace-spacing.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

text-autospace has the older grammar (its comment in CSSProperties.json says the spec grammar is wider), so punctuation, insert and replace are rejected and the initial value serializes as no-autospace; the shorthand text-spacing and the property text-autospace-size do not exist.

### Brief

1. Update the text-autospace grammar and initial value to the current spec; add text-spacing (shorthand of text-autospace and text-spacing-trim) and text-autospace-size.
2. Parsing, computed value and serialization only; the layout of the new values is a later item, recorded in docs/STUBS.md.

Note: text-spacing-trim itself is in settings-flags-off; text-spacing needs that flag too.

### Done when

- every test of [tests/css-text-autospace-spacing.txt](tests/css-text-autospace-spacing.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `webkit/Source/WebCore/css/CSSValueKeywords.in`
- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths

### Earlier status (package `gap-css-a`, 2026-12-22): not built then

The cause is confirmed (failure lines: `CSS.supports is false for this value` for every value with `punctuation` or `replace`, `computed "no-autospace", expected "normal"` for the initial value, and `property not set` for `text-spacing` and `text-autospace-size`). The paths of this brief are not enough to build it, so `gap-css-a` left it for a package that holds these paths as well:

- `punctuation` and `replace` need two more options in `TextAutospace` (`crates/support/textshape/native/Source/WebCore/platform/text/TextSpacing.h`, with its text stream output), and the computed value type and its conversion (`crates/svgdom/native/Source/WebCore/style/values/text/StyleTextAutospace.h`, `crates/cssstyle/native/Source/WebCore/style/values/text/StyleTextAutospace.cpp`). The grammar in `CSSProperties.json` alone would make the new values invalid at computed-value time.
- `text-autospace-size` is a new inherited property: it needs a field in the computed style data (`crates/svgdom/native/Source/WebCore/style/computed/` and `crates/cssstyle/native/Source/WebCore/style/computed/data/`) and, to have an effect, a way into `TextAutospace::textAutospaceSize` in `textshape`, which today derives the size from the font.
- `text-spacing` needs its shorthand parser (`crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserCustom.h`) and its serialization (the shorthand serializer in `cssparse`, and `StyleExtractorCustom.h`), and the `text-spacing-trim` values `normal` and `trim-start` of [css-text-spacing-trim-values](css-text-spacing-trim-values.md).
- The initial value `normal` turns on spacing between ideographs and Latin letters or digits in every page. That is a layout change for any text that mixes them, so it must be measured against the reftests on its own, and recorded in `docs/DECISIONS.md` whichever way it goes.

Effort stays at about 2 days, plus the text-spacing-trim group it depends on.

### Result (`gap-text-spacing`, 2026-12-22)

The cause was right. 77 of 79 tests pass in the engine job; the other two are the initial values and moved to [css-text-spacing-initial-values](css-text-spacing-initial-values.md).

- `text-autospace` takes `punctuation`, `insert` and `replace` and writes its keywords in one order.
- `text-autospace-size` is a new inherited property, a factor of the font's ideographic advance (`0.125` unless set). Text shaping and inline layout read it.
- `text-spacing` is a shorthand of `text-spacing-trim` and `text-autospace`. It is written as the empty string when only one of the two is `auto`, which the shorthand cannot say.
- Text set upright with `text-combine-upright` gets no space from `text-autospace`.
- `punctuation` and `replace` are kept for the computed value: layout does not act on `punctuation`, and treats `replace` like `insert` ([STUBS.md](../../STUBS.md#css-feature-flags-2026-12-22)).
- The spacing of a font is in `fontvalues` (`TextSpacing.h`, `FontDescription.h`), what shaping does with it in `fontcore`, the value types in `svgdom` and the style builder in `cssstyle`.
