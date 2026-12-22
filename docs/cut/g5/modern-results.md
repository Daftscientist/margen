# G5 modern: line layout, the legacy line layout and the layout engine below them

Package g5-modern, branch `agent/g5-modern`, base `main` 8a16dc339 (after U and D, #143, E, M and Q, #145, the SVG
resource and text renderers, #149, the style composer crate, #155, and the SVG geometry and container renderers, #156).
The split was made on a8876ee3; the rebase onto 8a16dc339 changed no code of this package, and the checks under
"Verification" were run again after it.

**Status: done.** Families L1 (layout state, formatting contexts, floats, shapes: 114 files), L2 (the layout tree: 65),
L3 (the bridge between renderers and the layout engine, with the inline iterators: 46) and I2 (the legacy line layout
that SVG text still uses: 31) are one package, as the brief says. The package definition's done criteria name flex
layout; that is a copy of family F's wording, so this package does what its brief says, as C and U/D did.

Most of the 256 files are either layout code or tree code as whole files and are only classified. Three files mixed the
two and are split: `LayoutIntegration::LineLayout`, `LegacyLineLayout` and `LegacyInlineFlowBox`. What other packages
still have to do is under "Handoffs"; what the split leaves undone is in docs/STUBS.md ("G5 modern"); the decisions are in
docs/DECISIONS.md (2026-12-22).

## What moved

The bodies moved unchanged (multiset comparison of non-blank lines, under "Verification"). No field, size or virtual
slot changed; LayoutIntegrationLineLayout.h gained private declarations and one friend class.

| File | Before | After | Stage | Holds |
|---|---:|---:|---|---|
| layout/integration/inline/LayoutIntegrationLineLayout.cpp | 1490 | 843 | rendertree | finding the lines of a renderer, the line and box iterators, line counts, content heights, baselines, inline box rectangles read from the published lines, hit testing, the debug output of the lines; 5 forwarders; the typed bundle and its lookup |
| layout/integration/inline/LayoutIntegrationLineLayout.h | 190 | 206 | rendertree | unchanged members; 5 private `...Implementation` declarations and the family friend |
| rendering/LegacyLineLayout.cpp | 624 | 70 | rendertree | the stored line of an SVG text block: the root inline box, the line count, the teardown of the line |
| rendering/LegacyLineLayout.h | 92 | 99 | rendertree | unchanged class; LineWidth.h and TrailingObjects.h replaced by a forward declaration of the bidi resolver |
| rendering/LegacyInlineFlowBox.cpp | 349 | 271 | rendertree | the children of an inline box on a legacy line, teardown, position, stored overflow, leaf and selection queries |
| layout/algorithms/g5/modern/LineLayoutLayout.cpp | - | 938 | boxlayout | building the layout boxes of a block's inline content, layout with the inline formatting context, intrinsic widths, damage after tree, text and style changes, pagination, overflow, the positions of the renderers on the lines, teardown; the integrated layout family |
| layout/algorithms/g5/modern/LegacyLineLayoutLayout.cpp | - | 600 | boxlayout | the legacy line builder: bidi runs, line boxes, positions, overflow from the inline children |
| layout/algorithms/g5/modern/LegacyInlineFlowBoxLayout.cpp | - | 134 | boxlayout | `computeOverflow` and `addTextBoxVisualOverflow` of a legacy inline box |
| paint/g5/modern/LayoutIntegrationLineLayoutPaint.cpp | 93 | 94 | paint | `LineLayout::paint`; the file was paint/g5/l3/LayoutIntegrationLineLayoutPaint.cpp, renamed so the package has one output directory per stage |
| paint/g5/modern/LineLayoutStageRegistration.cpp | - | 17 | integration | installs the family into every integrated render-stage context (compiled into the Margen tools, not from Sources.txt) |
| rendering/stage/modern/LineLayoutStageClients.h, LineLayoutStageState.h | - | 68, 28 | rendertree | the family interface; the per-context handle |
| rendering/stage/modern/LayoutIntegrationLayerPaintScope.{h,cpp} | - | 64, 85 | rendertree | which display boxes belong to the layer being walked; moved unchanged out of LayoutIntegrationInlineContentPainter.{h,cpp} (87 to 77 and 260 to 216 lines) because hit testing uses it too and must not include the painter |
| layout/integration/LayoutIntegrationBoxTreeUpdater.cpp | 572 | 481 | boxlayout | `showInlineContent`, the debug output of the lines, moved unchanged to the tree half of `LineLayout`: it reads only published lines, and the tree half no longer needs the box tree updater for it |

## Typed dispatch and the no-layout rule

`LineLayoutLayoutClient` (boxlayout) has five operations, the layout members of `LineLayout` that tree code calls:

| Operation | Called by | Answer when no layout service was ever installed |
|---|---|---|
| `contains` | RenderBlockFlow, RenderInline | false: no renderer has a box with geometry |
| `enclosingBorderBoxRectFor` | RenderInline | the empty rectangle |
| `updateStyle` | RenderButton (and the layout halves of RenderElement and RenderText) | nothing to do: no layout box holds a copy of the style |
| `rootStyleWillChange`, `styleWillChange` | RenderButton (and the layout half of RenderElement) | false: the lines cannot be repaired in place, so the next layout builds them again |

The public members keep their signatures and forward to the family; the bodies are private `...Implementation` members
that only `IntegratedLineLayoutLayout` can call. All other layout members are called by layout code only and keep their
names: the layout halves of the renderers (A2, B4, I1) and, for the three tree-edit notifications
(`shouldInvalidateLineLayoutAfterTreeMutation`, `insertedIntoTree`, `removedFromTree`), the tree builder's layout half
that U and D split off. A first version of this package forwarded those three as well; after #143 they have no tree
caller, so they are plain layout members again.

The rule from the design (building, editing, traversing and destroying a tree works with no layout engine, no painter
and no Page) holds: a context that never had a layout service gives the answers above and runs no layout code, and
nothing asserts. A context whose layout service was detached while the tree lives may still hold lines and layout boxes
that nothing can read or update, so a request stops with a release assertion, as B1 decided for RenderBox. A `LineLayout`
finds its block through its root layout box; lines kept past the layout attachment of their block stop with a message
too, instead of reading through a null renderer.

The legacy line layout needs no family: its layout members are called only by RenderBlockFlow's layout half.

## Files classified without a split

docs/cut/g5/modern-stages.tsv has one row per file with the reason. In short:

| Files | Stage | Why whole |
|---|---|---|
| L1: layout/ state, units and context, formattingContexts/ (block, flex, grid, inline, table), floats/, rendering/shapes/ (114) | boxlayout | layout algorithms and their state; no tree or paint code |
| L2: layout/layouttree/ (65) | boxlayout | the layout engine's own box tree |
| L3 bridges: box tree and geometry updaters, coverage, formatting context layout, flex and grid integration, inline content builder, pagination | boxlayout | they translate renderers into layout boxes and geometry back |
| L3 published lines: the inline iterators, `InlineContent`, `InlineDisplay` boxes, lines and content, LineSelection.h, InlineRect.h (32) | rendertree | what hit testing, selection, carets, the dump and the painters read after a layout; they compute nothing |
| I2: LegacyInlineBox, LegacyInlineTextBox, LegacyRootInlineBox, InlineWalker.h, LogicalSelectionOffsetCaches | rendertree | the stored legacy line model and tree walks |
| I2: rendering/line/ (line breaking, line width, trailing objects), BidiRun, LegacyInlineIterator, LineClampUpdater.h | boxlayout | the legacy line builder's algorithms |

Of the package's files 148 already live in crates/boxlayout and 28 headers in crates/svgdom; classifying them moves
nothing.

## Includes

Two tree headers included layout headers they only named a type from. `RenderBox.h` included
rendering/shapes/ShapeOutsideInfo.h (and through it LayoutShape.h) for a pointer; `RenderBlock.h` included
rendering/line/LineWidth.h and used nothing from it. RenderBox.h now declares the two classes it names, RenderBlock.h
drops the include, and the six files that read a shape include ShapeOutsideInfo.h themselves. LegacyLineLayout.h and
LineLayoutStageClients.h use forward declarations in the same way.

Compiled with WebCore's compile command on Depot (`nm`, on the base before this one, 44457d77), symbols of the three
split tree files:

| | defined before, after | undefined before, after | references into what are now layout objects before, after |
|---|---|---|---|
| LayoutIntegrationLineLayout.cpp | 91, 44 | 139, 51 | 55, 1 |
| LegacyLineLayout.cpp | 51, 8 | 50, 1 | 6, 0 |
| LegacyInlineFlowBox.cpp | 38, 34 | 26, 19 | 0, 0 |

In LayoutIntegrationLineLayout.cpp the references to `Layout::` symbols went from 42 to 6, to the inline formatting
context from 3 to 0, to the box tree and geometry updaters from 14 to 0 and to inline invalidation and damage from 13 to
0. The one reference left is `Layout::Box::rareData()`.

## Stage map and wiring

docs/cut/g5/modern-stages.tsv replaces the P0 baseline rows of the 256 inventory files (44 of them "mixed") and adds
LayoutIntegrationMarginInfo.h (added by an earlier package, in no family list) and the nine outputs listed in
docs/cut/g5/owned/modern.txt: 214 boxlayout, 50 rendertree, 2 paint. The build insertions in
docs/cut/g5/modern-wiring.txt are applied in this branch: four new `@no-unify` WebCore sources and the renamed paint
source, three private headers, the registrar and the plumbing source in webkit/Source/Margen/CMakeLists.txt.

## G5 gate tooling

`python3 scripts/g5-native-includes.py --self-test` and `python3 scripts/g5-audit-isolation.py --self-test` are GREEN.
`ownership()` stops on this tree, as on main, at "unknown output package: c": the inventory knows `l1`, `l2`, `l3`,
`i2` (and `c1`, `c2`, `u`, `d`), and the tool requires a stage fragment, its rows and the output manifest to carry one
inventory name, so `modern-stages.tsv` and `owned/modern.txt` fail like C's and U/D's (see Handoffs).
`scripts/check-one-owner.py` passes.

Per-TU include scan, run on Depot with `scripts/margen-vendor --exec` against the configured tree:
`g5-native-includes.py --build /cache/htmlcss --configured --report-only`, all packages, before and after. The private
copy on Depot got temporary changes, never committed: every stage fragment's rows carry the fragment's package as owner
(`modern`, `c`, `ud`, `svg-res`, and in the run after the rebase `svg-geo`, with SVGContainerLayout.cpp, which #156
moved to layout/algorithms/g5/svg-geo/, dropped from G5-native-rendertree.sources), and the files with no owner row (23
before, 21 after) are classified owner p0, stage mixed.
"Before" is the base's sources and docs; the compile entries of the sources this package adds are left out of it. Paint
files are not scanned (the gate counts paint as the upper side).

| | before (L1, L2, L3, I2) | after (modern) |
|---|---|---|
| files scanned | 256 (L1 114, L2 65, L3 46, I2 31) | 264 (the 256, LayoutIntegrationMarginInfo.h, 3 layout files, 4 stage files) |
| mixed inventory inputs | 44 (L1 13, I2 31) | 0 |
| forbidden file/header pairs | 401 (B 293, L 107, compose 1) | 441 (B 315, L 125, compose 1) |
| rendering/LegacyLineLayout.cpp | 45 (L 34, B 11) | 0 |
| rendering/LegacyInlineFlowBox.cpp | 35 (L 23, B 12) | 9 (B 9) |
| layout/integration/inline/LayoutIntegrationLineLayout.cpp | 11 (B 11) | 8 (B 8) |
| layout/algorithms/g5/modern/ LineLayoutLayout.cpp, LegacyLineLayoutLayout.cpp, LegacyInlineFlowBoxLayout.cpp | | 10, 11, 12 (all B) |
| rendering/stage/modern/LayoutIntegrationLayerPaintScope.cpp | | 13 (L 7, B 6) |
| all packages: files, pairs, mixed inputs | 848, 4694 (B 2978, L 1695), 119 | 856, 4750 (B 3000, L 1729), 75 |
| after the rebase onto 8a16dc339: package, all packages | | 264 files, 441 pairs (B 315, L 125, compose 1), 0 mixed; all packages 876 files, 4857 pairs (B 3154, L 1682, compose 19, P 2), 3 mixed |

How to read the pair counts:

- The count for the package went up although includes were only removed, because classifying a file makes edges to it
  visible. The tool counts a header as layout when it is under layout/ or its stage row says boxlayout. The line
  breaking and shape files under rendering/ were "mixed" or rendertree in the baseline; now they are boxlayout, so every
  rendertree file that reaches one of them counts. Compared pair by pair, 75 pairs of the base are gone (the split
  files), 46 are in the new files and 69 are newly visible in existing files: 68 on 17 line breaking and shape
  headers, 1 the naming match described below.
- 89 of the 125 L pairs are in files the stage table calls boxlayout but the final manifests still list as rendertree
  (rendering/line/, rendering/shapes/, BidiRun, LegacyInlineIterator: 30 files). The scan takes a file's stage from the
  manifests, so layout files including each other are counted. They disappear when the manifests follow the table
  (Handoffs, R). The other 36 are real: 28 in LegacyInlineTextBox.cpp, 7 in LayoutIntegrationLayerPaintScope.cpp (the
  display box and layout box headers), 1 in LegacyRootInlineBox.cpp.
- The other way round, 32 files the table calls rendertree (the inline iterators, the published lines, LineLayout's tree
  half) are scanned as boxlayout, so their includes of layout/ headers are not counted yet. STUBS.md "G5 modern" names
  what they will show: the published line model points at `Layout::Box`.
- The B pairs of the three layout files are the paint headers in the include lists they inherited (STUBS.md). One B
  pair in each file that includes LayoutIntegrationLayerPaintScope.h is a naming match only: the tool treats every
  header named `...PaintScope` as paint.
- In other packages 16 pairs became visible: tree files that include a line breaking or shape header directly
  (RenderTreeBuilderList.cpp 6, RenderLayer.cpp 2, RenderBlock.cpp 2, six files with 1). With RenderBox.h and
  RenderBlock.h unchanged it would have been 825: 301 files reached ShapeOutsideInfo.h and LayoutShape.h through
  RenderBox.h, and 217 reached LineWidth.h through RenderBlock.h (measured on the base before this one, 44457d77, before
  the two includes were cut: 5210 pairs in all packages against 4343 after the cut).

## Handoffs

| Owner | What |
|---|---|
| Gate tooling and the inventory (scripts/, docs/cut/G5-ownership.tsv, p0-stages.tsv) | Accept combined packages: `modern` for `l1`, `l2`, `l3`, `i2` (as `c` and `ud`), or split this package's outputs by family. Until then the gate fails on `modern-stages.tsv` and `owned/modern.txt`. LayoutIntegrationMarginInfo.h and the other files added since the inventory was made have no owner row. The tool's paint-header pattern matches `LayoutIntegrationLayerPaintScope.h` by name. |
| R (final manifests) | docs/cut/G5-native-rendertree.sources and G5-native-boxlayout.sources disagree with the stage table for 62 of this package's files (30 layout files listed as rendertree, 32 tree files listed as boxlayout); the three layout files, the paint file and the stage files are in no manifest. |
| B4 (block flow) | RenderBlockFlow owns the `LineLayout` object, so its tree object references `LineLayout::~LineLayout()` and `Layout::PlacedFloats::Item::~Item()`. Lines as a layout attachment of the block remove both (docs/plans/boxlayout.md, part 3). |
| S2 (SVG text) | The legacy line builder is reached only for SVG text; `LegacyLineLayout` still declares it. |
| B3, B4, U and D, H, I1, C, S2 | The 16 direct includes of line breaking and shape headers in their tree files (list in the scan above). |
| Docs outside this package's paths | docs/cut/g5/b4-results.md and docs/plans/data/boxlayout.json still name `paint/g5/l3/`; the directory is `paint/g5/modern/`. |

## Verification

- Every non-blank line of the eight original files (3024) is in one of the new files except six: the painter include of
  the paint file, four comment lines of its old header, and one assertion in the box tree builder that read a setting
  through `boxLayoutSettings(document)` and now reads the same setting through `document.settings()` (the helper is
  private to another file).
- Object check on Depot (`margen-vendor --exec`, on the base before this one, 44457d77; 118 objects of the package and
  its callers compiled with WebCore's compile command, then `nm`): the 15 tree objects of the package reference no symbol defined in the three layout halves
  or in the paint objects. Their only references into the package's layout objects are `Layout::Box::rareData()` and
  `Layout::Box::isInlineBox()` (layout/layouttree/LayoutBox.cpp). Of the callers, RenderButton, RenderTreeBuilder,
  RenderBlock, RenderBox, RenderElement and RenderObject reference none; RenderInline and RenderText reference
  `rareData()`; RenderBlockFlow also references the two destructors named under Handoffs. The layout halves reference
  tree symbols (12, 6 and 4, the allowed direction) and no paint symbol; none of the 91 layout objects references the
  paint objects; the paint half references 1 tree symbol and no layout symbol; the registrar references only the
  family's install function.
- `scripts/margen-vendor --syntax-check` of the touched files: all OK; the nine split and new sources again with
  `-Werror=undefined-inline -Werror=undefined-internal -Werror=missing-declarations -Werror=unused-function -UNDEBUG
  -DASSERT_ENABLED=1`: all OK.
- Whole engine, `scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore webkit/Source/Margen`, after
  rebasing onto 8a16dc339: 3321 checked, 0 failed; the 7 files already failing at the base commit (SnapshotSerialize,
  InsertListCommand, FrameDestructionObserver, LocalFrame, MarkedText, RenderLayerFilters, RenderView) are the only
  failures. Before the rebase, on a8876ee3: 3283 checked, 0 failed.
- Engine job (`scripts/margen-engine`, on Depot, after rebasing onto main 8a16dc339): build OK, plumbing 16 of 16 (the
  style composer crate added a program), feature tests 29 of 29, WPT subset 14345 of 16146 and LayoutTests 926 of 1108,
  both with no regression against their baselines. On a8876ee3 it was 15 of 15, 29, 13951 of 15548 and 903 of 1074.
  `margen_g5_plumbing` has a new part, `checkLineLayoutStages` (webkit/Source/Margen/g5_modern_plumbing.cpp): the family
  is installed in the integrated engine and the forwarders give the answers of the layout bodies; in a context that never
  had a layout service each forwarder answers "none" and damages no line; with a fake family each forwarder passes the
  lines and its operands and returns the family's answer; after the layout service was detached each of the five stops
  (each case in a child process). Its first run failed: a block that leaves its context loses its lines, so the check
  now builds lines by hand inside the tree-only and the fake context.
- `margen-build` on all 33 workspace crates, after the rebase: every crate builds and passes its tests.
- `python3 scripts/check-doc-links.py` and `python3 scripts/check-one-owner.py` pass.
