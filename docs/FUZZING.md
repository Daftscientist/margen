# Fuzzing

The D9 criterion is that the two libFuzzer harnesses (`margen_fuzz_html`,
`margen_fuzz_css`) each run for 20 minutes with zero crashes, timeouts or OOMs.
Every finding is fixed at the root cause in the engine (no harness tricks: the
30 s `-timeout` is not lowered, the 64 KiB input cap is not tightened, and inputs
are not filtered). Reproducers are kept in `tests/fuzz/regressions/` and are
rendered under a time limit by `scripts/check-fuzz-regressions.sh`.

## Findings

### F1 — Deeply nested multicol layout is O(2^depth) (libFuzzer timeout)

**Symptom.** `margen_fuzz_html` timed out (>30 s under ASan; ~7.8 s in the release
build) on an input whose style is `:not(em) { border-left: 4px dashed green;
column-width: 0; }` combined with deeply nested elements. Every non-`em` element
becomes a multicol container, and the nesting produces exponential layout work.

**Cause.** `RenderBlockFlow::relayoutForPagination()` runs a column-balancing loop,
and each pass calls `layoutBlock(RelayoutChildren::No)`, which re-lays out the
*entire* subtree. A nested multicol that is re-laid out during an ancestor's
balancing pass then runs its own full two-pass balancing, so a chain of N nested
multicol containers costs O(2^N) layout passes (a clean 14-level reproducer performs
32766 `relayoutForPagination` calls). Upstream WebKit (including `main`) has the
same code and therefore the same cost; there is no later upstream fix to port.

The re-balancing is redundant in this case: an ancestor's balancing pass changes only
its column *height*, never a nested container's column *width*. For an auto-height
nested multicol the column width and available height are both unchanged, so
re-balancing re-derives the same column height.

**Fix.** In `RenderBlockFlow::layoutExcludedChildren()`, skip re-balancing (and the
column-height reset in `prepareForLayout()`) when an ancestor multicol is already
inside its own balancing pass and this flow thread has no available column height
(auto height). A file-scope counter tracks the number of active balancing passes.
This turns O(2^depth) into O(depth) and leaves rendered output byte-identical.

**Evidence.**
- `tests/fuzz/regressions/multicol-nested-timeout.html` (20-level nesting) renders in
  ~0.07 s in the release build; before the fix it exhausts the 30 s timeout.
- `scripts/check-quick.sh` GREEN; the `css-multicol` slice of the full reftest tier
  (244 tests) loses 0 against `tests/golden/reftest-pass.txt`.
