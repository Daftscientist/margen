# G1 P6 verification and integration handoff

Author: GPT-6.1 Sol via Codex. Verified 2026-11-27 on the build container,
checkout `/home/leo/projects/g1-p6`, implementation head `9c77ce5d`.
`git fetch origin && git merge origin/rust-workspace` reported already up to
date; the integrated base is `050bd5e9`. No published history was rewritten.

## Change inventory

The implementation diff against `origin/rust-workspace` changes 40 files
(3,414 insertions, 2,969 deletions), before this verification record.
`LocalFrameViewBase.cpp` contains about 2,000 lines of extracted view behavior.
A line-based diff census of FrameView, LocalFrameViewLayoutContext,
ScrollAnchoringController, RenderView, RenderLayerCompositor, RenderLayerBacking,
and RenderLayerScrollableArea finds 140 removed legacy runtime-reference sites.
This counts source lines containing frame/page accessors, concrete runtime
qualifications or coordinator calls, including guarded code; it is not a
linker-edge count or a count of every moved method.

The base owns layout context, viewport/coordinate geometry, viewport units,
media/pagination, painting and repaint tracking, backgrounds, scrollable and
anchoring sets, widget positions, and render-tree lifecycle state. RenderView
retains only `CheckedRef<LocalFrameViewBase>`. Compositing and overflow scrolling
use FrameViewHost and ScrollingNodeRegistry. Both scrolling coordinators accept
the base directly; the old downcasting registry bridges are removed.

Page-owned adapters retain runtime responsibilities. Final compatibility fixes
adapt accessibility, view-transition/listbox/element callers, search popups and
deferred widget parenting to the base type. BackgroundPainter and RenderLayer
receive explicit includes exposed by the extraction.

The ownership and retained-member inventory is in the 2026-11-26 P6 entry of
`docs/DECISIONS.md`. Review confirmed that custom-scrollbar detachment precedes
subtree-layout-root clearing; derived destruction drains anchoring, widget and
layout work before host-adapter destruction; the base destructor performs no
runtime callbacks. Flattened-paint notifications bracket painting, and paint
milestones follow timestamp/paint-state restoration when painting is enabled.

## P0b commits on the package branch

- `a90bb957`: view document, scale and nullable page settings.
- `4f6abc58`: layout runtime callbacks.
- `cbd37be2`: remote-frame layer inspection.
- `d179b966`: owned scrolling-registry layer-hit-test lock.
- `1483b162`: frame traversal and compositing lifecycle callbacks.
- `9c50e2e3`: painting, appearance and scrolling runtime callbacks.
- `16e75956`: backing diagnostics and detached-view traversal.
- `af4adb39`: autosize and visual-milestone policy queries.
- `4b5d22b0`: showing popup menus through the view host.

Merged P4 history also contains P0b commits `64e6549e` (layout forcing and
fixed-position geometry), `03a7125c` (CSS media/style animation facts) and
`4f4e103c` (pending resource-request suspension). Those are already in the PR
base and are not additional changes in this package's PR.

## Verification evidence

All commands ran in this checkout with `. ~/g1env.sh`. Builds/tests ran detached.
The stale `build/reftests/manifest.jsonl` was deleted before testing.

Six-target build: margen_render, margen_reftest, margen_features,
margen_snapshot, margen_drive, margen_smoke. Tail of
`build/p6-completion-build.log`:

```text
env: root=/home/leo/projects/g1-p6 CC=clang-20 jobs=3 ccache=25G
ninja: Entering directory `/home/leo/projects/g1-p6/build/g1'
ninja: no work to do.
build finished in 0s
```

Quick tier, `build/p6-completion-quick.log`:

```text
golden: 480   current: 484   lost: 0   newly passing: 4
GREEN
--- full: 29 passing, 0 failing
golden: 29   current: 29   lost: 0   newly passing: 0
GREEN
QUICK TIER OK
```

Full tier (`scripts/check-full.sh`), `build/p6-completion-full.log`:

```text
golden: 14876   current: 14982   lost: 0   newly passing: 106
GREEN
--- full: 29 passing, 0 failing
golden: 29   current: 29   lost: 0   newly passing: 0
GREEN
FULL TIER OK
```

`build/p6-completion-tests.log` ends with `TEST_SEQUENCE_EXIT=0`.
The additionally required `scripts/run-reftests.sh --tier full --workers 4
--name p6` completed; the explicit ratchet against
`build/reftests/runs/full-p6/pass.txt` reports the same 14,982 passes and zero
losses (`build/p6-completion-named-ratchet.log`,
`build/p6-completion-named-tests.log`: `NAMED_FULL_EXIT=0`).

All 16 independent per-file syntax checks passed. These checks use the real configured compiler flags,
without projected headers: `build/p6-completion-syntax.log`. This covers nine
P6 rendering TUs, RenderWidget, RenderSearchField, LocalFrameView,
FrameViewServices, ScrollingCoordinator, AsyncScrollingCoordinator and
ScrollingNodeRegistryAdapter.

## Include gate and remaining integration work

`python3 scripts/check-layer-includes.py --build build/g1 --report-only`
completed. The original saved baseline is `build/p6-includes-before.txt`; the
fresh report is `build/p6-completion-includes.txt`. These are actual Ninja
object dependency reports, not hypothetical projected-header results.

```text
                              original baseline    final
P6-containing unified objects                 5        5
object/header violations                    386      321
all lower-layer objects                     207      207
all object/header violations              9,154    8,761
```

P6-containing object counts by unified source number, before/after:
11: 84/58; 16: 83/56; 17: 86/82; 3: 56/51; 6: 77/74.
The baseline predates the required P4/main integration, so this is a measured
branch comparison rather than an isolated attribution of every reduction to P6.
Unified objects also contain files assigned to other packages.

The integrated include gate remains RED. Required follow-up includes
Document's concrete ownership/FrameDestructionObserver dependencies (P1),
HTMLFrameOwnerElement's concrete frame header (P3), and concrete frame/page/view
accessors included through RenderObject/RenderLayer inlines (P5 and closing Z).
Cached-resource and shared data-header classification boundaries also remain
for the lead's integration/G2 work. P6's active view/compositing implementations
use base views and services; disabling the report or allowing these dependencies
is not a resolution. These boundaries must be completed before claiming G1's
zero-include/zero-link-edge criteria.

No golden lists, tolerances, test harnesses, check scripts or build manifests
were changed by the P6 diff against the integrated base. `git diff --check`
passes. The package is submitted for lead review; it does not claim that G1 as
a whole is complete.
