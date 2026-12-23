# System font keywords (caption, icon, menu, message-box, small-caption, status-bar) and -webkit-*-control

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-system-font-keywords`. Rank 40 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 9 (9 LayoutTests); the list is [tests/lt-system-font-keywords.txt](tests/lt-system-font-keywords.txt) |
| First goal (stage) | style |
| Crates | `textshape`, `fontcore`, `fontvalues` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked |
| Status | done (`gap-test-fonts`, 2026-12-22): 9 of 9 pass |

### Cause

Each page draws "Hello, World" in one of the keywords and must look different from the same text in the default font. The engine asks the font backend for the desktop's font. With no desktop font set, the answer was WebKit's standard family at 16px, which is the default serif, so the two pages were identical. WebKit's WPE port has no desktop font either and lists the nine tests as failing for that reason (webkit.org/b/213507). The first guess, that the engine has no system font database, was wrong.

### Result

- With no desktop font set, the keywords answer `system-ui` at 16px and normal weight (`SystemFontDatabaseGLib.cpp` in `fontcore`, and `SystemFontDatabase.cpp` in `fontvalues` for a program with no font backend). No crate asks the operating system for anything new.
- `system-ui` itself did not work in the crates. The font cache asks the font set for "sans" in its place, a name the set did not know, so the next family of the page was used. The set now answers it with Noto Sans (`SkiaFontSet.cpp` in `textshape`, with a test).
- Not done: every keyword has the same size, so `small-caption` and `-webkit-mini-control` are not smaller than `caption`. WebKit's GTK port does the same.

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
