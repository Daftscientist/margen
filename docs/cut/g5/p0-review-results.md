# PR #22 review fixes and verification

Authors: GPT-6.1 Sol via Codex (review-fix commits 446a2c57..e2657430; stopped by a usage limit before committing these documents), then Claude Opus 5.5 (review of those commits, this report commit, and independent re-verification below). Reviewed head: a7ba9dca. Verified implementation/tooling head: e26574302720be7fed052f827c4b43b4b5ce7232.

origin/rust-workspace ddc2c673 (including G1 Z-C and G2 P5) was merged first in 3ec0e9dd. Final C++ verification used that merged base. This report supersedes the original baseline evidence in p0-results.md sections 5–7; those sections retain their historical 1ea8aa34 measurements.

## Finding-to-commit mapping

| Review finding | Commits | Result |
|---|---|---|
| 1: ordinary integrated bootstrap | 695294ab, 0028c498 | P0 acquires one shared context per document through ordinary renderer construction; immediate and deferred teardown revoke bindings. Ordinary child creation, layout, navigation and deferred destruction are exercised without a manually supplied context. |
| 2: late layout capability | 2a396997 | Binding no longer seals unrelated services. Stable cached typed slots observe late installation; capability-gated handles revoke on detach. First use seals replacement per capability. The bare tree remains inspectable after layout detaches. |
| 3: every current binary inspected | 446a2c57, 6699048f | Direct defined/unresolved nm and library checks inspect every current Cargo executable, including examples, under the isolation lock; inspection errors fail closed. No first-20 sample is trusted. |
| 4: package-owned new outputs | 00e377cb | docs/cut/g5/owned/<pkg>.txt and the exclusive package stage fragment declare new outputs, with namespace, duplicate, include and compiled coverage validation. Base files retain central ownership. |
| 5: native Cargo export graph | 7bc8e7f2, e2657430 | Current Cargo archives form separate C ABI graphs with package/member/hash provenance. Cargo metadata distinguishes archive kinds; dependent staticlibs and exact Rust runtime ownership proofs are covered. Shared runtime bodies remain scanned. |
| 6: valid cached executables | 3786b0b7 | Cargo artifact metadata, current-input hashes and inspected artifact hashes establish provenance, including cached executable reuse and per-package target layouts. No relink-time requirement. |

New P0b: **695294ab — P0b: G5 integrated renderer bootstrap (review 1)**. Existing **19d1b049 — P0b: G5 wiring** is unchanged. The bootstrap adds three lifecycle hook calls in RenderObject.cpp (construction, immediate destruction and the common deferred teardown path). Engine.cpp is untouched.

Direct review-fix scope, excluding the merged upstream changes: 15 files (4 C++/headers, 3 scripts, 8 documents). No renderer-family algorithm was rewritten and no stage split is claimed. Contract details are in p0-bootstrap.md, p0-late-capabilities.md, p0-owned-outputs.md and p0-native-graphs.md.

## Completed verification

Every successive review-fix commit built the six Margen targets before continuing. Successful detached run markers are pr22-merge, pr22-f3, pr22-f4, pr22-f1, pr22-f2, pr22-f6, pr22-final-build, pr22-deferred2-build, pr22-all-artifacts-build and pr22-native-kinds-build (all build/<name>.exit = 0). The affected C++ translation units rebuilt in the lifecycle/capability runs. An earlier deferred-teardown failure is retained in a separate obsolete log; the correction and all final runs pass.

Final target set: margen_render margen_reftest margen_features margen_snapshot margen_drive margen_smoke margen_g5_plumbing. After sourcing ~/g1env.sh, the final build and plumbing log (build/pr22-final-build.log, exit 0) ends:

```text
ninja: Entering directory `/home/leo/projects/g5-p0/build/g1'
ninja: no work to do.
build finished in 3s
G5 plumbing GREEN: typed dispatch, per-tree state, missing capabilities, reentrancy, attachment ordering, weak lifetime, automatic integrated creation/teardown, integrated layout
```

build/reftests/manifest.jsonl was deleted before each parity tier. build/pr22-quick.exit and build/pr22-full.exit are both 0:

```text
Quick:
run 1/1: 585 tests in 11s: FAIL=101, PASS=484
golden: 480   current: 484   lost: 0   newly passing: 4
GREEN
QUICK TIER OK

Full:
run 1/1: 18120 tests in 228s: FAIL=3138, PASS=14982
golden: 14876   current: 14982   lost: 0   newly passing: 106
GREEN
FULL TIER OK

Features, both tiers:
--- full: 29 passing, 0 failing
golden: 29   current: 29   lost: 0   newly passing: 0
GREEN
```

F01–F29 all pass. Tests, golden lists, tolerances, harness and quick/full scripts are unchanged relative to the merged base.

Both tooling self-tests pass (build/pr22-native-selftest.log and build/pr22-isolation-selftest.log). They cover empty/missing/forbidden roots, initializer-only edges, seam-cap exhaustion, stale graphs, mixed unified inputs, foreign ownership, invalid manifests, package output include/compiled coverage, a real native export outside libWebCore, dependent Cargo staticlibs in per-package layout, proven shared runtime members and rejection of unproven duplicates, a forbidden current binary beyond 20 clean artifacts, unresolved forbidden symbols, inspection errors, current example executables, and two consecutive Cargo audits reusing the same executable hash and mtime.

## G5 measurement

scripts/g5-gate.sh --report-only completed with exit 0, including both self-tests. **Strict G5 remains RED**, with unfinished source cuts and both native crates still absent. Fixture success proves the tooling path; it does not implement N1/N2.

| Stage | Plain bytes | Init-aware bytes | After-cut bytes | Forbidden edges |
|---|---:|---:|---:|---|
| rendertree | 18,970,279 | 22,500,037 | 11,347,387 | 711: L 468, B 155, compose 86, P 2 |
| boxlayout | 19,058,833 | 22,611,658 | 11,201,094 | 236: B 148, compose 86, P 2 |

Forbidden edge counts are unchanged from the reviewed baseline. Each plain closure grew 7,922 bytes with the merged base and reachable context plumbing. Legacy diagnostics: core plain 18.97 MB (4 roots), P 1 / 18.97 MB after cut, P+B 211 / 18.38 MB, P+B+L 416 / 17.74 MB; layout plain 19.06 MB (5 roots), P 1 / 19.06 MB, P+B 208 / 18.47 MB. These reproduce the original design with the documented merged G1 reductions rather than reporting fake zeroes.

Per-TU includes remain 735 inputs / 5,518 forbidden file/header pairs: B 3,547, L 1,936, compose 35, P 0; 513 mixed inventory inputs and 0 hidden cpp inputs. P0 remains 10 inputs / 0 mixed / 0 forbidden pairs. Ownership/stage counts remain 831/831, and native candidate manifests remain 522 rendertree / 213 boxlayout entries. Compiled coverage is 341 sources and 32 mixed unified bundles; the additional source versus the old report is compiled P0 stage support.

The independent exact 45-header inventory reproduces rendering 510 + layout 77 + P0 stage 0 = 587. All 43 original bundle source lists are unchanged (build/pr22-bundle-inventory.json).

Machine-readable evidence: build/closure/g5/counts.json, includes-all.json and graph-provenance.json. Gate log: build/pr22-g5.log.

## G1/G2 and remaining owners

G1 report exits 0: link GREEN; dom/style/render/css all have 0 PAGE cuts; the AccessibilityRegionContext exception holds. Include counts before and after are identical: 212 lower-layer objects / 378 violations (build/pr22-includes-before.log, pr22-includes-after.log and pr22-g1.log).

G2 report exits 0: CSS 37 seams, 4.20 MB plain / 4.00 MB after cuts; resload 48 seams, 22.48 MB plain / 2.71 MB after cuts. Includes are 266/408 files, 17,970 pairs, 347 distinct headers, improved from the earlier 18,863 with merged G2 P5. Its strict link gate retains the expected baseline RED. G1/G2 implementations and tools were not modified by these fixes.

Remaining work belongs to G5 A1–U (mixed source bodies/bundles), G4/G6 adapters, G2/G6 imgcodec sizing for CachedImage -> SVGImage, and G1 Z-D's initializer PageRuntimeServicesProvider. G5 N1/N2 still wait for G3/G4/G6 closing prerequisites. Those source cuts and native crates are not claimed complete by P0.

## Independent re-verification (Claude Opus 5.5, 2026-12-02)

The nine Codex review-fix commits were reviewed and kept unchanged. Each C++ commit (695294ab, 2a396997, 0028c498) has its own successful six-target + plumbing build log (pr22-f1, pr22-f2, pr22-deferred2-build); the script-only commits do not touch compiled sources. origin/rust-workspace had not moved past ddc2c673. Re-run at e2657430 on a deleted manifest:

- build/v2-build.log: seven targets up to date, plumbing GREEN.
- build/v2-quick.log (exit 0): 585 tests, PASS=484, golden 480, lost 0, GREEN; features 29/29; QUICK TIER OK.
- build/v2-full.log (exit 0): 18120 tests, PASS=14982, golden 14876, lost 0, GREEN; features 29/29; FULL TIER OK.
- build/v2-g5.log (exit 0, report mode): both self-tests GREEN; rendertree 711 / boxlayout 236 forbidden edges, 5518 per-TU pairs, identical to the figures above. Strict G5 stays RED as expected.
