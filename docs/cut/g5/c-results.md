# G5 C1 and C2: native controls, lists, scrollbar parts and text controls

Package g5-c, branch `agent/g5-c`, base `main` fa6b1e6f (after B4 #119, H #120, G #121 and I1 #123).

**Status: done.** The control renderers are split like RenderBox (B1), RenderBoxModelObject (B2), RenderBlock (B3),
RenderBlockFlow (B4), RenderLayer (H), RenderGrid (G) and the inline renderers (I1): the tree half keeps the tree, the
stored state and the forwarding members; the layout and paint bodies are in their own translation units and are reached
only through typed families. C1 (native controls, lists and scrollbars) and C2 (text controls and search fields) are one
package, so they share one bundle of family handles and one registrar. What the split leaves undone is in
docs/STUBS.md ("G5 C1+C2"); what other packages still have to do is under "Handoffs".

The package definition's first done criterion names flex layout; that is a copy of family F's wording. This package does
the families its brief names (C1 and C2), and flex layout is not touched.

## What moved

The bodies moved unchanged (multiset comparison of non-blank lines, under "Verification"); only their definition lines
were renamed where a member became a forwarder.

| Renderer (file under rendering/) | Lines before, after | Layout half (layout/algorithms/g5/c/) | Paint half (paint/g5/c/) |
|---|---|---|---|
| RenderButton | 178, 171 | `layout` (iOS only) | |
| RenderFileUploadControl | 360, 138 | intrinsic widths and contributions | `paintObject` |
| RenderListBox | 1204, 941 | `layout`, intrinsic widths and contributions, `computeLogicalHeight` | `paintObject`, `paintItem` and its foreground and background, `paintScrollbar` |
| RenderListItem | 372, 361 | intrinsic width contributions | `paint` |
| RenderListMarker | 679, 247 | `layout`, intrinsic width contributions, content and margin updates, the container layout | `paint` and the disclosure marker |
| RenderMenuList | 277, 219 | intrinsic widths and contributions, `layout` (iOS only) | |
| RenderMeter | 82, 71 | `updateLogicalWidth`, `computeLogicalHeight` | |
| RenderProgress | 130, 124 | `computeLogicalHeight` | |
| RenderScrollbarPart | 211, 96 | `layout` and the part margins and offsets | `paintIntoRect` |
| RenderSlider | 124, 87 | intrinsic widths and contributions | |
| RenderTextControl (C2) | 288, 148 | `computeLogicalHeight`, `getAverageCharWidth`, intrinsic widths and contributions, `layoutExcludedChildren` | |
| RenderTextControlMultiLine (C2) | 114, 86 | widths, heights, excluded children | |
| RenderTextControlSingleLine (C2) | 536, 279 | `layout`, widths, heights | |
| RenderSearchField (C2) | 257, 232 | `computeControlLogicalHeight` | |
| Total | 4812, 3200 | 2074 lines in 16 files | 908 lines in 7 files |

RenderScrollbar has no family and is unchanged: it is a widget that creates and holds the part renderers, and it reaches
layout and paint only through them (`RenderScrollbarPart::layout` and `paintIntoRect`). Its rectangle helpers are plain
arithmetic over the parts' sizes.

Where two halves need the same constant or helper it is declared once, not copied:

- rendering/stage/c/NativeControlSharedMetrics.h: the file upload control's spacing constants and its `nodeLogicalWidth`
  and `nodeLogicalHeight` (the layout half sizes the control, the paint half places the icon and the filename).
- rendering/stage/c/RenderListMarkerText.h: `TextRunWithUnderlyingString`, `disclosureMarkerFontCascade` and
  `textRunForContent` (the layout half measures the marker, the paint half draws it). They stay defined in
  RenderListMarker.cpp, unchanged; they were file-local there.

## Typed dispatch

`rendering/stage/c/NativeControlStageClients.h` and `TextControlStageClients.h` declare three families:

- `NativeControlLayoutClient` (boxlayout), 17 operations, 19 with the two iOS-only ones: the intrinsic widths and
  contributions of the file upload control, list box, list item, list marker, menu list and slider; the heights and the
  meter width; and `layout` of the list box, list marker and scrollbar part (button and menu list on iOS).
- `NativeControlPaintClient` (paint), 5 operations: `paintObject` (file upload control, list box), `paint` (list item,
  list marker) and `paintIntoRect` (scrollbar part).
- `TextControlLayoutClient` (boxlayout), 14 operations for the text control, textarea, single-line control and search
  field.

A member forwards when code outside its half calls it (the layout driver, the painter, other renderers); members called
only from inside their half (the list box's item painting, the marker's content updates, the single-line control's inner
element layout, ...) moved without a forwarder. The forwarders keep the original signatures
(`nativeControlLayoutClient(*this).layout(*this)`); the original bodies are private `<name>Implementation` members of the
renderers, called only by the `Integrated*` families, which are friends (defined at the end of the halves, in
`NativeControlLayoutFamily.cpp`, `NativeControlPaintFamily.cpp` and `TextControlLayoutFamily.cpp`).

The handles are shared per services context (`ControlStageBundle`, in rendering/stage/c/ControlStages.cpp) so no control
renderer grows. The bundle is in its own file under rendering/stage/c/ because 14 renderers use it and the gate tool
accepts a package's new rendering files only under `rendering/stage/<package>/`. An operation without its service stops
with the capability assertion B1 to H use. None of the tree half's own operations (creating, editing, traversing and
destroying control renderers, style changes, `updateFromElement`, hit testing, scrolling queries) calls a family
operation; they work in a context with no layout engine, no painter and no Page.

The registrar `paint/g5/c/ControlStageRegistration.cpp` installs the three families for the integrated engine. It is
compiled into the Margen tools (margen_COMMON_SOURCES), not from Sources.txt, like the other registrars.

## Includes

The 14 renderer files drop 128 include lines that only their moved bodies used (HTMLNames.h, RenderView.h, RenderTheme.h,
CSSFontSelector.h, RenderLayer.h, StyleResolver.h, PlatformRenderTheme.h, GraphicsContext.h, PaintInfo.h,
LocalizedStrings.h and others) and add 31 (the stage headers and the ones a remaining line now needs). The halves keep the original files' include lists plus the stage clients header. A tree file keeps an include
that something else in it still needs even if its body moved; dropping RenderMenuList.cpp's LayoutIntegrationLineLayout.h
fails (`applyTextTransform` comes in through it), so it stays.

## Stage map and wiring

docs/cut/g5/c-stages.tsv replaces the 30 P0 baseline rows of C1 and C2's files ("mixed") and adds the 29 outputs listed
in docs/cut/g5/owned/c.txt (16 layout files, 7 paint files, 6 stage files). RenderScrollbar.{cpp,h} are classified
rendertree as whole files. The build insertions in docs/cut/g5/c-wiring.txt are applied in this branch: 22 new
`@no-unify` WebCore sources, `rendering/stage/c/ControlStages.cpp`, four new private headers and the registrar in
webkit/Source/Margen/CMakeLists.txt.

## G5 gate tooling

`python3 scripts/g5-native-includes.py --self-test` and `python3 scripts/g5-audit-isolation.py --self-test`: GREEN.
`scripts/check-one-owner.py`: passes. `ownership()` on this tree stops at two things that are not this package's:

1. the 23 files other packages added after the inventory was made (the same 23 as for B4 to I1: no owner row), and
2. package names: the inventory knows `c1` and `c2`, and the tool requires a stage fragment's file name, its rows' package
   and the owner of the paths to be the same word, and an output manifest to be named after an inventory owner. A
   combined package `c` is therefore not accepted (`unowned/foreign stage row`, `unknown output package: c`). See
   Handoffs.

For the numbers below the private copy on Depot got two temporary changes (never committed): C1 and C2 in
G5-ownership.tsv and p0-stages.tsv renamed to `c`, and the 23 files classified (owner p0, stage mixed). With those,
`ownership()` passes and gives the 29 outputs and the 30 inherited files the stages of c-stages.tsv.

Per-TU include scan, run on Depot with `scripts/margen-vendor --exec` against the configured tree:
`g5-native-includes.py --build /cache/htmlcss --configured --report-only --package c`. "Before" is the same scan at main
(fa6b1e6f), where the 30 files are the inventory rows (mixed). The paint files are not scanned (the gate counts paint
as the upper side).

| | before | after |
|---|---|---|
| tree files scanned (rendertree stage) | 30 | 36 (the 30 plus the 6 stage files) |
| layout files scanned (boxlayout stage) | 0 | 16 |
| mixed inventory inputs | 30 | 0 |
| forbidden file/header pairs, the 30 original files | 360 (L 224, B 130, compose 6) | 289 (L 180, B 107, compose 2) |
| forbidden pairs, the 22 new files | | 130 (B 125, compose 5; the layout files 125, the stage files 5) |
| rendering/RenderFileUploadControl.cpp | 34 (L 24, B 10) | 8 (B 8) |
| rendering/RenderListBox.cpp | 15 (L 5, B 9, compose 1) | 9 (B 9) |
| rendering/RenderListMarker.cpp | 24 (L 11, B 12, compose 1) | 11 (B 10, compose 1) |
| rendering/RenderScrollbarPart.cpp | 8 | 5 |
| rendering/RenderMeter.cpp | 7 | 5 |
| rendering/RenderSearchField.cpp, RenderSlider.cpp | 13 each | 9 each |
| rendering/RenderTextControl.cpp, RenderTextControlMultiLine.cpp | 12 each | 9 each |
| rendering/RenderTextControlSingleLine.cpp | 37 | 32 |
| rendering/RenderButton.cpp | 65 | 63 |
| rendering/RenderMenuList.cpp, RenderProgress.cpp, RenderScrollbar.cpp, RenderListItem.cpp | 65, 7, 7, 5 | unchanged |
| package c: files, pairs | 30, 360 | 52, 419 |
| all packages, this tree: files, pairs, mixed inputs | 797, 4434, 387 (C's 30 rows removed) | 797, 4434, 357 |

(The "before" column of the per-file rows is the scan of main's 30 files; the all-packages row scans this tree with C's rows removed, so the same files are scanned and only the mixed count changes.) The scan is per
file with its whole header closure, so dropping a direct include removes a pair only when no other include reaches the
header. What remains in the tree files:

- RenderButton.cpp (63) and RenderMenuList.cpp (65): 57 L pairs each through the inline layout headers
  (`LayoutIntegrationLineLayout.h`, `RenderBlockFlowInlines.h`) that the flex-box base class and the button's inner block
  need. The button's style change updates the inner block's line layout. This is the F and I2/L3 handoff of B4 and G.
- RenderTextControlSingleLine.cpp (32, L 22): hit testing and the inner-element queries read inline content.
- The B pairs (5 to 10 per file) come through the renderer headers themselves (RenderBox.h and RenderBlock.h reach
  PaintInfo and GraphicsContext state); NativeControlSharedMetrics.h has 5 for the same reason.
- The 125 B pairs of the 16 layout files and the 5 compose pairs are the original files' include lists, kept on purpose
  (next section, and STUBS.md).

## Verification

- Every non-blank line of the 14 original .cpp files is in one of the new files (multiset comparison against main). 24
  lines are not: the renamed definition lines (`RenderListBox::computeLogicalHeight`, `nodeLogicalWidth` and `nodeLogicalHeight`, `disclosureMarkerFontCascade` and
  `textRunForContent`, which lost `static` or moved to a shared header; the two `RenderSearchField` button accessors, which
  lost `inline` because the layout half calls them), and the constants and structs that moved to the two shared headers (each is
  there once: `iconFilenameSpacing`, `afterButtonSpacing`, `buttonShadowHeight`, the icon sizes, `itemBlockSpacing`,
  `optionsSpacingInlineStart`, `TextRunWithUnderlyingString` and its two members).
- Object check on Depot (`margen-vendor --exec`: the 16 tree objects, 16 layout objects and 7 paint objects compiled
  with WebCore's compile command, then `nm`): none of the 15 tree objects references a symbol defined in a layout or paint
  object, and neither does ControlStages.cpp; the layout objects reference no paint object's symbols; the only
  reference from a paint object to a layout object is the registrar's (the installers of the layout families, the
  integration direction). The halves reference the tree (layout 4 symbols, paint 1).
- `scripts/margen-vendor --syntax-check` of the 14 renderer files, the 22 new halves and ControlStages.cpp: all OK. Again
  with `-Werror=undefined-inline -Werror=undefined-internal -Werror=missing-declarations -Werror=unused-function -UNDEBUG
  -DASSERT_ENABLED=1`: all OK.
- Whole-engine syntax check (`scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore
  webkit/Source/Margen`): checked 3212, failed 0, with the same 7 baseline files that already fail at main
  (SnapshotSerialize, InsertListCommand, FrameDestructionObserver, LocalFrame, MarkedText, RenderLayerFilters,
  RenderView); no bundle's member list differs from the base.
- `margen-build` of all 24 crates: every crate build=OK test=OK (490 tests passed in all). No crate compiles a file this
  package changed.
- Not run here: the six Margen targets, check-quick and check-full, and the plumbing binaries. They need the whole-engine
  build, which this package may not run.

## Handoffs

| Owner | What |
|---|---|
| Gate tooling (scripts/) and the inventory (docs/cut/G5-ownership.tsv, p0-stages.tsv) | Treat C1 and C2 as one package `c`: accept `c` as the owner of the 30 files and let `owned/c.txt` and `c-stages.tsv` name it, or split this package's outputs into `c1` and `c2` directories (they would need two bundles and two registrars, because the native and text control families share the state header and the registrar). Until then the gate fails on `c-stages.tsv`. This package could not change either file (outside its paths). |
| F (flex layout) | RenderButton and RenderMenuList derive from RenderFlexibleBox. Their 57 L pairs each come with the flex headers and go when F moves the flex layout state. |
| I2 and L3 (inline layout) | RenderButton's style change updates the inner block's line layout, and RenderTextControlSingleLine reads inline content for hit testing; both keep the line layout headers. |
| G6 (RenderTheme, ScrollbarTheme) | The layout and paint halves call `theme()` and `RenderScrollbarTheme` directly, as before. C1's `RenderControlMetrics` replacement of RenderTheme's metrics access (G5-packages.md, "C1") is not done here; it is the cut that removes the theme's paint headers from the layout halves. |
| R (final manifests) | docs/cut/G5-native-rendertree.sources lists RenderScrollbar.{cpp,h} (rendertree, correct) and the control renderers, which are now tree halves; the three halves of this package are not in any manifest. |
| P0 (plumbing) | margen_g5_plumbing has no C check yet (STUBS.md). |
| G5 inventory owner | docs/cut/G5-ownership.tsv and p0-stages.tsv lack the 23 files named in B4's results (unchanged). |
