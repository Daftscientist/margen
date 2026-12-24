# Emoji presentation and colour emoji fonts

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-emoji`. Rank 58 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 8 (8 LayoutTests); the list is [tests/lt-emoji.txt](tests/lt-emoji.txt) |
| First goal (stage) | paint |
| Crates | `textshape`, `boxpaint` |
| Effort estimate | 3 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

There was no colour emoji font. There is one since the [test fonts](../../../tests/fonts/README.md#whole-engine-reference-tests), Noto Color Emoji, and it is chosen for the sequences. The tests that are left have the drawings or the widths of Apple's emoji font written into the reference.

### Brief

1. Nothing to build in the engine. The tests that are left need Apple's font.

### Result

Closed on 2026-12-23 (package `gap-text-fonts-g`): 4 of the 11 tests the group has had pass, all since the test fonts.

| Test | Why it fails |
|---|---|
| `emoji-gender-3`, `-4`, `-5`, `-6`, `-8`, `-9` | The reference expects a person without a gender sign to look like the man or the woman, as in Apple's font. Noto Color Emoji draws a third person. |
| `emoji-overlap` | The reference has the width of an emoji of Apple's font written in, 21 pixels. |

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
