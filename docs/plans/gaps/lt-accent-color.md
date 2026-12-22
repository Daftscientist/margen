# accent-color on form controls

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-accent-color`. Rank 64 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 5 (5 LayoutTests); the list is [tests/lt-accent-color.txt](tests/lt-accent-color.txt) |
| First goal (stage) | paint |
| Crates | `cssstyle`, `boxpaint` |
| Effort estimate | 2 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

accentColorEnabled defaults to true only on the Cocoa and Adwaita ports; in Margen the property is unknown, and the form controls would not use it for painting anyway.

### Brief

1. Turn the flag on in Engine.cpp (settings-flags-off may already do it) and draw checkboxes, radio buttons, progress, meter and range with the accent colour in the engine's control theme.

Note: 5 tests in fast/css/accent-color.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/lt-accent-color.txt](tests/lt-accent-color.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `webkit/Source/Margen/Engine.cpp`
- `webkit/Source/WebCore/rendering/RenderTheme.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `g5-modern` own part of the same paths; start after they merge or coordinate the paths
