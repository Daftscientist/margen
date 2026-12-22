# Values one WPT test requires and another forbids: cursor with gradients, opacity: auto

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-contradicting-value-tests`. Opened by the package `gap-css-c` (2026-12-22) with the tests of [css-value-additions-misc](css-value-additions-misc.md) that still fail.

| | |
|---|---|
| Tests in this group | 5 (5 WPT cases); the list is [tests/wpt-contradicting-value-tests.txt](tests/wpt-contradicting-value-tests.txt) |
| First goal (stage) | harness issue |
| Crates | none (the test lists) |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (the values were built and measured in an engine run) |

### Cause

The pinned WPT revision asks for both answers:

| Value | Required by | Forbidden by |
|---|---|---|
| `cursor` with a gradient | `css/css-ui/parsing/cursor-computed.html` (3 cases) | `css/css-ui/parsing/cursor-invalid.html` (5 cases, which pass): "The cursor property does not accept generated images" |
| `opacity: auto` | `css/css-color/parsing/opacity-auto-valid.tentative.html` and `opacity-auto-computed.tentative.html` (1 case each) | `css/css-color/parsing/opacity-invalid.html` (1 case, which passes) |

With both values accepted, the engine job passes the two `opacity: auto` cases and one of the three `cursor` cases, and fails the six cases on the right. The other two `cursor` cases cannot pass in any engine: their expected strings lack a closing parenthesis, and one expects `pointer` for `crosshair`.

The engine rejects the values. For `cursor` that is what the comment in `cursor-invalid.html` says about the property; for `opacity` the test that wants `auto` is marked tentative and the one that forbids it is not.

### Brief

1. When the WPT revision is moved, look at the four files again: if the contradiction is gone, follow the tests that remain. Accepting `opacity: auto` is one keyword in `CSSProperties.json` and a builder function that computes it; accepting gradients is one condition in `consumeCursor` (`CSSPropertyParserConsumer+UI.cpp`).
2. Until then the five cases stay in the totals as failing. Do not take them out of the run: they are valid test files, not a fault of the reader.

### Done when

- the five cases pass, or a newer WPT revision no longer has them
- no regression against `tests/wpt/baseline.tsv`

### May edit

- `tests/wpt/` (the pinned revision and the baseline), `webkit/Source/WebCore/css/CSSProperties.json`, `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+UI.cpp`
