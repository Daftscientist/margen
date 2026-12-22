# text-box-edge and text-box-trim

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-text-box-trim`. Rank 80 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 4 (4 LayoutTests); the list is [tests/lt-text-box-trim.txt](tests/lt-text-box-trim.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2.5 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

The trim of the first and last line is computed from the font metrics of the text edge; the result is a few pixels off or not applied with an underline.

### Brief

1. Diff the 4 renders; fix the edge metrics.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done on 2026-12-22 (package `gap-block-floats`): 0 of 4 pass, and none of the four shows a fault of the trim itself.

| Test | Cause | State |
|---|---|---|
| `text-box-trim-with-underline3` | The reference has the trim of a macOS font written into it (6px). DejaVu Sans Mono, the monospace font here, is trimmed by 5px. With every line of the reference 1px lower, 16 pixels differ, which is inside the difference the test allows. | Fails. The layout is right for this font. |
| `text-box-edge-no-half-leading-simple`, `text-box-edge-no-half-leading-with-line-height-simple` | They ask for a difference that an older draft gave: `text-box-edge` alone changed the line box. In the current draft that is the job of `line-fit-edge`, and `text-box-edge` does nothing without `text-box-trim`. | Fail; WebKit skips them. |
| `text-box-edge-with-margin-padding-border-simple` | Asks for a difference too, from `line-fit-edge`. The property is switched off, as in WebKit ([282024](https://webkit.org/b/282024)). | Fails, also in WebKit trunk. |

### Done when

- every test of [tests/lt-text-box-trim.txt](tests/lt-text-box-trim.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/rendering/TextBoxTrimmer.h`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
