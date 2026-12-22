# Serialization details of five properties

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-serialization-details`. Rank 20 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 29 (29 WPT cases); the list is [tests/css-serialization-details.txt](tests/css-serialization-details.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

Each of these differs in one way: list-style does not keep a repeated keyword ("outside outside") and writes "none" for the omitted parts of the computed value; grid-auto-flow prints "row dense" for "dense row"; grid-template drops the empty "[]" line names when it joins rows; font-feature-settings does not escape U+0022 and U+007D in a string as "\22" and "\7d"; filter: hue-rotate prints an angle converted from radians with six fractional digits where five significant digits are expected.

### Brief

1. One unit test and fix per item; the case lists are in the group file.

Note: Includes 5 list-style cases, 4 grid cases, 2 font-feature-settings cases and 1 filter case.

### Done when

- every test of [tests/css-serialization-details.txt](tests/css-serialization-details.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/StylePropertyShorthand.cpp`
- `crates/cssparse/native/Source/WebCore/css/CSSStringValue.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
