# Sticky positioning tests that scroll from a script

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-position-sticky-scripted-scroll`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 9 (9 WPT reftests); the list is [tests/css-position-sticky-scripted-scroll.txt](tests/css-position-sticky-scripted-scroll.txt) |
| First goal (stage) | harness issue |
| Crates | none (the test runner or the test lists) |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

The pages set `scrollTop` or `scrollLeft` in an `onload` handler. The engine runs no scripts, so the page stays at the start. The layout at the start is right, and the sticky tests that do not scroll pass. This is the same cause as [group 78](wpt-ref-needs-script.md).

### Brief

1. Read the handler of each test, and list the tests in `tests/reftests/needs-script.tsv` with what the handler does, as for group 78. They then leave the totals; they are not passes.

### Done when

- every test of [tests/css-position-sticky-scripted-scroll.txt](tests/css-position-sticky-scripted-scroll.txt) is out of the totals with its reason in `docs/STUBS.md`, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `tests/reftests/needs-script.tsv`, `tests/reftests/excluded.tsv`, `tests/wpt/baseline.tsv`
