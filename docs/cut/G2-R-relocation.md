# G2 R: relocation and classification

Package R of G2 (branch `g2-r`, author model Claude Sonnet 5.5, 2026-12-02). It moves the headers and sources that the css model, resload and the layers around them share into the directory of their layer, classifies every moved file, and makes the gate tooling classify by directory. Every move is a `git mv` with the same basename; the only content changes are the include fixes that a move needs (listed under "Content changes"). The complete path map is `docs/cut/G2-R-moves.tsv` (434 rows, old path, new path).

## What moved

| Step | From | To | Files |
|---|---|---|---|
| 1 | `rendering/style/**` (all 22 files that `G5-ownership.tsv` reserves for G2 R) | `style/values/` (RenderStyleConstants), `grid/` (GridSpan, GridArea), `borders/` (BorderData, BorderValue, CollapsedBorderValue), `outline/`, `align/` (StyleContentAlignmentData, StyleSelfAlignmentData), `anchor-position/` (PositionTryOrder), `lists/` (CounterDirectives), `size-adjust/` (AutosizeStatus) | 22 |
| 1 | `loader/ResourceLoaderOptions.h`, `loader/FetchOptions*.h` | `platform/network/` | 7 |
| 1 | `html/parser/NestingLevelIncrementer.h` | `platform/` | 1 |
| 2 | `svg/SVGPath{ByteStream,Utilities,Parser,Consumer,Builder,Source,StringViewSource,StringBuilder,ByteStreamBuilder,ByteStreamSource}`, `svg/SVGParserUtilities` | `css/values/shapes/path-data/` | 19 |
| 3 | `dom/QualifiedName.{h,cpp}`, `dom/QualifiedNameCache.{h,cpp}` | `platform/names/` (the webnames crate, O3) | 4 |
| 4 | `css/` CSSOM (typedom, deprecated-cssom, every `CSS*Rule`, `*Descriptors`, `CSSStyleSheet`, `CSSStyleDeclaration`, `MediaList`, `MediaQueryList`, `DOMMatrix*`, `StyleSheet*` ... with their IDL) | `dom/cssom/` (subdirectories `typedom/{color,numeric,transform}` and `deprecated-cssom/` kept) | 310 (213 headers and sources, 97 IDL) |
| 4 | `css/` font runtime (CSSFontFace, CSSFontFaceSet, CSSFontFaceSource, CSSFontSelector, CSSSegmentedFontFace, CSSCounterStyleRegistry, FontFace, FontFaceSet and IDL) | `style/fonts/` | 19 |
| 4 | `css/SelectorChecker*`, `css/SelectorFilter*` | `style/selectors/` | 5 |
| 4 | `css/MediaQueryMatcher*`, `css/query/{Generic,}MediaQueryEvaluator*`, `css/parser/SizesAttributeParser*` | `style/query/` | 8 |
| 4 | `css/FontLoadTimingOverride.h` (a Settings enum) | `dom/` | 1 |
| 4/5 | `css/FontLoadRequest.h` (the interface that resload implements and the font runtime holds) | `loader/cache/` | 1 |
| 5 | `loader/{DefaultResourceLoadPriority,ResourceLoadInfo,SubresourceIntegrity,LinkPreloadResourceClients}`, `css/ResourceRequester.{h,cpp}` | `loader/cache/` | 7 |
| 5 | `css/StyleEnvironment.h` | `style/` | 1 |
| 5 | `loader/cache/TrustedFonts.{h,cpp}` | `platform/` | 2 |
| page | the 19 `page/` value entries of the include allowlist | `dom/` (17 files: SettingsBase.h, DeprecatedGlobalSettings, LayoutMilestone, FocusDirection, FocusControllerTypes, PointerCharacteristics, ScrollBehavior.h, ScrollIntoViewOptions, ScrollToOptions, ActivityState, AutoplayPolicy, DisabledAdaptations, ConsoleTypes), `platform/network/` (FrameIdentifier, GlobalFrameIdentifier), `platform/` (ScrollingNodeID, ScrollingConstraints, ScrollingCoordinatorTypes), `rendering/` (ScrollSnapOffsetsInfo) | 27 |

`style/PseudoElementIdentifier.h` stays (a style value type); `LoadedFromOpaqueSource.h` and the other loading and security-policy value headers were moved by G1 Z-D; `page/ScrollBehavior.cpp` stays in `page/` (it reads `Element`, `RenderElement` and `ComputedStyle`, which a `dom/` file may not include). The style-side evaluation TUs of G2 P2 (`style/ContainerQueryEvaluator.*`, `style/*FeatureEvaluation.cpp`) stay in `style/` because G4 owns them.

### Directory classification after R

| Directory | Component |
|---|---|
| `css/` (without `css/scripts/`), `style/values/**`, `style/calc/**` | cssmodel; except `style/values/images/kinds/**` (style images) and the 80 `# style-only:` value files of the manifest, which stay style |
| `css/values/shapes/path-data/` | cssmodel (SVG path syntax that `path()` needs) |
| `platform/names/` | webnames (QualifiedName and its cache; the generated tables HTMLNames, SVGNames, ... stay generated, see `G2-webnames-sources.txt`) |
| `loader/cache/` | resload (the CachedResource family, its clients, `ResourceRequester`, `FontLoadRequest`, `SubresourceIntegrity` ...) |
| `platform/network/` | webdata (loading and security-policy values, fetch options, frame identifiers) |
| `dom/cssom/` | CSSOM (dom level, crate `domtree`) |
| `style/fonts/`, `style/selectors/`, `style/query/` | style (font runtime, selector matching, query evaluation) |

`docs/layers.txt` gains `webnames`, `cssmodel` and `resload` and drops the old `css` layer that sat above `dom`.

### Reclassified against the P0 draft

The draft regex of `g2classify.py` had taken two model files for CSSOM; they stay in `css/` and join the manifest: `CSSMarkup.{h,cpp}` (identifier and string serialization; 18 model files include it and `crates/cssparse` vendors the header) and `CSSCounterStyleDescriptors.{h,cpp}` (a plain struct held by the model file `CSSRegisteredCounterStyle`). So the CSSOM set is 211 headers and sources, not 213. `style/values/borders/BorderData.cpp` and `style/values/size-adjust/AutosizeStatus.cpp` (they build `Style::BorderImageData` and read `ComputedStyle`) are recorded as style-only, for G4 P10 to split.

## Content changes (include fixes that the moves needed)

- `SVGPathSegType.h` (new, path-data): the enum leaves `svg/SVGPathSeg.h`, which includes it; `SVGPathParser.h`, `SVGPathSource.h` and `SVGPathByteStreamBuilder.cpp` include it instead of the DOM class header.
- `SVGPathByteStream.h` no longer includes `SVGPropertyTraits.h`; `SVGParserUtilities.cpp` drops an unused `Document.h`.
- `SVGPathUtilities.cpp` is split: the string and `Path` conversions stay (path-data), the SVGPathSegList conversions, blending, traversal and absolute conversion move unchanged to the new `svg/SVGPathByteStreamOperations.cpp`.
- `SettingsBase.cpp` is split as its decision row required: `dom/SettingsBase.cpp` (allocator, defaults, getters, media type setters, `resetToConsistentState`) and the new `page/SettingsBasePageRuntime.cpp` (constructor, destructor, font family setters and every `*Changed` handler; they use `Page`, `LocalFrame`, `Chrome`, the loader and the render tree). Bodies are unchanged.
- `dom/cssom/CSSStyleSheetObservableArray.h` declares `TreeScope` (it had received it from a unified-source neighbour in `css/`).
- Wiring: include directories (CMake and `scripts/native/*.flags`; the flag files also gain `dom/csp` and `dom/editing`, which Z-D left out and which broke the G3 include scan), the IDL lists in `CMakeLists.txt`, `DerivedSources.make` and its xcfilelist, the SaferCPP expectation files, `PlatformCocoa.cmake`, `scripts/g7-closure.py`, the G2/G3/G7 manifests, the G1 allowlist and its decision record (rows removed for moved entries, destinations added for the Z1 rows, the new `loader/cache/` entries with rows), `crates/htmlparse` (vendored `QualifiedName.h`, same bytes).

## Gate tooling (additions)

- `g2-model-includes.py`: the model is derived from the directories above and the scan fails if `G2-cssmodel-sources.txt` differs from it; the violations that point into the relocated css components are reported on a separate line.
- `g2-gate.sh`: the generated name tables (`HTMLNames`, `SVGNames`, `XLinkNames`, `XMLNames`, `XMLNSNames`, `MathMLNames`) are the webnames crate and no longer count as foreign html/ and svg/ symbols (`--allow`). The css closure's own seams were not changed.
- `check-layer-includes.py`: `loader/cache/LinkPreloadResourceClients.h` replaces `loader/LinkPreloadResourceClients.h` in the G2 boundary list.

## Measurements

Base fcb5bed1 against the merged final tree (g2-r merged with the G7 P0A merge 8f7167ea). `scripts/g2-gate.sh --report-only`:

| | before | after |
|---|---|---|
| css seams (plain closure / after cuts) | 37 (4.20 MB / 4.01 MB) | **0** (4.19 MB / 4.19 MB) |
| resload seams (plain / after cuts) | 45 (22.54 MB / 2.71 MB) | 43 (22.56 MB / 2.67 MB) |
| model include scan, violating files / file-header pairs / distinct headers | 213 of 408 / 16,871 / 336 | 206 of 426 / 17,259 / 355 |
| the same, excluding the four relocated component directories | 213 / 16,871 / 336 | **204 / 16,017 / 307** |
| fully normalized to headers forbidden at base (expanded TU population) | 213 / 16,871 / 336 | **204 / 15,844 / 305** |
| violations into the relocated components (dom/cssom, style/fonts, style/selectors, style/query) | not counted (they were css/ files) | 1,242 pairs, 48 distinct headers |

The 16,017 figure excludes the four relocated component directories (`dom/cssom`, `style/fonts`, `style/selectors`, `style/query`); it is not the base forbidden set. Fully normalizing header classification to the base also removes 148 pairs into `loader/cache/ResourceRequester.h` and 25 into `dom/FontLoadTimingOverride.h`, both formerly permitted under `css/`, yielding **204 files / 15,844 pairs / 305 headers** over the expanded 426-TU population. On shared TUs, mapping both source and header paths back gives zero new pairs into headers forbidden at base; the 169 apparent additions are ResourceRequester (144) and FontLoadTimingOverride (25).

The 37 starting css seams were exactly the S9 to S11 couplings (14 QualifiedName, 13 SVG path data, 10 `rendering/style` values); all are gone. The model manifest grew by 18 TUs (8 relocated value files, 8 path-data files, CSSMarkup, CSSCounterStyleDescriptors), so 426 TUs are scanned against 408. The last row is what the relocation made visible, not new coupling: model files that include CSSOM wrappers, selector matching or query evaluation headers were invisible while those files sat in `css/`. The largest groups are for G2 Z: the typedom value headers (151 files, reached through `deprecated-cssom/`, the model's `createDeprecatedCSSOMWrapper` family), `SelectorChecker.h` and `SelectorFilter.h` (146 each) and `GenericMediaQueryEvaluator.h` (146), and the 33 `CSS*Rule.h` wrappers that `StyleRule.cpp` includes for `createCSSOMWrapper`. `scripts/g1-gate.sh` exits 0: PAGE cuts 0/0/0/0, include gate 217 objects and 0 violations, G2 boundary 10 pairs into 7 headers (unchanged). The STOP counts of dom, style and render rise by one (`CachedResourceHandleBase` 203 to 204, 201 to 202): `CachedSVGDocumentReference::~CachedSVGDocumentReference` reaches the handle destructor directly instead of through `CachedResource::removeClient`, which is a bundle-composition inlining difference at the resload boundary, not a new reference.

## Handoffs and notes

- **G5** (`docs/cut/G5-ownership.tsv`, `docs/cut/g5/*`): not edited. Their rows still name `rendering/style/**` (22 files, owner G2-R); G5 R applies `G2-R-moves.tsv`. `rendering/ScrollSnapOffsetsInfo.{h,cpp}` are new files in `rendering/` that need an owner row.
- **G4**: the `style/values/**` destinations of the 22 value files, `style/fonts`, `style/selectors`, `style/query` and `style/StyleEnvironment.h` are new locations; `AutosizeStatus.cpp` and `BorderData.cpp` are the residual style-only bodies of P10.
- **G3**: `QualifiedName*` and the path-data files left `G3-domtree-sources.txt` and `G3-svgdom-sources.txt`. The review corrections add all 328 incoming DOM-owned files (including all 310 CSSOM files, 101 CSSOM TUs), `dom/SettingsBase.*` and the other page-to-DOM moves to domtree, restore `svg/SVGPathByteStreamOperations.cpp` to svgdom, and remove `platform/NestingLevelIncrementer.h` from markdom. `scripts/g3-gate.sh` lists the name tables as webnames but not `QualifiedName`/`QualifiedNameCache`; its WEBNAMES regex should name them.
- The review correction resolves the inherited layer-order conflict in `docs/CUT-PLAN.md`, preserving the G6 lower layers and G7 compose/facade ordering and sibling accessibility rule.
- Builds: `ccache` can serve a `.d` record with the old header paths for a bundle whose content did not change, which the fail-closed include gate reports as a stale record (17 objects after the moves). Rebuilding those objects with `CCACHE_DISABLE=1` fixes it; the final tree has none.

## PR #36 review corrections

The allowlist diff is not removal-only: it rewrites `loader/DefaultResourceLoadPriority.h`, `loader/ResourceLoadInfo.h` and `loader/SubresourceIntegrity.h` to `loader/cache/`, and adds `loader/cache/ResourceRequester.h` and `loader/cache/FontLoadRequest.h`. The latter two previously lived outside the loader/page include boundary under `css/`; their abstract-interface/resload decision rows preserve permitted dependencies after relocation. No page-runtime header or wildcard expansion is added.


Ownership reconciliation removes 39 relocated lower-layer entries from pagerun and adds `page/SettingsBasePageRuntime.cpp`; no R-moved entries remain in axtree. The 35 incoming style-owned files go to the existing G4 cssstyle manifest. Platform, render and resload destinations have no corresponding extraction manifest yet and remain unlisted; cssmodel and webnames destinations retain their G2 manifests. An audit of all 434 TSV mappings finds existing destinations and no duplicate moved-file owners; every explicit G7 manifest path exists. No engine code, tests, golden lists or gate/check logic changes in these corrections.

Measured with `source ~/g1env.sh` on the existing full `build/g1` tree. Before/after G7 driver logs and its embedded `g7-includes.py --report-only` scan are preserved under `build/pr36-review-before/` and `build/pr36-review-after/`. Both `scripts/g7-gate.sh --report-only` runs exit 0 with no missing-file errors. The pre-edit standalone `scripts/g3-dom-includes.py --report-only` and post-edit `scripts/g3-gate.sh --report-only` (including the full G3 include scan) also exit 0 with no missing-file errors. Report-only success does **not** make either strict gate GREEN.

| Include inventory | Before: violating / scanned TUs; pairs; distinct headers | After: violating / scanned TUs; pairs; distinct headers |
|---|---|---|
| G3 domtree | 273 / 337; 11,187; 432 | 315 / 442; 11,711; 435 |
| G3 markdom | 15 / 17; 295; 33 | 15 / 17; 295; 33 |

The DOM surface is intentionally larger: domtree now covers 442 TUs instead of 337, including 101 CSSOM TUs and four incoming page-to-DOM TUs. The larger include count exposes existing dependencies that the incomplete manifest omitted; it is not evidence of new runtime coupling. IDL inputs are inventoried too; the per-TU scanner selects only `.cpp` files. Markdom stays at 17 TUs. The SVG runtime split is inventoried in svgdom (the G3 include scanner measures domtree and markdom only).

| G7 component | Before: violating / scanned TUs; pairs | After: violating / scanned TUs; pairs |
|---|---|---|
| margen | 4 / 6; 1,096 | 4 / 6; 1,096 |
| pagerun | 170 / 243; 804 | 169 / 235; 805 |
| margen-tools | 5 / 6; 6 | 5 / 6; 6 |
| pageview | 1 / 6; 1 | 1 / 6; 1 |
| docshot | 1 / 2; 36 | 1 / 2; 19 |
| axtree | 53 / 59; 1,451 | 52 / 59; 648 |
| paintcompose | 15 / 15; 239 | 12 / 15; 15 |
| stylecompose | 7 / 7; 92 | 5 / 7; 5 |

G7 before total: 256 / 344 configured TUs; 3,725 file/header pairs.

G7 after total: 249 / 336 configured TUs; 2,595 file/header pairs.

G7 link counts are unchanged: pagerun own/transitive 92/217, axtree 71/171, docshot 0/109, paintcompose 10/217; facade inventory 7 and GPU 305. G3 link measurements are domtree 835 seams / 15.55 MB above boundary, markdom 853 / 15.80 MB, svgdom 163 / 10.08 MB (after cuts 4.79 / 5.54 / 4.09 MB). Both gates remain RED for existing couplings and bounds; G7 also reports unavailable native archive evidence for cssparse/htmlparse/margen-wtf and unmapped lower-layer TUs, with zero duplicate crate TUs, duplicate symbols or multiply owned linked TUs.
