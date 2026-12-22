# line-clamp, max-lines, block-ellipsis and continue: the current draft

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-line-clamp-current-draft`. Opened by the package `gap-css-a` (2026-12-22) with the tests of [settings-flags-off](settings-flags-off.md) that still fail.

| | |
|---|---|
| Tests in this group | 38 (37 WPT cases, 1 LayoutTest); the list is [tests/css-line-clamp-current-draft.txt](tests/css-line-clamp-current-draft.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `svgdom` |
| Effort estimate | 2 days |
| How sure the cause is | checked (the flag was turned on in an engine run and the failures read) |

### Cause

The four properties are behind `CSSLineClampEnabled`, which the engine leaves off (see [settings-flags-off](settings-flags-off.md)). WebKit's longhands follow an older draft: `block-ellipsis: no-ellipsis | auto | <string>`, `continue: auto | discard` and `max-lines: none | <integer [1,inf]>`. The tests follow the current one, where the values are `no-ellipsis | ellipsis | <string>`, `normal | discard | collapse | -webkit-legacy` and `auto | <integer [1,inf]>` (with `auto` also allowed after the number), and where `line-clamp` takes `auto` and `-webkit-legacy`.

Measured with the flag on (engine job, 2026-12-22): 10 of the 37 WPT cases of this list and the LayoutTest pass, 27 cases still fail (the new values above), and three cases that pass today regress, because the old values `block-ellipsis: auto`, `continue: auto` and `max-lines: none` parse. The regressions are why the flag stays off. The LayoutTest `fast/block/css-line-clamp-simple.html` passing shows that the layout (`LineClampUpdater`) works.

Failure lines with the flag off: `property not set` (the property is unknown). With the flag on: `property not set` for the new values, and `the property was set` for the three old ones.

### Brief

1. Change the grammars in `webkit/Source/WebCore/css/CSSProperties.json` and the parser of the shorthand (`consumeLineClampShorthand`) to the current draft.
2. Change the computed value types to match: `OverflowContinue` (`crates/cssparse/native/Source/WebCore/style/values/RenderStyleConstants.h`, with its callers in `LineClampUpdater.h`), `Style::BlockEllipsis` and `Style::MaximumLines` (`crates/svgdom/native/Source/WebCore/style/values/overflow/`), and their conversions in `cssstyle`.
3. Turn `CSSLineClampEnabled` on in `webkit/Source/Margen/Engine.cpp` (`enableCompleteCSSFeatures`), and remove the line of `docs/STUBS.md` that says it is off.

### Done when

- every test of [tests/css-line-clamp-current-draft.txt](tests/css-line-clamp-current-draft.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` and `docs/DECISIONS.md` are up to date; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`, `webkit/Source/WebCore/css/CSSValueKeywords.in`, `webkit/Source/Margen/Engine.cpp`
- the files named in the brief, and the generated tables in `crates/cssparse/native/generated/` by regenerating them

### Result (`gap-css-c`, 2026-12-22)

The cause was right. 38 of 38 tests pass in the engine job, the LayoutTest included, and the three cases that regressed with the flag on still pass.

- `block-ellipsis` is `no-ellipsis | ellipsis | <string>`, `max-lines` is `auto || <integer [1,inf]>`, `continue` is `normal | discard | collapse | -webkit-legacy`, and `line-clamp` takes `auto` and `-webkit-legacy`.
- `line-clamp` serializes to the empty string when the longhands hold a combination it cannot write.
- `CSSLineClampEnabled` is on in `Engine.cpp`.
- Layout clamps after a number of lines only; `auto`, `collapse` and `-webkit-legacy` are kept for the computed value ([STUBS.md](../../STUBS.md#css-values-of-part-c-kept-for-the-computed-value-2026-12-22)).
- The value types, their storage and their conversions are outside the package's paths; they came as the package's needs-outside patch.
