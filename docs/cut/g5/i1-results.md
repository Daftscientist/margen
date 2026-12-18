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
private declarations and the corresponding friends. No fields changed.
The virtual calls to `createInlineFlowBox` and `computeMinMaxIntrinsicLogicalWidths` still dispatch to overrides.
The SVG list resolves services through its RenderSVGInlineText argument. Destruction, unlinking and selection
cleanup stay in the tree. The clients own no renderer data.

Text can be attached and edited before the tree has a layout service. RenderText records
pending glyph measurement in a weak set keyed by renderer, so the flag survives rebinding and
does not keep a renderer alive. RenderCombineText keeps its existing `m_needsFontUpdate` bit.
With layout installed, style changes and edits still fit combined text immediately.

The integrated client's `resolvePendingTextLayoutWork` runs before every text operation. It
consumes the pending measurement flag, loads glyphs for the current text and runs any pending
font fit. Fitting clears its bit before it calls `width()` recursively. If fitting replaces
several characters with one, the client clips an explicit-font range supplied before the fit.
The original measurement bodies see the final text length.

- BoxTreeUpdater calls the same resolver before reading the combined flag or copying content,
  including when intrinsic sizing creates the first box.
- B4 calls it before checking and clearing the child's dirty flags. A successful fit calls
  `setNeedsLayout()` and the same pass consumes it.
- When a block already has lines, RenderTreeBuilder waits for the combined child's first style
  notification before incremental insertion. The layout service can then fit the text before
  the new box stores its combined flag. If the child is still bound to a tree-only context, the
  block discards its existing lines and rebuilds them after layout becomes available.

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

- Compared the moved definitions with `ea5834e8` after removing the Implementation suffix and ignoring blank
  lines and trailing spaces. All 24 moved member definitions match after the deferred combination fixes.
- Checked all 19 forwarders against the private definitions. The layout header uses the original
  trailing-space template body from `ea5834e8`. The tree header no longer references a layout helper.
- `margen_g5_plumbing` attaches and edits plain and vertical text in a context without layout.
  It installs the layout family late and checks the tab and measurement flags before box creation.
  Each direct query compares a fresh deferred renderer with an eager renderer for `12`. These
  checks cover both character indices, both punctuation widths, minimum, maximum and trimmed
  intrinsic widths and both `width()` overloads. The last non-space index must be zero.
  Separate checks cover intrinsic sizing and page layout as the first use. A nonempty vertical
  block receives an integrated child and then a tree-only child. The checks cover renderer
  dirtiness, box content and the combined flag on both existing and inserted boxes.
  The plumbing source passed syntax checking and awaits an integrated run.
- `python3 scripts/check-one-owner.py` found no duplicate among 8,610 native files. All 2,119 translation units
  match the partition check. The measurement header is included directly and requires no build registration.
- The review rerun of `margen-build` on all 24 workspace crates reported build=OK and test=OK for every crate,
  490 tests in total, matching H. The svgdom build exercises its header changes. The new translation units
  still compile into the engine.
- `scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore webkit/Source/Margen`
  checked 3,186 translation units after the plumbing test changes, up from 3,179 at H. It reported zero new
  failures and zero changed bundle memberships. The seven baseline failures were SnapshotSerialize,
  InsertListCommand, FrameDestructionObserver, LocalFrame, MarkedText, RenderLayerFilters and RenderView.
- `scripts/margen-vendor --syntax-check` passed on all 18 changed or new C++ sources, including the registrar and
  the plumbing test. All nine headers passed with the WebCore prelude. Standalone headers
  need `-include config.h`. RenderCombineText.h additionally needs `-include RenderObjectInlines.h
  -include StyleComputedStyle+GettersInlines.h` for the existing node and font accessors. The .cpp checks use
  their own includes. RenderBlockFlowLayout.cpp, RenderTextLayout.cpp and g5_plumbing.cpp also passed
  with assertions enabled (`-UNDEBUG -DASSERT_ENABLED=1`).

## G5 gates

Both `python3 scripts/g5-native-includes.py --self-test` and `python3 scripts/g5-audit-isolation.py --self-test`
reported GREEN. The candidate manifests contain 517 rendertree and 217 boxlayout inputs. Plain `ownership()`
still reports the 23 unclassified files listed in [B4 results](b4-results.md). None belongs to I1.

On Depot, `scripts/margen-vendor --exec` supplied the configured tree. Its build context omits docs, so
the job read docs/cut from Git and marked the 23 unclassified inputs as p0/mixed in a temporary copy.
The include tool ran with `--build /cache/htmlcss --configured --report-only` for all packages.
The before scan used `ea5834e8`. Rerunning the scan after the dispatch and dirty flag fixes reproduced
the counts below. B4 also stayed at 118 forbidden pairs across 13 files.

| Measure | Before | After |
|---|---:|---:|
| I1 files scanned | 25 | 33 |
| I1 mixed inputs | 25 | 0 |
| I1 forbidden file/header pairs | 291 | 252 |
| I1 layout pairs (L) | 221 | 169 |
| I1 backend pairs (B) | 70 | 83 |
| I1 hidden .cpp inputs | 0 | 0 |
| All packages, files scanned | 763 | 771 |
| All packages, mixed inputs | 428 | 403 |
| All packages, forbidden pairs | 4,363 | 4,328 |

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
| RenderText | 72 | 61 + 8 |
| RenderTextFragment | 6 | 0 + 6 |
| RenderTextLineBoxes | 2 | 0 + 1 |
| TextBoxTrimmer | 30 | 24 + 7 |
| RenderCombineTextLayout | — | 0 + 6 |
| RenderInlineLayout | — | 0 + 9 |
| RenderLineBoxListLayout | — | 0 + 0 |
| RenderTextLayout | — | 0 + 7 |
| RenderTextLineBoxesLayout | — | 0 + 1 |

Dropping LayoutIntegrationLineLayout.h from CounterNode.cpp accounts for 54 removed pairs. RenderInline.cpp
drops direct includes of GraphicsContext, OutlinePainter and RenderLayoutState. RenderLineBoxList.cpp drops
PaintInfo. The new layout files add 23 B pairs through their header dependencies. Across I1, the B headers
are GraphicsContext, GraphicsContextState, GraphicsContextStateSaver, GraphicsLayerEnums, ImageBufferFormat,
FontCascadeSkiaInlines, GlyphDisplayListCacheRemoval, PaintInfo, PaintPhase, RegionContext and VisiblePosition.
The L headers cover inline iterators, layout boxes, line layout and its formatting context, plus the two
reclassified helper headers. The strict gate remains open.

## Object check

On Depot, compiled the 12 original I1 translation units, the eight new ones and A2's
RenderElementLayout.cpp individually with WebCore's configured flags. Compared each object's undefined
symbols with the externally defined strong symbols in each of the other stages using `nm -g`.

| From | To | Distinct symbols |
|---|---|---:|
| Tree | I1 layout or paint | 0 |
| RenderInline | A2 RenderElementLayout | 0 |
| Layout | I1 paint | 0 |
| Paint | I1 layout | 0 |
| Layout | I1 tree | 8 |
| Registrar | Layout and paint | 1 each |

RenderInline references eight `LayoutIntegration::LineLayout` symbols for line lookup, bounds and hit
testing. RenderText and RenderLineBreak have no `LineLayout` references. Container lookup and
line invalidation for text edits now run in RenderTextLayout.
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
- Integration — the full link gate, seam and byte measurements, plumbing and rendering comparisons require
  a built engine. This package used a configured tree and remote crate tests. No runtime parity result is claimed.
