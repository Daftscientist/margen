# System font keywords (caption, icon, menu, message-box, small-caption, status-bar) and -webkit-*-control

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-system-font-keywords`. Rank 40 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 9 (9 LayoutTests); the list is [tests/lt-system-font-keywords.txt](tests/lt-system-font-keywords.txt) |
| First goal (stage) | style |
| Crates | `textshape`, `cssstyle` |
| Effort estimate | 1.5 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

The engine has no system font database: font: caption and the other keywords resolve to the default serif instead of one sans-serif size, so the glyphs and the width differ from the reference.

### Brief

1. Define the keywords against the bundled fonts (fonts-determinism): all map to one UI font and size, and add the rule to docs/DECISIONS.md.

Note: 9 tests in fast/text/text-styles.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/lt-system-font-keywords.txt](tests/lt-system-font-keywords.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- `webkit/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `fonts-determinism`, `cssom-live` own part of the same paths; start after they merge or coordinate the paths
