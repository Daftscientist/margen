# Emoji presentation and colour emoji fonts

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-emoji`. Rank 58 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 8 (8 LayoutTests); the list is [tests/lt-emoji.txt](tests/lt-emoji.txt) |
| First goal (stage) | paint |
| Crates | `textshape`, `boxpaint` |
| Effort estimate | 3 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

The emoji font is not present on the CI machine or is not selected for variation selectors, ZWJ sequences and skin tones, so the references (which use the same sequences) differ in fallback.

### Brief

1. After fonts-determinism, check whether a bundled colour emoji font can be added; if not, record the 8 tests as font dependent in docs/STUBS.md.

Note: 8 tests named emoji-*.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Note 2026-12-22 (package `gap-font-strut`): `fast/text/emoji-synthesis.html` is reported as a pass since the default serif is Liberation Serif, but only because both pages are blank: its characters are in no font of the CI machine, and the missing-glyph box of the new font is empty ([group 99](default-serif-glyph-pixels.md)). It is not fixed and stays in the list, so `check-totals.py` names it.

### Done when

- every test of [tests/lt-emoji.txt](tests/lt-emoji.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- `crates/support/textshape/native/Source/WebCore/platform/text/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `fonts-determinism`, `g5-modern` own part of the same paths; start after they merge or coordinate the paths
