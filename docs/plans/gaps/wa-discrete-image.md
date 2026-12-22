# Web animations: image values animate discretely, not as cross-fades

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wa-discrete-image`. Rank 38 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 12 (12 WPT cases); the list is [tests/wa-discrete-image.txt](tests/wa-discrete-image.txt) |
| First goal (stage) | style |
| Crates | `animtimeline`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

background-image, border-image-source, list-style-image and list-style with url() values flip at the wrong time or not at all: the tests sample "test-1" and then "test-2" and get "test-2" first, as WebKit blends an image pair as a cross-fade and the computed value of a cross-fade is not either url.

### Brief

1. Read how the three blend types are chosen for image values (StyleImage wrappers in CSSPropertyAnimation.cpp) and make them discrete when the images are not both cross-fadable, as the tests expect (the flip at 50% of the eased progress).

Note: 12 cases (3 properties x 3 easings plus list-style). The mask cases that use url() are in css-shorthand-serialization because they fail on the serialization of the mask shorthand.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/wa-discrete-image.txt](tests/wa-discrete-image.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/animtimeline/native/Source/WebCore/animation/CSSPropertyAnimation.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `anim-live`, `cssom-live` own part of the same paths; start after they merge or coordinate the paths
