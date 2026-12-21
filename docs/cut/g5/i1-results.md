# G5 I1 — inline renderers, text and generated content

Based on `ea5834e8` (H, #120) on `agent/g5-i1`. I1 follows the typed family split in B3, B4 and H.
The [stage map](i1-stages.tsv) covers the 25 original I1 files and [11 new outputs](owned/i1.txt).
There are 23 rendertree, ten boxlayout and three paint rows, including the integration registrar in paint.

## What moved

| Original file | What stays in rendering | What moved |
|---|---|---|
| RenderText.cpp | Original and transformed text, secure text timers, style, text mutation, dirty flags, direction and width caches, line and selection geometry, bidi positions, caret and offset queries | RenderTextLayout.cpp measures text and computes intrinsic widths. It handles glyph loading for measurement, fallback fonts, glyph overflow, hanging punctuation, whitespace, word fragments, hyphens, tabs, breaking modes and incremental line updates. |
| RenderTextInlines.h | The two margin queries | RenderTextLayoutInlines.h defines the callback template that measures a word with a possible trailing space. Only layout and its plumbing test include it. |
| RenderInline.cpp | Tree links, style, margins, line bounds and overflow, hit tests, coordinate mapping, repaint geometry and positional offsets read from existing boxes | RenderInlineLayout.cpp tests whether the inline affects line metrics, uses cached layout state for repaint rects and constructs legacy flow boxes. RenderInlinePaint.cpp paints the inline through its containing line layout. |
| RenderCombineText.cpp | Combined string, style, cached font and metrics | RenderCombineTextLayout.cpp chooses horizontal and compressed fonts and fits the text. RenderCombineTextPaint.cpp centers it at the origin used by TextBoxPainter. |
| RenderTextLineBoxes.cpp | SVG box list, removal, dirtying and destruction | RenderTextLineBoxesLayout.cpp creates a box through the SVG renderer and appends it to the list. |
| RenderLineBoxList.cpp | Line links, insertion, removal, teardown and dirty propagation | RenderLineBoxListLayout.cpp shifts the lines. This nonvirtual operation has no renderer argument and no callers in the checkout. |

The five layout sources and the measurement header live in `layout/algorithms/g5/i1/` and both paint files in `paint/g5/i1/`.
The [wiring](i1-wiring.txt) adds seven non-unified sources to WebCore, two private headers and one registrar
compiled directly into the Margen tools. The engine still builds the new files.

BreakablePositions (already in crates/boxlayout) and TextBoxTrimmer are layout algorithms throughout.
CounterNode, RenderCounter, RenderQuote, RenderTextFragment and RenderLineBreak keep their tree responsibilities.
The counter and quote renderers produce text. Their inherited measurement and drawing paths use the split base classes.
RenderLineBreak reports bounds, caret and selection facts and its existing paint override draws nothing.
CounterNode.cpp lost an unused include of LayoutIntegrationLineLayout.h.

## Dispatch and lifetime

`rendering/stage/i1/InlineRendererStageClients.h` declares two families. The integrated layout client in
RenderTextLayout.cpp has 21 operations and the paint client in RenderInlinePaint.cpp has two. The installer in
InlineRendererStageRegistration.cpp registers each against its corresponding service. The per-context bundle in
InlineRendererStageState.h is held by RenderInline.cpp. On each call the renderer resolves its current context.
A detached handle cannot execute an operation. A missing required service triggers the same capability assertion as B4.

The 19 forwarding members retain their original signatures and virtual slots. The four class headers gain
private declarations and the corresponding friends. RenderText gains one bit in its existing bit field
(its size is unchanged) and RenderCombineText one private helper. No other field changed.
The virtual calls to `createInlineFlowBox` and `computeMinMaxIntrinsicLogicalWidths` still dispatch to overrides.
The SVG list resolves services through its RenderSVGInlineText argument. Destruction, unlinking and selection
cleanup stay in the tree. The clients own no renderer data.

### Text in a tree with no layout engine

[G5-design.md](../G5-design.md) requires that a tree can be created and edited with no layout engine. Two
things text does on main at once need one: the glyph measurement that follows its first style, and the font
fit of combined vertical text after a style change or an edit. In a tree that has never had a layout service
the tree half only records that this work is owed.

- RenderText sets `m_hasPendingGlyphMeasurement` when its first style arrives. Replacing the rendered text
  clears the bit, in the same place where main discards the result of that measurement.
- RenderCombineText sets its existing `m_needsFontUpdate` bit and does not fit.
- The two line updates after a text change are skipped, because a block has lines only once a layout
  service has built them.

`layoutServiceNeverInstalled()` in InlineRendererStageState.h is the test. It is false from the moment a
layout service is installed, and stays false after a detach. With layout present from the start nothing is
ever owed, and style changes and edits measure and fit at once, as on main.

The integrated client's `resolvePendingTextLayoutWork` is the one place that does owed work. It runs the
glyph measurement for the current text if the bit is set, then the font fit if that is pending. The fit
clears its own bit before it measures, so the `width()` calls it makes do not come back to it. It is called

- at the start of every text operation of the layout client, so a direct query such as `maxLogicalWidth()`
  or `width()` answers for the fitted text,
- by BoxTreeUpdater before `createLayoutBox` and `updateContent` copy the text and the combined flag,
  which includes the first box made for intrinsic sizing,
- by RenderBlockFlow's inline layout (B4, `markInlineContentDirtyForLayout`) before it reads and clears a
  text child's dirty bits. A fit that combines calls `setNeedsLayout()`, and the same pass consumes it.

`RenderCombineText::combineTextIfNeeded()` forwards to the same operation. Apart from the one call above,
RenderBlockFlowLayout.cpp is main's text, including its `combineTextIfNeeded()` calls.

A fit can replace several characters with one after a caller chose a range from the old length. The
`width()` overload that takes a font requires a range inside the text, so the client clips the range to the
fitted text first, as the other overload does in its own body. The moved bodies are untouched.

RenderTreeBuilder keeps main's order of box creation and first style notification. Its one addition:
text whose tree has never had a layout service does not join a block's existing lines. The block drops
them and rebuilds every box in its next layout, when the layout service fits the text first. This can
only happen when a renderer sits in a tree-only context under a block of another context, which the
plumbing test sets up on purpose; a tree with no layout engine has no lines.

Explicit layout calls without a service, a missing family on an installed service and calls after
detachment still fail the capability check.

The three RenderInline geometry guards read the stored pointer through `RenderObject::layoutBox()`.
They only check for a missing box, so they do not need A2's conversion to a Layout::ElementBox.

Four more layout operations cover the points where tree methods used layout directly.

- `cachedPaintOffset` reads RenderLayoutState for the root-relative fast path of `mapLocalToContainer`.
  The layer offset, transform and ordinary coordinate mapping remain in the tree.
- `updateLineStyle` updates an existing layout box under the original style-change condition.
- `invalidateLineLayout` finds the block and invalidates its existing lines after a rendered
  text update.
- `updateTextContent` finds the block and checks for existing lines before attempting an
  incremental edit. It preserves the offset and old length from `setTextWithOffset` and
  invalidates the lines if required or if the update fails.

No I1 source calls the glyph display-list cache directly. P0 installs the removal hook for modern display boxes
in G5IntegratedStageRegistration.cpp. The legacy box destructor in I2 still calls G6's removal function. Keeping
that removal at destruction avoids a second notification when an I1 list unlinks a live box.

## Verification

Everything below was rerun on the final tree (the commits after `114e429e`), unless it says otherwise.

- Compared every definition in the eight new layout and paint files with its original in `ea5834e8`, after
  removing the Implementation suffix and ignoring blank lines and trailing spaces. All 32 match: the 24 moved
  member definitions, seven file-local helpers and the trailing-space template. Only the two integrated
  client classes and their installers are new text in those files.
- Checked all 19 forwarders against the private definitions. The tree header RenderTextInlines.h no longer
  references a layout helper.
- `margen_g5_plumbing` gained `checkTreeOnlyTextAttachment`. It attaches and edits plain and combined
  vertical text in a context with no layout service and checks that nothing was measured or fitted. It then
  installs the layout family late and compares with text that had layout from the start:
  the measurement flags, each direct query on a fresh renderer for `12` (both character indices, where the
  last non-space index must be zero, both punctuation widths, minimum, maximum and trimmed intrinsic widths
  and both `width()` overloads), intrinsic sizing as the first use, page layout as the first use (the
  renderer must end clean), and a block that already has lines, which receives a child with layout and
  then a tree-only child. After each layout it checks the content and the combined flag of the layout boxes.
  The test compiles (see the syntax checks) but **has not been run**: it needs a built engine.
- `python3 scripts/check-one-owner.py` found 8,610 native files, none in more than one crate. All 2,119
  translation units match the partition check. `python3 scripts/check-doc-links.py` found no broken link in 135 files.
- `margen-build` on all 24 workspace crates reported build=OK and test=OK for every crate, 490 tests in
  total, the same as H. The svgdom build compiles the three changed class headers. The new translation units
  still compile into the engine, not into a crate.
- `scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore webkit/Source/Margen`
  checked 3,186 translation units, up from 3,179 at H, with zero new
  failures. The seven baseline failures are SnapshotSerialize, InsertListCommand, FrameDestructionObserver,
  LocalFrame, MarkedText, RenderLayerFilters and RenderView.
- `scripts/margen-vendor --syntax-check` passed on all 18 changed or new C++ sources, including the registrar,
  RenderTreeBuilder.cpp, LayoutIntegrationBoxTreeUpdater.cpp, B4's RenderBlockFlowLayout.cpp and the plumbing
  test. All eight changed or new headers passed with `-include config.h`; RenderCombineText.h additionally
  needs `-include RenderObjectInlines.h -include StyleComputedStyle+GettersInlines.h` for its existing node
  and font accessors. Seven sources also passed with assertions enabled (`-UNDEBUG -DASSERT_ENABLED=1`):
  RenderText.cpp, RenderCombineText.cpp, RenderTreeBuilder.cpp, LayoutIntegrationBoxTreeUpdater.cpp,
  RenderBlockFlowLayout.cpp, RenderTextLayout.cpp and g5_plumbing.cpp.

## G5 gates

Both `python3 scripts/g5-native-includes.py --self-test` and `python3 scripts/g5-audit-isolation.py --self-test`
reported GREEN. Plain `ownership()` still reports the 23 unclassified files listed in
[B4 results](b4-results.md). None belongs to I1.

On Depot, `scripts/margen-vendor --exec` supplied the configured tree. Its build context omits docs, so
the job read docs/cut from Git and marked the 23 unclassified inputs as p0/mixed in a temporary copy.
The include tool ran with `--build /cache/htmlcss --configured --report-only` for all packages.
The before column is the same scan of `ea5834e8`, taken when this package started. B4 stayed at 118
forbidden pairs across 13 files.

| Measure | Before | After |
|---|---:|---:|
| I1 files scanned | 25 | 33 |
| I1 mixed inputs | 25 | 0 |
| I1 forbidden file/header pairs | 291 | 222 |
| I1 layout pairs (L) | 221 | 139 |
| I1 backend pairs (B) | 70 | 83 |
| I1 hidden .cpp inputs | 0 | 0 |
| All packages, files scanned | 763 | 771 |
| All packages, mixed inputs | 428 | 403 |
| All packages, forbidden pairs | 4,363 | 4,298 |

The scan covers the candidate manifests and additional rendertree and boxlayout files. The three new paint files
are outside this count. The following table accounts for all I1 pairs. All scanned headers have zero pairs.

| Source | Before | After (L + B) |
|---|---:|---:|
| BreakablePositions | 0 | 1 + 0 |
| CounterNode | 54 | 0 + 0 |
| RenderCombineText | 6 | 0 + 5 |
| RenderCounter | 5 | 0 + 5 |
| RenderInline | 69 | 56 + 10 |
| RenderLineBoxList | 8 | 0 + 6 |
| RenderLineBreak | 34 | 27 + 7 |
| RenderQuote | 5 | 0 + 5 |
| RenderText | 72 | 31 + 8 |
| RenderTextFragment | 6 | 0 + 6 |
| RenderTextLineBoxes | 2 | 0 + 1 |
| TextBoxTrimmer | 30 | 24 + 7 |
| RenderCombineTextLayout | — | 0 + 6 |
| RenderInlineLayout | — | 0 + 9 |
| RenderLineBoxListLayout | — | 0 + 0 |
| RenderTextLayout | — | 0 + 7 |
| RenderTextLineBoxesLayout | — | 0 + 1 |

Dropping LayoutIntegrationLineLayout.h from CounterNode.cpp accounts for 54 removed pairs, and dropping it
from RenderText.cpp, which no longer calls the line layout, for another 30. RenderInline.cpp
drops direct includes of GraphicsContext, OutlinePainter and RenderLayoutState. RenderLineBoxList.cpp drops
PaintInfo. The new layout files add 23 B pairs through their header dependencies. Across I1, the B headers
are GraphicsContext, GraphicsContextState, GraphicsContextStateSaver, GraphicsLayerEnums, ImageBufferFormat,
FontCascadeSkiaInlines, GlyphDisplayListCacheRemoval, PaintInfo, PaintPhase, RegionContext and VisiblePosition.
The L headers (63 of them) cover inline iterators, layout boxes, line layout and its formatting context, plus
the two reclassified helper headers. The strict gate remains open.

## Object check

On Depot, compiled the 12 original I1 translation units, the eight new ones and A2's
RenderElementLayout.cpp individually with WebCore's configured flags. Compared each object's undefined
symbols with the externally defined strong symbols in each of the other stages using `nm -g`.

| From | To | Distinct symbols |
|---|---|---:|
| Tree | I1 layout or paint | 0 |
| RenderInline | A2 RenderElementLayout | 0 |
| Layout | I1 paint | 0 |
| Paint | I1 layout or tree | 0 |
| Layout | I1 tree | 7 |
| Registrar | Layout and paint | 1 each |

The seven tree symbols layout uses are public renderer members: `RenderText::setRenderedText`,
`originalText`, `maxLogicalWidth`, `containsOnlyCSSWhitespace` and `width`, `RenderInline::mayAffectLayout`
and `RenderLineBoxList::appendLineBox`.

RenderInline references eight `LayoutIntegration::LineLayout` symbols for line lookup, bounds and hit
testing. RenderText and RenderLineBreak have no `LineLayout` references: finding the block and updating
or invalidating its lines after a text change run in RenderTextLayout.cpp.
All three reference `Layout::Box::rareData`. RenderText also uses `Layout::Box::rendererForIntegration`
and `InlineDisplay::Content::lineEllipsis`. RenderText and RenderLineBreak both use
`LayoutIntegration::InlineContent::formattingContextRoot`. These are the line model dependencies
described in [G5 I1](../../STUBS.md#g5-i1-2026-12-18).

## Handoffs

- G5 inventory owner — add the 23 missing paths to G5-ownership.tsv and g5/p0-stages.tsv.
- R — G5-native-rendertree.sources still lists BreakablePositions and TextBoxTrimmer. Move both pairs to
  G5-native-boxlayout.sources. The scan currently counts each implementation's own header as L.
- I2 — reclassifying BreakablePositions.h exposes four additional L pairs in LegacyInlineTextBox.cpp,
  LegacyLineLayout.cpp, BreakingContext.h and LineBreaker.cpp. Keep the line breaking work in layout.
- I2, L3 and G6 — separate access to the published line model and finish the legacy cache removal hook.
- S1c — `SVGTextMetricsBuilder::initializeMeasurementWithTextRenderer` reads the cached simplified-measuring
  answer of a text renderer. Call `resolvePendingTextLayoutWork` first when that file is split, so that SVG text
  attached in a tree with no layout engine is measured before it is read (today the builder computes the
  answer itself when it is missing, as it does on main after any text edit).
- Integration — the full link gate, seam and byte measurements, plumbing and rendering comparisons require
  a built engine. This package used a configured tree and remote crate tests. No runtime parity result is claimed.
