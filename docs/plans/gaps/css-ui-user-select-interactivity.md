# user-select (unprefixed) and interactivity

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-ui-user-select-interactivity`. Rank 30 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 18 (18 WPT cases); the list is [tests/css-ui-user-select-interactivity.txt](tests/css-ui-user-select-interactivity.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `domtree` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

user-select is known only with the -webkit- prefix and interactivity does not exist.

### Brief

1. Alias user-select to the prefixed property and accept the newer keyword contain; add interactivity (auto | inert) and map it to the inert state of the element.

Note: user-select 10 cases, interactivity 8.

### Done when

- every test of [tests/css-ui-user-select-interactivity.txt](tests/css-ui-user-select-interactivity.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `webkit/Source/WebCore/css/CSSValueKeywords.in`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths

### Result (`gap-css-c`, 2026-12-22)

The cause was right. 18 of 18 tests pass in the engine job.

- `user-select` is the property and `-webkit-user-select` its alias. The initial value is `auto`, as in the specification; it was `text`. The property stays inherited, as in WebKit.
- `auto` and `contain` select like `text` (`ComputedStyle::usedUserSelect`).
- `interactivity: inert` makes the box inert as the `inert` attribute does, through the same flag of the style (`Style::Adjuster`). The flag is inherited, so a descendant with `interactivity: auto` stays inert ([STUBS.md](../../STUBS.md#css-values-of-part-c-kept-for-the-computed-value-2026-12-22)).
- The value types, their storage and their conversions are outside the package's paths; they came as the package's needs-outside patch.
