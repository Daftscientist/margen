# text-spacing-trim: normal, space-first, trim-start and trim-both

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-text-spacing-trim-values`. Opened by the package `gap-css-a` (2026-12-22) with the tests of [settings-flags-off](settings-flags-off.md) that still fail.

| | |
|---|---|
| Tests in this group | 13 (13 WPT cases); the list is [tests/css-text-spacing-trim-values.txt](tests/css-text-spacing-trim-values.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `textshape` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

`text-spacing-trim` is on since `gap-css-a`, and its values `space-all`, `trim-all` and `auto` pass. The values `normal` (the initial value of the current draft), `space-first`, `trim-start` and `trim-both` are marked `"status": "unimplemented"` in `CSSProperties.json`, so the parser rejects them, and `TextSpacingTrim` (`crates/support/textshape/native/Source/WebCore/platform/text/TextSpacing.h`) has no value for them.

Failure lines: `property not set`, `CSS.supports is false for this value`, and for the animation cases `text-spacing-trim of the element is "space-all", expected "normal"`.

### Brief

1. Add the four values to `TextSpacingTrim::TrimType` and to the computed value conversion and serialization in `cssstyle`; keep what text shaping does for each value it does not handle yet as `space-all`, and record that in `docs/STUBS.md`.
2. Remove the `unimplemented` status of the four values in `webkit/Source/WebCore/css/CSSProperties.json`, and change the initial value to `normal` only if text shaping treats `normal` as the current draft says; otherwise record why not.
3. The shorthand `text-spacing` of [css-text-autospace-spacing](css-text-autospace-spacing.md) needs `normal` and `trim-start` from this group.

### Done when

- every test of [tests/css-text-spacing-trim-values.txt](tests/css-text-spacing-trim-values.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` and `docs/DECISIONS.md` are up to date; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`, the files named in the brief, and the generated tables in `crates/cssparse/native/generated/` by regenerating them

### Result (`gap-text-spacing`, 2026-12-22)

The cause was right. 13 of 13 tests pass in the engine job.

- `normal`, `space-first`, `trim-start` and `trim-both` are parsed, computed and animated. Text shaping treats them as `space-all` ([STUBS.md](../../STUBS.md#css-feature-flags-2026-12-22)).
- The initial value stays `space-all`, because shaping does not do what the draft says for `normal`: that is group [css-text-spacing-initial-values](css-text-spacing-initial-values.md).
- The value type is `TextSpacingTrim` in `crates/internal/fontvalues/native/Source/WebCore/platform/text/TextSpacing.h`; its conversion is in `svgdom` (`StyleTextSpacingTrim.h`).
