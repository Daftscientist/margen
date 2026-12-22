# overflow-clip-margin: negative lengths

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-overflow-clip-margin-negative`. Opened by the package `gap-css-a` (2026-12-22) with the tests of [settings-flags-off](settings-flags-off.md) that still fail.

| | |
|---|---|
| Tests in this group | 8 (8 WPT cases); the list is [tests/css-overflow-clip-margin-negative.txt](tests/css-overflow-clip-margin-negative.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `svgdom` |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

`overflow-clip-margin` is on since `gap-css-a`, and 40 of its 48 cases pass. The 8 that fail use a negative length (`-10px`, `calc(100px - 150px)`), which the tests accept and WebKit rejects: the parser takes `<length [0,inf]>` (`consumeOverflowClipMargin`), and the computed value stores a non-negative length (`Style::OverflowClipMargin::Length` is `Style::Length<CSS::NonnegativeUnzoomed, float>`).

Failure lines: `property not set` (specified value) and `CSS.supports is false for this value` (computed value).

### Brief

1. Check which draft the tests follow, then accept a negative length in `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Overflow.cpp` and store it in `crates/svgdom/native/Source/WebCore/style/values/overflow/StyleOverflowClipMargin.h`.
2. No renderer reads `overflow-clip-margin` yet (`docs/STUBS.md`); a negative margin has nothing to paint until the clip rectangle uses it.

### Done when

- every test of [tests/css-overflow-clip-margin-negative.txt](tests/css-overflow-clip-margin-negative.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv`
- `margen-build` of the touched crates is green; `scripts/check-doc-links.py` passes

### May edit

- the two files named in the brief, and `webkit/Source/WebCore/css/CSSProperties.json`

### Result (`gap-css-c`, 2026-12-22)

The cause was right. 8 of 8 tests pass in the engine job.

- The tests follow the current draft, whose grammar is `<visual-box> || <length>` without a lower limit. The parser and `Style::OverflowClipMargin::Length` accept negative lengths.
- No renderer reads the property yet ([STUBS.md](../../STUBS.md#css-feature-flags-2026-12-22)).
- The value types, their storage and their conversions are outside the package's paths; they came as the package's needs-outside patch.
