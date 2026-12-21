# G5 T: the table renderers' layout and paint halves

Package g5-t, branch `agent/g5-t`, base `main` 636681a7 (after I1, #123, and the repository layout change, #124).

**Status: done.** RenderTable, RenderTableSection, RenderTableRow and RenderTableCell are split like RenderBox (B1),
RenderBoxModelObject (B2), RenderBlock (B3), RenderBlockFlow (B4), RenderLayer (H) and RenderGrid (G): the tree half
keeps the table's structure, the cell grid and the forwarding members; the layout and paint bodies are in their own
translation units and are reached only through typed families. What other packages still have to do is under
"Handoffs"; what the split leaves undone is in docs/STUBS.md ("G5 T").

## What moved

The bodies moved unchanged (multiset comparison of non-blank lines, under "Verification"). No field, size or virtual
slot of the four renderers changed; the four class headers gained only private declarations and two friend classes.

| File | Before | After | Stage | Holds |
|---|---:|---:|---|---|
| rendering/RenderTable.cpp | 1817 | 1194 | rendertree | construction, style changes and the request for the sizing strategy, the lists of sections, columns and captions, the column grid and the collapsed border values, padding and baselines, repaint rects, hit testing; 13 forwarders; the typed bundle and lookups |
| rendering/RenderTableSection.cpp | 1776 | 771 | rendertree | the cell grid of a section (rows, spans, cell structs), the collapsed border cache, row and cell lookup, recalculating the grid, hit testing; 3 forwarders |
| rendering/RenderTableRow.cpp | 299 | 227 | rendertree | row index, cells, style changes, hit testing; 2 forwarders |
| rendering/RenderTableCell.cpp | 1716 | 1156 | rendertree | spans and indexes, intrinsic padding values, collapsed border queries, style changes, hit testing, repaint rects; 7 forwarders |
| rendering/RenderTableCellInlines.h | 91 | 119 | rendertree | the cell's inline accessors, now with the four accessors of the cached collapsed borders (the tree file and the paint half both call them) |
| layout/algorithms/g5/t/RenderTableLayout.cpp | - | 716 | boxlayout | table width and height, caption placement, extra height to the rows, intrinsic widths and their contributions, overflow, the pagination relayout mark, the sizing strategy factory and the integrated layout family |
| layout/algorithms/g5/t/RenderTableSectionLayout.cpp | - | 662 | boxlayout | section layout: row heights, distributing extra height, laying out the cells, overflow from the cells |
| layout/algorithms/g5/t/RenderTableRowLayout.cpp | - | 90 | boxlayout | row layout |
| layout/algorithms/g5/t/RenderTableCellLayout.cpp | - | 315 | boxlayout | cell width and height, intrinsic padding, column sizing widths, intrinsic width contributions |
| paint/g5/t/RenderTablePaint.cpp | - | 284 | paint | table paint, background and mask, collapsed borders of a row, the integrated paint family |
| paint/g5/t/RenderTableSectionPaint.cpp | - | 500 | paint | section paint, cells, row group borders |
| paint/g5/t/RenderTableRowPaint.cpp | - | 107 | paint | row paint, row outline and shadow |
| paint/g5/t/RenderTableCellPaint.cpp | - | 397 | paint | cell paint, background behind the cell, mask, collapsed borders |
| paint/g5/t/RenderTableStageRegistration.cpp | - | 16 | integration | installs both families into every integrated render-stage context (compiled into the Margen tools, not from Sources.txt) |
| rendering/stage/t/RenderTableStageClients.h, RenderTableStageState.h | - | 91, 40 | rendertree | the two family interfaces; the per-context handles |

T's other files are classified whole (docs/cut/g5/t-stages.tsv):

- **rendertree**: RenderTableCol.{cpp,h} (a column or column group) and RenderTableCaption.{cpp,h} (a caption) have no
  layout or paint code; RenderTableInlines.h, RenderTableSectionInlines.h and RenderTableRowInlines.h are inline
  accessors; the four class headers.
- **boxlayout**: TableLayout.{cpp,h}, AutoTableLayout.{cpp,h} and FixedTableLayout.{cpp,h}. They are layout algorithms
  with no tree or paint code, so they are not split, as G did for GridTrackSizingAlgorithm.

## Typed dispatch

`rendering/stage/t/RenderTableStageClients.h` declares two families, each serving all four renderers (an operation is
overloaded on the renderer it runs on):

- `RenderTableLayoutClient` (boxlayout), 15 operations. RenderTable: `createSizingStrategy`, `updateLogicalWidth`,
  `simplifiedNormalFlowLayout`, `layout`, `addOverflowFromInFlowChildren`, `computeIntrinsicLogicalWidths`,
  `computeIntrinsicKeywordLogicalWidths`, `computeIntrinsicLogicalWidthContributions`,
  `markForPaginationRelayoutIfNeeded`. RenderTableSection and RenderTableRow: `layout`. RenderTableCell:
  `computeIntrinsicLogicalWidthContributions`, `computeLogicalHeight`, `updateLogicalWidth`, `layout`.
- `RenderTablePaintClient` (paint), 11 operations. RenderTable: `paint`, `paintObject`,
  `adjustBorderBoxRectForPainting`, `paintBoxDecorations`, `paintMask`. RenderTableSection: `paint`, `paintObject`.
  RenderTableRow: `paint`. RenderTableCell: `paint`, `paintBoxDecorations`, `paintMask`.

Fourteen layout and eleven paint operations are virtual members of the renderers whose bodies moved. They keep their
signatures and vtable slots as forwarders in the four rendering/RenderTable*.cpp files
(`renderTableLayoutClient(*this).layout(*this)`); the original bodies are the private
`<name>Implementation` members, called only by `IntegratedRenderTableLayout` and `IntegratedRenderTablePaint` (friends
of the four renderers, defined at the end of the halves). The handles are shared per services context
(`RenderTableStageBundle`, held in RenderTable.cpp), so no table renderer grew. An operation without its service stops
with the capability assertion B1 to B4, H and G use.

The other 37 moved members (24 layout, 13 paint) keep their names and have no forwarder: every caller is layout or
paint code (the halves, and AutoTableLayout for the column sizing widths of a cell). No tree-half member calls a
forwarder or a moved member.

## Creating a table with no layout engine

The one tree-half operation that needed layout was the table's choice of its sizing strategy: `styleDidChange` built a
`FixedTableLayout` or an `AutoTableLayout` itself. That is a layout algorithm, so the tree half no longer names either:
it asks the layout family (`createSizingStrategy`, the only table operation that tolerates a missing service). A table
whose context has no layout service has no strategy and is still a complete tree node: it can be created, styled,
edited and destroyed. The layout family builds the strategy on first use (`ensureSizingStrategy`), so a layout service
attached later finds the same strategy the original code would have built, from the table's current style. In the
integrated engine every table has its strategy from its first style, as before. The two `makeUnique` lines are the only
lines of the four original files that are not in one of the new files.

## Includes

Between the split and the final run, the four tree files (RenderTable.cpp, RenderTableSection.cpp,
RenderTableRow.cpp and RenderTableCell.cpp) dropped the 38 includes only the moved code used: the painters, the layout
state and repainter, the tree builder, the view, and the controls and elements that only layout or paint code named. Each
still compiles on its own with the strict flags below. The halves keep the original files' include lists plus the stage
clients header.

Compiled (WebCore's compile command, `nm` of the objects), the symbols the tree files leave undefined:

| | defined | undefined | `TableLayout` symbols | `GraphicsContext` | `PaintInfo` | `Painter` |
|---|---:|---:|---:|---:|---:|---:|
| RenderTable.cpp before | 346 | 280 | 2 | 2 | 11 | 6 |
| RenderTable.cpp after | 293 | 202 | 0 | 0 | 3 | 0 |
| RenderTableSection.cpp before | 317 | 229 | 0 | 2 | 11 | 2 |
| RenderTableSection.cpp after | 247 | 176 | 1 | 0 | 3 | 0 |
| RenderTableRow.cpp before | 170 | 210 | 0 | 0 | 11 | 2 |
| RenderTableRow.cpp after | 168 | 193 | 1 | 0 | 6 | 0 |
| RenderTableCell.cpp before | 302 | 282 | 0 | 2 | 12 | 7 |
| RenderTableCell.cpp after | 250 | 247 | 1 | 0 | 8 | 0 |

The one `TableLayout` symbol of the section, row and cell objects is `renderTableLayoutClient`, which RenderTable.cpp
defines; the table object itself names no `TableLayout` symbol (it destroys the strategy through the virtual
destructor). The remaining `PaintInfo` symbols are signatures of inherited members the vtables name
(`RenderBlock::paintObject`, `paintChildren` and the like).

## Stage map and wiring

docs/cut/g5/t-stages.tsv replaces the 22 P0 baseline rows of T's files ("mixed") and adds the 11 outputs listed in
docs/cut/g5/owned/t.txt. The build insertions in docs/cut/g5/t-wiring.txt are applied in this branch (this package
owns Sources.txt, Headers.cmake and webkit/Source/Margen); the eight new WebCore sources are `@no-unify`, the registrar
is part of margen_COMMON_SOURCES.

## G5 gate tooling

`python3 scripts/g5-native-includes.py --self-test`: GREEN. `python3 scripts/g5-audit-isolation.py --self-test`:
GREEN. `python3 scripts/check-one-owner.py`: 8,610 files in 19 crates, none in more than one crate, 2,119 translation units matching the partition
check. Plain `ownership()` still stops at the same 23 files other packages added after the inventory was made
([B4 results](b4-results.md)), none of them T's.

Per-TU include scan, run on Depot with `scripts/margen-vendor --exec` against the configured tree, the 23 files
classified temporarily (owner p0, stage mixed) in the job's private copy only. margen-vendor does not send docs/ to
Depot, so the job unpacked docs/ of the measured commit from the repository's object store (`git archive`).
`g5-native-includes.py --build /cache/htmlcss --configured --report-only`, for package t and for all packages. "After"
is the commit this file is in. "Before" is the same tree with T's 22 rows removed from t-stages.tsv (so T's original
files fall back to their P0 rows, mixed) and the four table sources, the three inline headers and the class headers
restored from 636681a7; the scanned files are the same, so the halves are counted in both columns.

| | before | after |
|---|---:|---:|
| T files scanned | 28 | 28 |
| mixed inventory inputs | 22 | 0 |
| forbidden file/header pairs | 160 (B 117, L 43) | 120 (B 104, L 16) |
| rendering/RenderTable.cpp | 37 (B 13, L 24) | 9 (B 8, L 1) |
| rendering/RenderTableSection.cpp | 15 (B 10, L 5) | 7 (B 7) |
| rendering/RenderTableRow.cpp | 11 (B 10, L 1) | 7 (B 7) |
| rendering/RenderTableCell.cpp | 14 (B 9, L 5) | 7 (B 7) |
| rendering/RenderTableCol.cpp, RenderTableCaption.cpp | 5 each (B) | 5 each (B) |
| layout/algorithms/g5/t (table, section, row, cell) | 13, 10, 10, 9 (B) | 13, 10, 10, 9 (B) |
| rendering/AutoTableLayout.cpp, .h | 13 (B 5, L 8), 1 (B) | 15 (B 5, L 10), 2 (B 1, L 1) |
| rendering/FixedTableLayout.cpp, .h | 5 (B), 1 (B) | 7 (B 5, L 2), 2 (B 1, L 1) |
| rendering/TableLayout.cpp, .h | 1 (B), 1 (B) | 2 (B 1, L 1), 1 (B) |
| the eight class and inline headers | 1 (B) each | same |
| RenderTableCol.h, RenderTableCaption.h | 0 | 0 |
| rendering/stage/t RenderTableStageClients.h, RenderTableStageState.h | 1 (B), 0 | 1 (B), 0 |
| all packages: files, pairs, mixed inputs | 781, 4418, 387 | 781, 4378, 365 |

The tree half's pairs fell from 77 to 30 in the four tree sources: the 38 includes dropped, and the split itself (the
bodies that named the line layout, flexible and grid layout headers, the flow thread and the painters moved out). Its
remaining pairs are B (PaintInfo, RegionContext, GraphicsLayerEnums and the GraphicsContext headers, reached through
RenderLayer.h and RenderView.h, which the tree half includes for repaint and layer queries) and the one L pair
RenderTable.cpp has through TableLayout.h (it owns the strategy, STUBS.md "G5 T"). The strategy files gained L pairs
only because TableLayout.h, AutoTableLayout.h and FixedTableLayout.h are now classified boxlayout, while the manifests
still list the three files as rendertree (handoff to R); AutoTableLayout.cpp's other 8 L pairs reach the flexible box
and grid headers through the block headers (F and G). The layout half's 42 B pairs are the original include lists
(STUBS.md "G5 T").

Not run: `scripts/g5-gate.sh` and the link gate (seams and bytes), which need the whole-engine build.

## Handoffs

| Owner | What |
|---|---|
| R (final manifests) | docs/cut/G5-native-rendertree.sources lists rendering/TableLayout, AutoTableLayout and FixedTableLayout as rendertree; T classifies them boxlayout. They belong in G5-native-boxlayout.sources, with the four layout files of layout/algorithms/g5/t/. |
| boxlayout crate (layout attachment, G5-design S2/S3) | RenderTable holds its strategy by `std::unique_ptr<TableLayout>`, so RenderTable.h and RenderTable.cpp include TableLayout.h (STUBS.md "G5 T"). Making the strategy a layout attachment of the table removes both. |
| F, G (split at the same time) | They add lines next to T's in Sources.txt, Headers.cmake, Margen/CMakeLists.txt, STUBS.md and the plans; the hub keeps all of them. |
| P0 (plumbing) | margen_g5_plumbing has no T check yet (STUBS.md "G5 T"). |
| G5 inventory owner | docs/cut/G5-ownership.tsv and p0-stages.tsv lack the 23 files named in B4's results (unchanged). |

## Verification

- Every non-blank line of the original RenderTable.cpp, RenderTableSection.cpp, RenderTableRow.cpp,
  RenderTableCell.cpp and RenderTableCellInlines.h (4,860 lines) is in one of the new files (multiset comparison of
  non-blank lines); the only two missing are the `makeUnique<FixedTableLayout>` and `makeUnique<AutoTableLayout>` lines,
  now in the layout half's `createSizingStrategy`. The edited lines are the renamed definition lines and the include
  lists.
- Object check on Depot (`margen-vendor --exec`: the six tree files, the eight half sources and the registrar
  compiled to objects with WebCore's compile command, then `nm`): the six tree objects reference no symbol defined in a
  layout or paint object. The halves reference the tree (layout 19, 6, 1 and 7 symbols for table, section, row and cell;
  paint 8, 12, 2 and 16), the allowed direction; no layout object references a paint object or the other way; the
  registrar references no tree symbol.
- Strict compile: the same 15 sources also compile to objects with `-Werror=undefined-inline
  -Werror=undefined-internal -Werror=missing-declarations -Werror=unused-function -UNDEBUG -DASSERT_ENABLED=1`.
- `scripts/margen-vendor --syntax-check` of the four tree sources, RenderTableCol.cpp, RenderTableCaption.cpp, the eight
  half sources and the registrar: all OK.
- Whole-engine syntax check (`scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore
  webkit/Source/Margen`): checked 3,197, failed 0; the same 7 baseline files as before (SnapshotSerialize,
  InsertListCommand, FrameDestructionObserver, LocalFrame, MarkedText, RenderLayerFilters, RenderView) are the only
  failures, and no bundle's member list differs from main's.
- `margen-build` of all 24 workspace crates: every crate build=OK test=OK, 490 tests passed in total, as at I1. No crate
  compiles a file this package changed.
- Not run here: the six Margen targets, check-quick and check-full, and the plumbing binaries. They need the
  whole-engine build, which this package may not run. No runtime parity result is claimed.
