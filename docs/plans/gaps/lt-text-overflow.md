# text-overflow: ellipsis placement

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-text-overflow`. Rank 72 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 4 (4 LayoutTests); the list is [tests/lt-text-overflow.txt](tests/lt-text-overflow.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

The ellipsis is put in a different place when the line has an atomic inline or when the text is bidi.

### Brief

1. Triage the 4 tests with css-text-overflow-string.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done on 2026-12-22 (package `gap-inline-floats`): 0 of 4 pass, 2 with the patch. The first guess (the place of the ellipsis) is wrong: the ellipsis is right in all four. The list keeps the 4 tests that do not pass in this tree.

| Test | Cause | State |
|---|---|---|
| `text-overflow-input-focus-placeholder`, `-value` | WebKit focuses the element with `autofocus` in its rendering update, which Margen does not run, so `:focus` does not match. | Pass with `gap-inline-floats.needs-outside.patch`, which does it after the page is laid out. |
| `text-overflow-ellipsis-behind-floats`, `-full-truncate-rtl` | 0 pixels differ. The tests declare a minimum difference ([306384](https://webkit.org/b/306384)), and the runner follows the declaration. | Fail in the runner; the rendering is right. |

### Done when

- every test of [tests/lt-text-overflow.txt](tests/lt-text-overflow.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
