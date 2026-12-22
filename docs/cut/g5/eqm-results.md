# G5 E, M and Q: replaced content, fragments and columns, and the scrollable area

Package g5-eqm, branch `agent/g5-eqm`, base `main` ba38938e (after the animations area of the WPT subset, #144; U and D, #143, are in). Three renderer families done as one
package, because they share one family header style and one set of build lines.

**Status: done.** The replaced-content renderers (E), the fragmented flow and multi-column renderers (M) and the
scrollable area of a layer (Q) are split like RenderBox (B1), RenderBoxModelObject (B2), RenderBlock (B3), RenderBlockFlow
(B4), RenderLayer (H), RenderGrid (G), the flex renderers (F) and the table renderers (T): the tree halves keep the tree,
the stored state and the forwarding members; the layout and paint bodies are in their own translation units and are reached
only through typed families. What other packages still have to do is under "Handoffs"; what the split leaves undone is in
docs/STUBS.md ("G5 E, M and Q").

## What moved

Every moved body is unchanged. The only edits are the definition lines of the forwarded members (they gain the
`Implementation` suffix in the half), the include lists and the five constants named under "Shared constants". Line counts
are of the .cpp files before (at 44457d77) and now.

| Family | File | Before | Now | Holds |
|---|---|---:|---:|---|
| E | rendering/RenderReplaced.cpp | 1511 | 486 | construction, the intrinsic size, style changes, selection and highlight state, repaint rects, hit testing, the family lookups and the 10 forwarding members |
| E | rendering/RenderImage.cpp | 985 | 572 | the image resource and error state, alt text, style changes, image change notifications, selection geometry, hit testing, the image map and its areas, 8 forwarders |
| E | rendering/RenderWidget.cpp | 512 | 367 | the widget and its geometry, widget hierarchy updates, style changes, selection state, hit testing, 3 forwarders |
| E | rendering/RenderReplica.cpp | 88 | 74 | construction, 3 forwarders |
| E | layout/algorithms/g5/e/Render{Replaced,Image,Widget,Replica}Layout.cpp | - | 987, 166, 86, 61 | layout of replaced boxes, replaced width and height, aspect ratio, intrinsic widths and their contributions, the shadow content of a media element, and the integrated layout family |
| E | paint/g5/e/Render{Replaced,Image,Widget,Replica}Paint.cpp | - | 350, 450, 180, 64 | painting of replaced content, of an image (content, missing image state, opacity facts), of a widget and of a replica, and the integrated paint family |
| E | paint/g5/e/RenderReplacedStageRegistration.cpp | - | 16 | installs the two families into every integrated render-stage context |
| M | rendering/RenderFragmentedFlow.cpp | 1038 | 873 | the fragment list and ranges, fragment validity, style changes, hit testing and coordinate mapping, page offsets, fragment info, 4 forwarders |
| M | rendering/RenderFragmentContainer.cpp | 563 | 534 | the link to the flow, fragment geometry and overflow per box, repaint of flow content, attach and detach, 2 forwarders |
| M | rendering/RenderFragmentContainerSet.cpp | 71 | 50 | construction and installing the flow into a set |
| M | rendering/RenderMultiColumnFlow.cpp | 436 | 382 | the column set and spanner lists, adding fragments, removal, hit testing, coordinate mapping, 7 forwarders |
| M | rendering/RenderMultiColumnSet.cpp | 1089 | 732 | sibling sets, the flow range, column geometry (rects, translation, indexes), repaint, layer fragments, hit testing, 5 forwarders |
| M | layout/algorithms/g5/m/ (5 files) | - | 95, 61, 306, 141, 387 | the flow's layout and logical sizes, forced fragment breaks, the column balancing, the page break and shortage bookkeeping of columns, overflow into fragments, intrinsic widths of a fragment container |
| M | paint/g5/m/RenderMultiColumnSetPaint.cpp | - | 157 | the column rules; with the integrated paint family |
| M | paint/g5/m/RenderFragmentStageRegistration.cpp | - | 16 | installs the two families |
| Q | rendering/RenderLayerScrollableArea.cpp | 2020 | 1685 | scroll offsets and positions, scroll operations and their coordination through the ScrollingNodeRegistry, scrollbar and overflow control objects and their style, hit testing of the controls, 8 forwarders |
| Q | layout/algorithms/g5/q/RenderLayerScrollableAreaLayout.cpp | - | 383 | scroll dimensions and origin, scrollbar presence and state, scrollbar steps, positioning the overflow controls after layout and after a style change, and the integrated layout family |
| Q | paint/g5/q/RenderLayerScrollableAreaPaint.cpp | - | 287 | overflow controls, scroll corner, resizer, overlay scrollbars, and the integrated paint family |
| Q | paint/g5/q/RenderLayerScrollableAreaStageRegistration.cpp | - | 16 | installs the two families |

The family headers are new: rendering/stage/e/RenderReplacedStage{Clients,State}.h (83 and 39 lines),
rendering/stage/m/RenderFragmentStage{Clients,State}.h (71, 39) and rendering/stage/q/RenderLayerScrollableAreaStage{Clients,State}.h
(53, 39). The ten class headers gain only private declarations and two friend classes each (472 lines added in all, the
stage headers included); no member, size or virtual slot changes.

Whole files that stay as they are, classified in docs/cut/g5/{e,m,q}-stages.tsv: RenderImageResource, RenderWidgetInlines.h,
MotionPath, PathOperation, ReferencedSVGResources and RenderHighlight (E, tree state or geometry with no layout or paint
algorithm in them); RenderMultiColumnSpannerPlaceholder (M); ScrollingNodeLayers.h and ScrollingNodeRegistry.h (Q, the
interface of the scrolling service). RenderVTTCue is classified boxlayout as a whole file: it is compiled only with
`ENABLE(VIDEO)`, which is off here, so a split of it could not be compiled and checked (STUBS.md "G5 E, M and Q").

## Typed dispatch

One layout family and one paint family serve each package; an operation is overloaded on the renderer it runs on, as in T.

| Package | Layout family (boxlayout) | Paint family (paint) |
|---|---|---|
| E, rendering/stage/e/RenderReplacedStageClients.h | `RenderReplacedLayoutClient`, 17 operations: RenderReplaced 9 (`layout`, `preferredAspectRatio`, `preferredAspectRatioAsSize`, `computeReplacedLogicalWidth` and `Height`, `computeIntrinsicLogicalWidths`, `computeIntrinsicKeywordLogicalWidths`, `computeIntrinsicLogicalWidthContributions`, `layoutShadowContent`), RenderImage 4, RenderWidget 2, RenderReplica 2 | `RenderReplacedPaintClient`, 7 operations: `paint` of the four renderers, `paintReplaced`, `foregroundIsKnownToBeOpaqueInRect` and `computeBackgroundIsKnownToBeObscured` of an image |
| M, rendering/stage/m/RenderFragmentStageClients.h | `RenderFragmentLayoutClient`, 18 operations: RenderFragmentedFlow 5, RenderFragmentContainer 2, RenderMultiColumnFlow 7, RenderMultiColumnSet 4 | `RenderFragmentPaintClient`, 1 operation: `paintColumnRules` |
| Q, rendering/stage/q/RenderLayerScrollableAreaStageClients.h | `RenderLayerScrollableAreaLayoutClient`, 5 operations: `computeScrollDimensions`, `computeHasCompositedScrollableOverflow`, `updateScrollbarsAfterStyleChange`, `updateScrollInfoAfterLayout`, `updateScrollbarSteps` | `RenderLayerScrollableAreaPaintClient`, 3 operations: `paintOverflowControls`, `paintScrollCorner`, `paintResizer` |

A member forwards when code outside its half calls it (other renderers, the frame view, the layer, the vtable); members
only their own half calls moved without a forwarder and keep their names. The forwarders keep the original signatures; the
original bodies are the private `<name>Implementation` members, called only by the `IntegratedRender...` classes (friends of
the renderers, defined at the end of the halves). The handles of one services context are shared by all its renderers
(`RenderReplacedStageBundle` and its two siblings, held in RenderReplaced.cpp, RenderFragmentedFlow.cpp and
RenderLayerScrollableArea.cpp), so no renderer grew.

An operation without its service stops with the capability assertion B1 to B4 use, with one exception, which is the rule
the design sets for the tree half (docs/cut/G5-design.md: "tree-half operations that need layout answer 'none' when no
layout service was ever installed and must not assert"). Four scrollable-area operations are reached from code that runs
with no layout: `computeScrollDimensions`, `computeHasCompositedScrollableOverflow`, `updateScrollbarsAfterStyleChange`
and `updateScrollbarSteps` (the style change path, scrolling queries, and the layer when its style changes). With no
layout service they do nothing, because with no layout there are no scroll dimensions or scrollbars to update. Every other
operation is called from layout, painting or a query that has no answer without them.

## Shared constants

Five constants and one comment moved from a .cpp to a class header, because the tree file and a half both use them:
`cDefaultWidth` and `cDefaultHeight` (the 300 by 150 default replaced size) to RenderReplaced.h, and `paddingWidth` and
`paddingHeight` (the padding around alt text) to RenderImage.h. These are the only changed lines among the moved code, besides
the renamed definition lines (multiset comparison under "Verification").

## Includes

The ten tree sources keep only the includes they use. Each include was removed one at a time and the file compiled again
with WebCore's compile command and `-UNDEBUG -DASSERT_ENABLED=1 -Werror=undefined-inline -Werror=undefined-internal
-Werror=missing-declarations -Werror=unused-function`; 134 of the 220 direct includes were not needed (RenderReplaced.cpp
35 of 43, RenderImage.cpp 27 of 42, RenderLayerScrollableArea.cpp 20 of 41, RenderFragmentContainer.cpp 12 of 18,
RenderWidget.cpp 12 of 20, RenderFragmentedFlow.cpp 11 of 18, RenderMultiColumnSet.cpp 8 of 15, RenderMultiColumnFlow.cpp 5
of 13, RenderFragmentContainerSet.cpp 2 of 5, RenderReplica.cpp 2 of 5). The halves keep the include lists of the original
files, plus the stage clients header.

## Stage map and wiring

The stage maps are kept per package, as C kept its two (STUBS.md "G5 C1+C2"): the inventory names `e`, `m` and `q`, and the
gate tool wants one inventory name per fragment. docs/cut/g5/{e,m,q}-stages.tsv replace the P0 baseline rows of the
three packages' files ("mixed", 21, 12 and 4 files) and add the typed outputs listed in docs/cut/g5/owned/{e,m,q}.txt (11, 9
and 5 files). The build insertions in docs/cut/g5/eqm-wiring.txt are applied in this branch (this package owns Sources.txt,
Headers.cmake and webkit/Source/Margen); the 16 new WebCore sources are `@no-unify`, the three registrars are part of
margen_COMMON_SOURCES.

## G5 gate tooling

`python3 scripts/g5-native-includes.py --self-test`: GREEN. `python3 scripts/g5-audit-isolation.py --self-test`: GREEN.
`python3 scripts/check-one-owner.py`: 2,118 translation units matching the partition check. `scripts/check-doc-links.py`:
0 broken links. `scripts/g5-gate.sh` and the link gate (seams and bytes) need a complete parity build and were not run;
the engine job below links the whole engine instead.

Per-TU include scan, run on Depot with `scripts/margen-vendor --exec` against the configured tree, with the 23 files other
packages added after the inventory was made classified temporarily in the job's private copy (owner p0, stage mixed) and
`docs/` of the measured commit unpacked from the repository's object store, as H and T did:
`g5-native-includes.py --build /cache/htmlcss --configured --report-only --package e|m|q`. "Before" is 44457d77. "After"
is the commit this file is in. The halves were scanned in "after" only, so the totals first split into tree and layout half.

| | before | after, tree files | after, layout halves |
|---|---:|---:|---:|
| E files scanned | 21 | 23 | 4 |
| E forbidden file/header pairs | 153 (B 99, L 53, compose 1) | 111 (B 61, L 49, compose 1) | 64 (B 64) |
| M files scanned | 12 | 14 | 5 |
| M pairs | 54 (B 51, L 2, compose 1) | 42 (B 41, L 1) | 40 (B 39, compose 1) |
| Q files scanned | 4 | 6 | 1 |
| Q pairs | 23 (B 21, L 2) | 29 (B 29) | 13 (B 13) |
| mixed inventory inputs, E, M, Q | 21, 12, 4 | 0, 0, 0 | |
| rendering/RenderReplaced.cpp | 45 (B 18, L 27) | 30 (B 6, L 24) | |
| rendering/RenderImage.cpp | 50 (B 24, L 26) | 32 (B 7, L 25) | |
| rendering/RenderReplica.cpp | 8 (B) | 0 | |
| rendering/RenderWidget.cpp | 14 (B) | 13 (B) | |
| rendering/RenderFragmentedFlow.cpp | 14 (B 13, L 1) | 7 (B 6, L 1) | |
| rendering/RenderFragmentContainer.cpp | 10 (B 9, compose 1) | 9 (B) | |
| rendering/RenderMultiColumnFlow.cpp | 7 (B 6, L 1) | 6 (B) | |
| rendering/RenderMultiColumnSet.cpp | 10 (B) | 6 (B) | |
| rendering/RenderLayerScrollableArea.cpp, .h | 15 (B 13, L 2), 8 (B) | 13 (B), 8 (B) | |
| all packages: files, pairs, mixed inputs | 818, 4282, 268 | 834, 4351, 231 | |

The tree halves' pairs fell from 153 to 111 (E), 54 to 42 (M) and, in RenderLayerScrollableArea.cpp, from 15 to 13; Q's
tree total rises from 23 to 29 only because the new family header RenderLayerScrollableAreaStageClients.h is a scanned
tree file with 8 pairs (it includes RenderLayerScrollableArea.h, whose 8 pairs come through RenderLayer.h). What remains in
the tree files is B pairs (PaintInfo, RegionContext, GraphicsLayerEnums and the GraphicsContext headers) that RenderLayer.h
and RenderView.h reach, and the L pairs of RenderReplaced.cpp (24) and RenderImage.cpp (25), which come through
the block, flex and inline layout headers that the renderer headers they include reach (the F, G and I2 handoffs of B4;
STUBS.md "G5 E, M and Q"). The layout halves' B pairs are the include lists the bodies had in the original files.

Not run: `scripts/g5-gate.sh` and the link gate.

## Handoffs

| Owner | What |
|---|---|
| Gate tooling (scripts/) | scripts/g5-native-includes.py wants one inventory name per stage fragment. `eqm-stages.tsv` would fail the check that already fails for `c` and `ud` (STUBS.md "G5 C1+C2", "G5 U and D"), so E, M and Q keep one fragment each. |
| R (final manifests) | docs/cut/G5-native-rendertree.sources lists RenderVTTCue as rendertree; it is boxlayout (whole file, configured out). |
| boxlayout and paint crates | RenderFragmentedFlow, RenderMultiColumnSet and RenderLayerScrollableArea each call the layout forwarders of other renderers (columns call the flow, the layer calls the layer position update): unchanged signatures, nothing to do. |
| P0 (plumbing) | margen_g5_plumbing has no E, M or Q check yet (STUBS.md "G5 E, M and Q"). |
| G5 inventory owner | docs/cut/G5-ownership.tsv and p0-stages.tsv lack the 23 files named in B4's results (unchanged). |

## Verification

- Every non-blank line of the ten original .cpp files (E 2,606 lines, M 2,648, Q 1,647) is in one of the new files
  (multiset comparison of non-blank lines, after stripping indentation). The lines that are not: E, the four constants
  and one comment moved to the headers (above); M, four definition lines whose parameter names the forwarders and halves
  spell differently (`computeLogicalHeight` of RenderFragmentedFlow and RenderMultiColumnSet, `addForcedFragmentBreak` of
  RenderFragmentedFlow and RenderMultiColumnFlow); Q, none.
- Object check on Depot (`margen-vendor --exec`: the ten tree files, RenderImageResource.cpp and RenderMultiColumnSpannerPlaceholder.cpp,
  the 16 half sources and the three registrars compiled to objects with WebCore's compile command and `-Werror=undefined-inline
  -Werror=undefined-internal -Werror=missing-declarations -Werror=unused-function -UNDEBUG -DASSERT_ENABLED=1`, then `nm`): all
  31 objects compile; the tree objects reference no symbol defined in a layout or paint object (0 for each of the 12);
  the layout halves reference the tree (E: 2, 0, 0, 0 symbols; M: 0, 0, 2, 1, 4; Q: 6), the paint halves reference the tree
  (Q 2, all others 0), never each other; the registrars reference no tree symbol. No symbol of the split classes is defined
  in two objects. One symbol is used and defined in none of the 31, `RenderImage::elementStateDidChange`, which
  RenderHTMLDOMUpdates.cpp defines.
- `scripts/margen-vendor --syntax-check` of every changed .cpp: all OK.
- Whole-engine syntax check (`scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore webkit/Source/Margen`):
  checked 3,245, failed 0; the same 7 baseline files as before (SnapshotSerialize, InsertListCommand, FrameDestructionObserver,
  LocalFrame, MarkedText, RenderLayerFilters, RenderView) are the only failures, and no bundle's member list differs from main's.
- `margen-build` of all 31 crates of the workspace: every crate build=OK test=OK, no change from main. No crate compiles a
  file this package changed apart from the two headers in crates/svgdom/native (RenderReplaced.h, RenderWidget.h), which
  the Rust build does not compile.
- Engine job (`scripts/margen-engine`, #131, on Depot): the whole engine builds and links with this change (298 steps), the
  plumbing programs pass 15 of 15, the feature tests 29 of 29, the web-platform-tests subset 13,594 of 15,175 (89.6%) and the
  LayoutTests reftests 903 of 1,074, both with no regression against their baselines. Result: PASS.
- Not run here: check-quick and check-full. The engine job above is the whole-engine link and test run.
