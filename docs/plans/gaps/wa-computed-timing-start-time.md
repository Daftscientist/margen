# getComputedTiming().startTime and endTime

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wa-computed-timing-start-time`. Rank 43 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 WPT cases); the list is [tests/wa-computed-timing-start-time.txt](tests/wa-computed-timing-start-time.txt) |
| First goal (stage) | style |
| Crates | `animtimeline` |
| Effort estimate | 1 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

The tests read startTime from getComputedTiming(); the computed timing the C API returns has no such member (the harness reports it as undefined).

### Brief

1. Add the member to the timing struct and the Rust Timing, filled the way AnimationEffect computes the start of the active interval, and read it in the harness.

Note: Might be the harness reader alone; check the shim before changing the C header.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/wa-computed-timing-start-time.txt](tests/wa-computed-timing-start-time.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/animtimeline/include/margen/animtimeline.h`
- `crates/animtimeline/shim/animtimeline_ffi.cpp`
- `webkit/Source/Margen/wpt.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `anim-live` owns part of the same paths; start after it merges or coordinate the paths
