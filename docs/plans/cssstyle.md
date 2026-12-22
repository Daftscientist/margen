# Plan: `cssstyle`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

## Purpose

Owns WebCore style resolution below the render tree: selector matching and cascade (ElementRuleCollector, RuleSet*, PropertyCascade), style building and adjustment (Builder/BuilderState/Adjuster and the CSSValue to Style value conversions), ComputedStyle storage, comparison and StyleDifference, scope invalidation, media/container/conditional query evaluation, @font-face font selection (CSSFontSelector), renderer-free image descriptors, computed-value serialization, interpolation arithmetic and the renderer-free StyleTheme (Adwaita). It takes a domtree Document plus explicit viewport, container, anchor and theme facts, and returns computed-style handles and values. It must not reach Render*, Layout::, stylecompose or the page runtime.

## Depends on

- margen-wtf
- cssparse
- domtree
- resload (does not exist yet: loader/cache CachedImage/CachedFont/ResourceRequester/CachedResourceSlot)
- textshape (does not exist yet, G6: FontCache/FontCascade/SystemFontDatabase)
- gfxtypes (does not exist yet, G6 D2: Color/geometry/TransformationMatrix definitions)
- margen-build (build-dependency)

## Where its code comes from

- webkit/Source/WebCore/style/*.cpp|*.h (top level), except style/StyleExtractor.{h,cpp}. That is the upper compatibility class (ledger T-P5-extractor), and its header includes stylecompose/StyleUsedValueExtractor.h
- webkit/Source/WebCore/style/conversion/** (113 TUs, none vendored by cssparse)
- webkit/Source/WebCore/style/computed/** (35 TUs)
- webkit/Source/WebCore/style/fonts/** (8 TUs plus fonts/CSSRegisteredCounterStyle.cpp, which no manifest lists today)
- webkit/Source/WebCore/style/query/** (5 TUs)
- webkit/Source/WebCore/style/theme/StyleThemeBackend.*, StyleThemeAdwaita.* (Adwaita only)
- webkit/Source/WebCore/style/values/** ONLY for the 80 TUs NOT already in scripts/native/cssparse.sources (cssparse compiles the other 166 style/values TUs and 5 style/calc TUs)
- Lower DOM-layer implementations that the G4 manifest leaves out: style/ElementStyleMembers.cpp, style/StyleCustomStyleResolvers{,+FormControls,+SVG,+TextControls}.cpp, style/StyleDOMServices.cpp plus the lower half of StyleDOMServices+ComputedStyle.cpp after the split, style/StyleSVGDOMServices.cpp after the split, style/StyleDOMInvalidationClient.cpp, style/StyleTheme.cpp
- dom/StyleEnvironment.h (already in the G4 manifest)
- Generated (build tree): WebCore/DerivedSources/{StyleBuilderGenerated.cpp, StyleChangedAnimatablePropertiesGenerated.cpp, StyleComputedStyleProperties.cpp + its +*Inlines.h headers, StyleExtractorGenerated.cpp, StyleInterpolationWrapperMap.cpp}

## Status before this plan

G4 (docs/cut/G4-design.md, G4-packages.md) is the gate for this crate. Merged: P0 #23, P3 #34, P4 #38, P6 #47, P7 #48, P1 #50, P9 #51, P2 #52, P11 #54, P11b #59, P5 #62, P8 #63, P10 #64 (git log on d03ba494). Not started: P12 (the crate), R (relocation and transitional-ledger removal) and Z (strict gate). The evidence:
- crates/cssstyle does not exist and is not in the Cargo.toml workspace members.
- scripts/native/cssstyle.{flags,sources} do not exist.
- scripts/vendor-crates.sh `all=(margen-wtf cssparse htmlparse domtree markdom svgdom)` has no cssstyle.
- scripts/g4-gate.sh:596 still records the failure 'P12 cssstyle ABI/root correspondence and real isolation not finalized'.

The last recorded measurement is the P10 final in G4-design.md:542, taken before G5 B2 merged, so it may have moved since: G4 core/wider 288/300 seams (one unknown owner each), whole-manifest includes 206/859 files / 522 file-header pairs / 54 forbidden headers, plain closure 21.85 MB, gate RED.

Transitional rows that R still has to remove (docs/cut/G4-transitional-entries.tsv): T-P0-theme, T-P3-scope, T-P4-anchor, T-P5-extractor, T-P6-computed, T-P8-image, T-P9-styleable, T-P9-animation-callers, T-P10-values, T-P11-tree, T-P11-updater, T-G7-bootstrap. These are upper (stylecompose/ or rendering/) definitions, so they do not block a lower crate whose source list excludes them.

The design manifest docs/cut/G4-cssstyle-sources.txt is a stale P0 freeze. All 861 entries exist, but 161 of its 462 .cpp are already compiled by cssparse. It also misses the 12 lower style TUs and the generated TUs listed above.

Neighbouring crates:
- G3: domtree, markdom and svgdom compile, but their test links fail with 203/205/203 undefined symbols (G3-design.md:1210-1213).
- G2: resload is "not a crate" (G3-design.md:1211; G4-design.md:540 'this checkout has no crates/support/resload').
- G6: textshape and gfxtypes do not exist as crates.

## Status, 2026-12-17 (cssstyle preparation, branch agent/cssstyle-prep)

The source-level cuts are done on main after the source-of-truth move (#71), the
style composer preparation (#75) and the margen-wtf base (#77). Lower style code (style/ outside style/values,
style/calc and StyleExtractor, wherever it lives: webkit/Source/WebCore/style or a
crate's native/Source/WebCore/style) now includes one header from rendering/ and none
from stylecompose/, page/, animation/ or layout/. Measured by resolving every
`#include` in those files to the engine directory that holds the header: 29 such
includes on main (13 animation/, 13 rendering/, 3 page/), 1 after. loader/ headers,
which belong to resload, went from 24 to 22. The touched files, every .cpp that
includes a touched header and the unified bundles that contain them were checked
with the remote syntax checker (scripts/margen-vendor --syntax-check-built --bundles):
193 of 195 pass. The two failures fail the same way on main: page/LocalFrameView.cpp
(LocalFrame inline functions not defined) and the platform bundle holding
RunLoopObserver.cpp (wtf/glib/ActivityObserver.h calls RunLoop functions that the
host-driven run loop of #76 no longer has).

Done, one commit each:

- Dead page-runtime and render includes: removed (ViewTimeline.h, RenderView.h,
  NodeRenderStyle.h, RenderElement.h, and the APP_BOUND_DOMAINS branch with its page
  and frame loader includes). InspectorCSSOMWrappers removed as dead code, including
  its header in crates/svgdom.
- Text-control resolvers reach RenderTheme/RenderBlock: cut. The date placeholder
  colour comes from the existing DOMRenderLayer::formControlTheme() interface instead
  of a new StyleTheme operation (docs/DECISIONS.md).
- Custom property registration walks the animation runtime: cut through
  DOMAnimationLayer::customPropertyRegistrationDidChange() (crates/domtree).
- Pure render data headers under rendering/: cut. PaintBehavior.h and
  StylePaginationMode.h are new headers in crates/svgdom, next to the rendering/
  headers that include them.
- Keyframe resolution fills an animation-runtime container: cut.
  Style::ResolvedKeyframes (style/StyleResolvedKeyframes.{h,cpp}, in webkit/: no crate
  includes it yet); animation/BlendingKeyframes derives from it.
- Animation data headers: cut. platform/animation/AnimationDataTypes.h is new in
  crates/svgdom (WebAnimationTypes.h and PropertyCascade.h there include it);
  KeyframeInterpolation, AnimationMalloc and CompositeOperationParsing moved to
  webkit/Source/WebCore/platform/animation/.
- DOM style layer reaches stylecompose: done by the style composer preparation (#75)
  with StyleComputedValueProvider, before this branch was rebased. This branch's own
  version of that cut (a UsedValueServices interface) was dropped in the rebase.

What remains, and why:

- Resource model (loader/cache, 22 includes) and font backend (FontCache,
  FontCascade): wait for the resload and textshape crates, which do not exist yet.
- Generated UA stylesheet data: belongs in domtree; moving it is a domtree change.
- Theme installation bootstrap, the cssstyle source list and the crate itself
  (Cargo.toml, build.rs, shim, tests): wait for resload, textshape and gfxtypes, which
  cssstyle needs to link. crates/cssstyle is not created.
- style/StyleScope.h includes rendering/anchors/G4AnchorGeometry.h (found by the
  same include scan, not in the list above), because Style::DocumentScope stores the
  anchor maps, which hold render-object pointers (transitional row T-P4-anchor). It
  needs those maps moved to the render side.
- platform/animation/KeyframeInterpolation.cpp includes animation/WebAnimationTime.h
  (its header only declares the class), an include from platform/ up into animation/.
  WebAnimationTime is plain data and can move to platform/animation/ once the
  animtimeline preparation, which edits WebAnimationTime.cpp now, has merged.
- The plumbing assertion that getComputedStyle still returns a used width with the
  composer installed (First task, step 1c) belongs to #75's provider, and the plumbing
  targets are outside this work item.
- docs/cut/G4-cssstyle-sources.txt (read-only here) still lists
  style/InspectorCSSOMWrappers.cpp, which is deleted.

Crate builds (margen-build, 2026-12-17, on main at #77 and on this branch, same
results): margen-wtf 16 tests pass, cssparse 18, htmlparse 8, rendertree 16, docshot
36; domtree, markdom and svgdom build, and their test binaries fail to link on main and
on this branch with the same 197, 199 and 197 undefined symbols (resource, settings and
layout code that no crate has yet).

## Status, 2026-12-17 (the crate, first part, branch agent/cssstyle-crate)

`crates/cssstyle` exists, builds and passes its tests on its own (`margen-build`, all 20 crates green with the same
counts as before for the others). The decisions are in [DECISIONS.md](../DECISIONS.md) ("The cssstyle crate resolves
style without a renderer"), the limits in [STUBS.md](../STUBS.md) ("cssstyle"), the crate's description in its
[README](../../crates/cssstyle/README.md). In short:

- All of `webkit/Source/WebCore/style` (426 files, 311 translation units) is in the crate, with the 5 generated
  translation units, the Adwaita theme, the animation helpers and the cached font and resource slot code. No
  `scripts/native/*.sources` or vendoring step: since #71 the crates are the source, so the files were git-moved and
  `native/sources.txt`, `forwarding.tsv` and `PROVENANCE.tsv` written. `check-one-owner.py` passes.
- The DOM style layer registers from the crate (`STYLE_LAYER`). Without the composer the layer drives documents itself
  (`RendererFreeDocumentUpdateDriver`), a document without a host can be given a viewport (`StyleStandaloneViewport`),
  and the colour media features read the screen through `StyleEnvironment`.
- Upward edges cut on the way: the anchor maps of `Style::DocumentScope` (T-P4-anchor), the platform screen functions,
  `Document::styleForElementIgnoringPendingStylesheets`, `supportsFirstLineAndLetterPseudoElement`, `CachedSVGFont`, and
  `WebAnimationTime.cpp` (the `KeyframeInterpolation` include noted above), plus four files that sat above their
  header's crate.
- Tests: `tests/style.rs` (12) and a doctest, through `computed_value(element, property)` and `set_viewport`.

What is left, in the order it is likely to be wanted:

1. `getComputedStyle` through the DOM. `StyleDOMServices`' `computed*` operations still forward to the composer's
   `StyleComputedValueProvider` and answer empty without it; step 1(c) of the first task (a lower default built on
   `ComputedStyleSerializer`, the composer keeping used values) is not done. The Rust API calls the serializer directly.
2. More environment facts in `set_viewport`: colour scheme (`prefers-color-scheme`), print media, page zoom and device
   pixel ratio. They go into `Style::StandaloneViewport` and `StandaloneStyleEnvironment`.
3. The tests of "Tests to add" not written yet: pseudo-elements, `@layer`, `@property`, container query absence, the
   Adwaita system colours, computed style equality and difference, interpolation, image descriptors, several
   documents, selector invalidation records, and an isolation check. `engine-tests` does not link `cssstyle` yet.
4. The conversions from style values to paint objects (`ToPlatform` for `blur()` and `drop-shadow()`,
   `createPlatformGradient`, and the other filter functions in `cssparse`) call the paint layer in `webkit/`. They are
   unreachable from the crate's API (STUBS.md) and move with the paint layer's crate.
5. Precise style invalidation for documents without a render tree, instead of dropping the cached styles on a tree
   version change; CSSOM-only rule edits are not seen until then.
6. Style sheets inserted before the style layer is registered are lost; `domtree` could keep the candidates.

Items 1, 2 and 5 are done since; the next section has the list as it stands.

## Status, 2026-12-22 (the live CSSOM, branch agent/cssom-live)

The CSS object model works on the crate's own engine, through WebKit's own objects. The decisions are in
[DECISIONS.md](../DECISIONS.md) ("cssstyle: the live CSSOM without a render tree"), the limits in
[STUBS.md](../STUBS.md) ("cssstyle: the CSSOM"), the API in the crate's [README](../../crates/cssstyle/README.md).

- `getComputedStyle()` through the DOM (item 1 above). `StyleDOMServices` answers its `computed*` operations from the
  computed style, with `Style::ComputedStyleSerializer`, when no composer provider is installed; with one (the
  integrated engine) it still forwards, so used values stay the composer's. `CSSComputedStyleDeclaration` and
  `computedStyleMap()` work unchanged on top. No new file: the code is in `StyleDOMServices.cpp`.
- `matchMedia()` change events. `Style::setStandaloneViewport` evaluates the document's media query lists after it
  drops the styles, so listeners fire on resize, colour scheme, media type, zoom and pixel ratio changes.
- The crate's C functions and Rust API (`cssstyle::cssom`) hand out WebCore's objects as owning handles: style sheets
  (`document.styleSheets`, `new CSSStyleSheet()`, `replaceSync`, `adoptedStyleSheets`), rules of every kind with their
  parts, declaration blocks, computed and typed values, `matchMedia()` with listeners, and the `CSS` namespace. They
  take the prefix `margen_cssstyle_`, which no generated binding produces, so they can link beside the generated
  `cssom` group. The names follow the `Window` design of BINDINGS.md; the free functions become its methods once
  `Window` and `Document` exist.
- Tests: `tests/computed.rs` (7), `tests/sheets.rs` (8) and `tests/conditional.rs` (11) beside the earlier
  `cssom.rs`, `environment.rs` and `style.rs`, and a doctest of the `cssom` module: 60 in all. Of "Tests to add",
  pseudo-elements, `@layer`, `@property` and container query absence are covered (a size query does not match; whether
  it evaluates as unknown is not visible from the CSSOM).

What is left, in the order it is likely to be wanted:

1. The web-platform-tests areas `cssom`, `css-conditional`, `css-variables` and `mediaqueries` in the engine job, with
   a baseline. The lists are in `scripts/verify/` (outside this crate); `css-cascade` is there already.
2. `Window` and `Document` objects for the public API, and `attachShadow()` in the Rust API (shadow roots work in the
   C functions).
3. `CSSStyleSheet.replace()` and `@import`, once scripts and fetching on the `Window` exist (DECISIONS, 2026-12-21).
4. Container size queries, which need layout.
5. The rest of the list above: items 3, 4 and 6, and precise invalidation in place of dropping cached styles.

## Dependencies to cut

### DOM style layer implementation reaches stylecompose

**Evidence.** style/StyleDOMServices+ComputedStyle.cpp:15,22-29,74,105 (StyleCompose::StyleUsedValueExtractor, updateStyleIfNeededForProperty); style/StyleSVGDOMServices.cpp:19,105. registerStyleLayer() (StyleDOMServices.cpp:517) installs one vtable whose computed* virtuals live in the +ComputedStyle TU, so cssstyle cannot vendor the layer without the upper extractor.

**Cut.** The lower StyleDOMServices answers computedPropertyValue*/computedCustomProperty* through Style::ComputedStyleSerializer (the P5 lower successor). Add stylecompose/StyleUsedValueDOMServices.{h,cpp}, which derives from it, overrides only the layout-dependent operations with StyleUsedValueExtractor, and is registered by initializeG4StyleServices() over the lower default. Apply the same split to StyleSVGDOMServices::propertyValueSerialization. Integrated behaviour stays identical; the plumbing targets check it.

### Text-control custom style resolvers reach RenderTheme/RenderBlock

**Evidence.** style/StyleCustomStyleResolvers+TextControls.cpp:19-21 (PlatformRenderTheme.h, RenderBlock.h, RenderTheme.h), :72/:108/:128 RenderTheme::singleton().adjustTextControlInner*Style, :223 RenderBlock::constructTextRun, :241 RenderTheme::singleton().datePlaceholderTextColor

**Cut.** Call Style::defaultStyleTheme(): StyleTheme.h already declares adjustTextControlInner{Container,Placeholder,Text}Style (G4-design.md:189). Add datePlaceholderTextColor to StyleTheme/StyleThemeAdwaita, with RenderTheme forwarding down to it. Replace RenderBlock::constructTextRun with a free TextRun helper over the style and the string, placed in style/ or textshape.

### Custom property registration walks the animation runtime

**Evidence.** style/StyleCustomPropertyRegistry.cpp:34 KeyframeEffect.h, :41 WebAnimation.h, :184-188 WebAnimation::instances() -> keyframeEffect()->customPropertyRegistrationDidChange

**Cut.** Add a new dom/DOMAnimationLayer.h operation customPropertyRegistrationDidChange(Document&, const AtomString&) as a G3 P0b. The loop body moves into the animation layer implementation, and the null layer does nothing. This follows the pattern P9 used for viewportSizeDidChange/queryContainerDidChange.

### Keyframe resolution fills an animation-runtime container

**Evidence.** style/StyleResolver.cpp:33 includes BlendingKeyframes.h; Resolver::keyframeStylesForAnimation (StyleResolver.cpp:523ff) calls list.clear/insert/updatePropertiesMetadata. animation/BlendingKeyframes.cpp:25-45 includes CSSAnimation.h, KeyframeEffect.h, RenderObject.h.

**Cut.** Split the data container (keyframes vector, property metadata, keyframesName) into style/StyleResolvedKeyframes.{h,cpp}, which the resolver fills. animation/BlendingKeyframes keeps the KeyframeEffect/renderer parts and builds from the lower record. G3 owns animation/** and applies its side.

### Animation data headers included by lower style headers

**Evidence.** PropertyCascade.h, StyleInterpolation.h, StyleInterpolationContext.h and StyleChangedAnimatablePropertiesCustom.h include animation/WebAnimationTypes.h, which includes EventTarget.h and WebAnimationTime.h. StyleInterpolationWrappers.h includes animation/AnimationMalloc.h. StyleResolver.cpp includes CompositeOperationParsing.h. StyleBuilderCustom.h:62 includes ViewTimeline.h, which nothing in that file uses.

**Cut.** Delete the dead ViewTimeline.h include. Move the pure typedefs and enums (WebAnimationTypes/WebAnimationTime/AnimationMalloc/CompositeOperationParsing) to platform/animation/, which cssparse already vendors, or to style/values/animations. This is the G3/P9 relocation handoff recorded in G4-design.md (P9 'Remaining', P10 'G3/R handoff').

### Pure render data headers still under rendering/

**Evidence.** rendering/Pagination.h included by style/StyleResolveForDocument.cpp:45, style/computed/StyleComputedStyle.cpp:31, style/StyleAdjuster.cpp; rendering/PaintPhase.h included by style/StyleColorResolver.cpp:27,30 only for OptionSet<PaintBehavior> (StyleColorResolver.h:74,101-102)

**Cut.** Relocate Pagination (it already wraps PaginationValues.h) to style/values, and move the PaintBehavior enum to a lower header (platform/graphics, gfxtypes). Rendering keeps forwarding includes only until R.

### Dead page-runtime and render includes

**Evidence.** style/StyleScopeRuleSets.cpp:50-54 (DocumentPage.h, FrameLoader.h, LocalFrame.h, LocalFrameLoaderClient.h, Page.h) used only inside #if ENABLE(APP_BOUND_DOMAINS) at :136-146 (Apple-only). style/query/MediaQueryEvaluator.cpp:33 RenderView.h, style/query/SizesAttributeParser.cpp:49 RenderView.h and style/query/MediaQueryMatcher.cpp:30-31 NodeRenderStyle.h/RenderElement.h are included but not used.

**Cut.** Delete the includes. Delete the APP_BOUND_DOMAINS branch, or route it through a DocumentServices operation if the build ever enables that flag.

### Resource model has no crate

**Evidence.** loader/cache headers are included by style/StyleImageCreation.cpp, StylePendingResources.cpp, conversion/StyleFilterReference+Conversion.cpp, values/images/kinds/Style{Cached,Crossfade,Cursor,Filter,Multi}Image.{h,cpp}, fonts/CSSFontFace.cpp, CSSFontFaceSource.{h,cpp} and CSSFontSelector.{h,cpp}. domtree vendors these headers only, and its link misses 82 resload symbols (G3-design.md:1211).

**Cut.** Do not vendor resload TUs into cssstyle. Depend on a resload crate (links = margen_resload, built from docs/cut/G3-resload-boundary.txt) once it exists. Until then, record the missing symbols in the pending-link audit.

### Font backend (FontCache/FontCascade) belongs to G6 textshape

**Evidence.** The direct calls are style/fonts/CSSFontSelector.cpp:90,101,493,525; fonts/CSSFontFaceSource.cpp:194,216; fonts/CSSFontFace.cpp:830; fonts/CSSFontFaceSet.cpp:127 (FontCache::forCurrentThread). On top of those: StyleBuilderState.cpp:192, computed/StyleComputedStyleBase.cpp:219 and StyleResolveForDocument.cpp:106 (fontCascade().update); StyleBuilderCustom.h:645 and conversion/StyleFont{Weight,Family}+Conversion.cpp (SystemFontDatabase::singleton()). The listed files appear in docs/cut/G7-textshape-backend-sources.txt.

**Cut.** Make textshape a declared downward crate dependency; CSSFontSelector already implements the FontSelector interface that the font stack calls back. The isolation forbidden regex must allow FontCascade/FontCache only from textshape's units, as G4-design.md section 3 step 6 says.

### Generated UA stylesheet data has no single owner

**Evidence.** WebCore/DerivedSources/UserAgentStyleSheetsData.cpp is used by style/UserAgentStyle.cpp and style/theme/StyleThemeAdwaita.cpp. It is also used by html/HTMLElement.cpp, html/HTMLMeterElement.cpp, html/HTMLDetailsElement.cpp, html/shadow/SpatialImageControls.cpp and dom/ImageOverlay.cpp, and it is one of domtree's undefined symbols (G3-design.md:1212).

**Cut.** Compile the TU in the lowest consumer, domtree (scripts/native/domtree.sources plus a vendor-crates.sh regeneration). cssstyle reaches it through DEP_MARGEN_DOMTREE_ROOT. Compiling it in cssstyle would leave domtree with an upward reference.

### Theme installation bootstrap lives in stylecompose

**Evidence.** style/StyleTheme.cpp: defaultStyleTheme() RELEASE_ASSERTs that a theme is installed. The only installer is stylecompose/G4StyleServices.cpp (initializeG4StyleServices, which asserts the StyleThemeAdwaita singleton at :29-30).

**Cut.** The cssstyle shim calls Style::setDefaultStyleTheme(StyleThemeAdwaita::singleton()) at session or library initialisation, which is lower code only. stylecompose keeps installing the same singleton, so both paths agree.

### Source manifest drift and partition overlap

**Evidence.** docs/cut/G4-cssstyle-sources.txt (P0 freeze, 462 .cpp): 161 of them are in scripts/native/cssparse.sources (style/values/**, style/calc/**). It misses ElementStyleMembers.cpp, StyleCustomStyleResolvers*.cpp, StyleDOMServices*.cpp, StyleSVGDOMServices.cpp, StyleDOMInvalidationClient.cpp, StyleTheme.cpp, fonts/CSSRegisteredCounterStyle.cpp and the generated Style*Generated TUs. It still lists InspectorCSSOMWrappers.cpp, whose wrappers no code reads: getWrapperForRuleInSheets has no caller outside its own file.

**Cut.** Derive scripts/native/cssstyle.sources mechanically: the G4 manifest, minus cssparse.sources, minus compose/upper TUs, plus the lower DOM-layer TUs and generated TUs. Verify with g7-partition.py that each TU is in exactly one crate. Remove InspectorCSSOMWrappers from StyleResolver/ScopeRuleSets as dead code, to save size.

### Vendoring requires the configured engine build tree

**Evidence.** scripts/vendor-crates.sh needs build/htmlcss. extract-native.py runs -MM with the scripts/native/*.flags compiler line, and StyleBuilderGenerated.cpp and the other generated inputs exist only in that build tree.

**Cut.** Run extract-native on the old build container with --skip-vendored for margen-wtf, cssparse and domtree (and resload/textshape/gfxtypes once they exist). Longer term, generate the Style*Generated sources in build.rs from css/CSSProperties.json with process-css-properties.py, so re-vendoring no longer needs the build tree.

## Ready to start

Yes.

### Waits for

- A full `cargo test -p cssstyle` link: the domtree link fix the other team is doing. domtree's 203 undefined symbols (resload 82, gfxtypes/textshape/webdata 116, Settings::create(Page*) 5, G3-design.md:1210-1213) carry into every cssstyle test binary
- resload crate: loader/cache CachedImage/CachedFont/ResourceRequester/CachedResourceSlot definitions
- textshape crate (G6): FontCache, FontCascade, Font, SystemFontDatabase definitions
- gfxtypes crate (G6 D2): Color, TransformationMatrix and geometry definitions not already in cssparse
- Access to the configured engine build tree (build/htmlcss on the old build container) to run extract-native.py / vendor-crates.sh and to obtain the generated Style*Generated sources
- G3 owner commits for the dom/DOMAnimationLayer.h operation and the animation/ data-header and BlendingKeyframes splits (G4 file-ownership rule L2)

## First task

GOAL: make the lower style closure free of upper-layer dependencies at source level and create a crates/cssstyle that compiles from its vendored closure. Integrated parity must hold throughout.

Branch: main. Engine paths below are relative to webkit/Source/WebCore.

STEP 1: engine cuts. One logical commit each. After each, rebuild the six Margen targets and run scripts/check-quick.sh: ratchet GREEN, 0 lost golden tests, all plumbing targets pass. Run scripts/g4-style-includes.py --report-only before and after; counts must not go up.
(a) Delete dead includes:
- style/StyleBuilderCustom.h:62 ViewTimeline.h
- style/query/MediaQueryEvaluator.cpp:33 RenderView.h
- style/query/SizesAttributeParser.cpp:49 RenderView.h
- style/query/MediaQueryMatcher.cpp:30-31 NodeRenderStyle.h and RenderElement.h
- style/StyleScopeRuleSets.cpp:50-54. Also remove the ENABLE(APP_BOUND_DOMAINS) branch at :136-146 (Apple-only), keeping the #else body.
(b) style/StyleCustomStyleResolvers+TextControls.cpp:
- Replace RenderTheme::singleton() with Style::defaultStyleTheme(). StyleTheme already has adjustTextControlInner{Container,Placeholder,Text}Style.
- Add datePlaceholderTextColor(const Color&, const Color&) to style/StyleTheme.h and StyleThemeAdwaita (body moved from RenderTheme); RenderTheme forwards down to it.
- Replace RenderBlock::constructTextRun with a free helper outside rendering/.
- Drop the RenderBlock.h, RenderTheme.h and PlatformRenderTheme.h includes.
(c) Split the DOM style layer:
- StyleDOMServices computed* operations use Style::ComputedStyleSerializer, with no StyleCompose include.
- New stylecompose/StyleUsedValueDOMServices.{h,cpp} derives from StyleDOMServices and overrides the used-value operations with the existing StyleUsedValueExtractor bodies, unchanged.
- initializeG4StyleServices registers it, so integrated getComputedStyle is byte-identical.
- Do the same for StyleSVGDOMServices::propertyValueSerialization.
- Add a plumbing assertion that a layout-dependent property (width in px of a laid-out box) still returns the used value.
(d) StyleCustomPropertyRegistry::notifyAnimationsOfCustomPropertyRegistration (:181-191): call a new DOMAnimationLayer::customPropertyRegistrationDidChange(Document&, const AtomString&). This is a G3 P0b: send the exact patch to the G3 owner or commit it as a P0b commit per the shared-file rule. The null layer does nothing.
(e) Move Pagination.h and PaintPhase.h's PaintBehavior out of rendering/, into style/values and platform/graphics, keeping forwarding includes for render callers.
(f) Optional, if time allows: the Resolver::keyframeStylesForAnimation / BlendingKeyframes split into style/StyleResolvedKeyframes.

STEP 2: source list. Write scripts/native/cssstyle.sources as:
- docs/cut/G4-cssstyle-sources.txt .cpp entries,
- minus every TU in scripts/native/cssparse.sources (161 overlap),
- plus style/ElementStyleMembers.cpp, StyleCustomStyleResolvers{,+FormControls,+SVG,+TextControls}.cpp, StyleDOMServices.cpp, StyleDOMServices+ComputedStyle.cpp (lower half), StyleSVGDOMServices.cpp, StyleDOMInvalidationClient.cpp, StyleTheme.cpp, fonts/CSSRegisteredCounterStyle.cpp,
- plus build:WebCore/DerivedSources/{StyleBuilderGenerated,StyleChangedAnimatablePropertiesGenerated,StyleComputedStyleProperties,StyleExtractorGenerated,StyleInterpolationWrapperMap}.cpp.
Leave UserAgentStyleSheetsData.cpp to domtree. Write scripts/native/cssstyle.flags as a copy of domtree.flags. Add a cssstyle case to scripts/vendor-crates.sh with --skip-vendored crates/internal/margen-wtf crates/cssparse crates/domtree, and run it on the build container.

STEP 3: crate.
- crates/cssstyle/Cargo.toml: links = "margen_cssstyle"; deps margen-wtf, cssparse, domtree; build-deps margen-build, cc.
- build.rs: copy crates/domtree/build.rs, using Native::new().root(native).dep("margen_domtree").dep("margen_cssparse").dep("margen_wtf"), the same BUILDING_WebCore/SK_* defines and MARGEN_NATIVE_ONLY.
- shim/cssstyle_ffi.cpp, plain C ABI:
  - margen_style_init() calls Style::setDefaultStyleTheme(StyleThemeAdwaita::singleton()) and registerStyleLayer().
  - margen_style_set_viewport(doc, w, h, zoom, dark) goes through the document's lower DocumentEnvironmentStyleServices / DetachedStyleScopeInvalidationServices.
  - margen_style_computed_value(node, prop, len, out_len) goes through Element::resolveComputedStyle plus ComputedStyleSerializer.
  - margen_style_free_string.
- src/lib.rs: safe wrappers taking domtree handles.
- Add crates/cssstyle to the workspace members.

STEP 4: tests (crates/cssstyle/tests/resolve.rs). Cover resolve_inline_and_sheet, cascade_order, custom_properties, media_queries_explicit_facts, container_query_absence, theme_adwaita_colors and computed_serializer_document_free. Expected values come from the integrated engine (margen_snapshot or plumbing) and are recorded with their source.

DONE CRITERIA:
- `margen-build cssstyle` compiles every vendored TU in release and debug.
- `cargo test -p cssstyle` builds the test binaries. Linking must either pass or fail only on symbols defined by TUs in the pending lower crates: G3-resload-boundary.txt, the G6 textshape/gfxtypes manifests, and Settings::create. A committed script checks the linker's undefined-symbol list against those manifests and fails on any symbol from rendering/, layout/, stylecompose/, page/, loader runtime, editing/, accessibility/ or animation runtime.
- The integrated build and check-quick are GREEN with 0 lost golden tests.
- G4 core/wider seams and whole-manifest include violations are lower than 288/300 and 522 pairs.
- No test, golden list, tolerance or gate script is weakened.

The crate is complete (the final P12 Done) only when `margen-build cssstyle` passes including all new tests, after domtree links and the resload/textshape/gfxtypes crates exist.

## Tests to add

- resolve_inline_and_sheet: build a domtree Document (div, inline style attribute, <style> element) and resolve through Element::resolveComputedStyle with the lower StyleDOMServices layer; assert serialized computed color/display/font-size/margin; no Page, render tree or stylecompose symbol linked
- cascade_order: specificity, !important, @layer ordering, origin (UA vs author), inheritance and initial values
- custom_properties: var() substitution, fallback, @property registered syntax/initial value, guaranteed-invalid at computed-value time
- pseudo_elements: ::before/::after/::marker style resolution via the pseudo entry point
- media_queries_explicit_facts: width/height/orientation/prefers-color-scheme evaluated from explicit StyleViewportInputs through DocumentEnvironmentStyleServices / DetachedStyleScopeInvalidationServices
- container_query_absence: with DetachedStyleRenderFactsProvider, size features evaluate Unknown (not false); no renderer queried
- viewport_units: vw/vh/svh/dvh resolve from the supplied viewport facts and generation
- theme_adwaita_colors: system colors (Canvas, CanvasText, ButtonFace, Highlight, accent) and UA control styles equal the integrated StyleThemeAdwaita values
- computed_style_clone_equality_difference: clone, operator==, StyleDifference for color-only vs layout changes
- computed_serializer_document_free: Style::ComputedStyleSerializer::propertyValueSerialization on a standalone ComputedStyle (P5 renderer-free overload), including shorthand expansion
- interpolation_without_runtime: Interpolation::InputsClient blending of opacity, color and transform with a reference box and with nullopt (empty-size branch)
- image_descriptor_lifetime: a style with background-image: linear-gradient(...) and url(...) constructs, serializes and drops with no renderer or paint backend (the P8 contract)
- multi_document_lifetime: two Documents resolved and released in both orders, with every handle released through its exported drop function
- selector_invalidation: class/attribute change marks exactly the expected elements via the lower scope invalidation (DetachedStyleInvalidationClient records)
- isolation_symbols: scripts/check-isolation.sh cssstyle with a forbidden regex covering Render*, Layout::, LayoutIntegration::, InlineIterator::, StyleCompose::, RenderTreeUpdater, Page, LocalFrame, FrameLoader, AX*, Skia raster/GPU; deps margen-wtf margen-build cssparse domtree (+resload textshape gfxtypes); fail-closed: requires a test binary containing the shim roots
- doc-test in src/lib.rs showing resolve-css end to end (examples/resolve-css owned by G4 P12)

## Files outside the crate that change

- Cargo.toml (workspace members: add crates/cssstyle)
- Cargo.lock
- scripts/native/cssstyle.sources (new)
- scripts/native/cssstyle.flags (new, from scripts/native/domtree.flags)
- scripts/vendor-crates.sh (new cssstyle case: --skip-vendored crates/internal/margen-wtf crates/cssparse crates/domtree; add to all=())
- scripts/native/domtree.sources plus a domtree native re-vendor, if UserAgentStyleSheetsData.cpp moves to domtree
- docs/cut/G4-cssstyle-sources.txt (regenerate as the post-cut manifest)
- docs/cut/G4-isolation-evidence.md (new, P12 ownership)
- scripts/g4-gate.sh (P12 isolation status line :596 once real isolation exists)
- webkit/Source/WebCore/style/StyleDOMServices.{h,cpp}, style/StyleDOMServices+ComputedStyle.cpp, style/StyleSVGDOMServices.{h,cpp}
- webkit/Source/WebCore/stylecompose/StyleUsedValueDOMServices.{h,cpp} (new), stylecompose/G4StyleServices.cpp (register the upper layer)
- webkit/Source/WebCore/style/StyleCustomStyleResolvers+TextControls.cpp, style/StyleTheme.h, style/theme/StyleThemeAdwaita.{h,cpp}, rendering/RenderTheme.{h,cpp} (forward datePlaceholderTextColor down)
- webkit/Source/WebCore/style/StyleCustomPropertyRegistry.cpp, dom/DOMAnimationLayer.h, animation/DocumentAnimationLayer* (G3-owned; P0b)
- webkit/Source/WebCore/style/StyleResolver.{h,cpp}, animation/BlendingKeyframes.{h,cpp}, new style/StyleResolvedKeyframes.{h,cpp}
- webkit/Source/WebCore/style/StyleScopeRuleSets.cpp, style/query/MediaQueryEvaluator.cpp, style/query/SizesAttributeParser.cpp, style/query/MediaQueryMatcher.cpp, style/StyleBuilderCustom.h (dead includes)
- webkit/Source/WebCore/rendering/Pagination.h, rendering/PaintPhase.h (relocate data) and style/StyleColorResolver.{h,cpp}, style/StyleResolveForDocument.cpp, style/computed/StyleComputedStyle.cpp, style/StyleAdjuster.cpp
- webkit/Source/WebCore/animation/WebAnimationTypes.h, WebAnimationTime.h, AnimationMalloc.h, CompositeOperationParsing.h (G3 relocation)
- webkit/Source/WebCore/style/InspectorCSSOMWrappers.{h,cpp}, style/StyleResolver.h, style/StyleScopeRuleSets.{h,cpp} (dead-code removal)
- webkit/Source/WebCore/Sources.txt and Headers.cmake (P0b wiring for new/moved TUs)
- crates/cssparse/native and crates/svgdom/native (re-vendor if moved headers are in their closures; scripts/check-vendored-snapshots.py must stay clean)

## Risks

- Responsibility overlap with cssparse: cssparse already compiles 171 style/ TUs (166 style/values/**, 5 style/calc/**; scripts/native/cssparse.sources). Value types and conversions are split between two crates, any style value edit forces a cssparse re-vendor (P8 and P10 both did that), and a TU listed in both crates fails g7-partition.py.
- Overlap with stylecompose. G3-design section 3 and G4-packages.md:426 place the DOM-layer implementations (StyleDOMServices*) on the compose side, while this plan puts their lower half in cssstyle; the owners need to agree before the split. G4StyleServices/LiveDocumentStyleServices stay in stylecompose, so cssstyle needs its own theme and layer bootstrap.
- Overlap with rendertree: rendering/style-inputs/*, rendering/anchors/G4Anchor*, rendering/style-images/G4StyleImageClient and rendering/grid's G4GridPositionsResolver are style adapters living in render directories. They must go to rendertree or stylecompose, never into cssstyle.
- Dependency crates missing from the workspace: resload, textshape and gfxtypes do not exist (and neither do rendertree/boxlayout for downstream users). Until they do, `cargo test -p cssstyle` cannot link, the same state domtree, markdom and svgdom are in today.
- textshape brings the font stack (FontCache, HarfBuzz, fontconfig, possibly Skia font objects) into every cssstyle test binary. That inflates size, and the isolation forbidden regex has to tell textshape-owned font symbols apart from banned raster/GPU Skia symbols.
- UA stylesheet data (generated UserAgentStyleSheetsData.cpp) is wanted by both domtree html/ and cssstyle. Placing it wrongly creates either a duplicate definition or an upward domtree to cssstyle reference.
- Vendoring and generated sources depend on the configured build tree that exists only on the old build container. Re-vendor drift is caught by check-vendored-snapshots.py, but each cut touching shared headers also forces cssparse/domtree/svgdom re-vendors (svgdom already vendors 160 style headers).
- Process-wide singletons: Style::defaultStyleTheme RELEASE_ASSERTs a single installed theme, and the layer registry holds one style layer. The isolated cssstyle shim and an integrated composition must install the same objects, or the asserts fire when both run in one process.
- Renderer-free answers can differ legitimately from integrated getComputedStyle for layout-dependent properties (used widths, insets, grid tracks). Tests must assert computed values, never compare used values against the monolith.
- Gate numbers are stale: the last G4 measurement (288/300 seams, 522 include pairs) predates the G5 B2 merge at d03ba494, so the first package must re-baseline with scripts/g4-gate.sh --report-only before claiming any deltas.
- Several cuts edit files owned by other gates under the G4 L2 single-writer rule: G3 owns dom/ and animation/, G5 owns rendering/. They need P0b/handoff commits, which can serialize the work.

## Size

About 18 hours; about 320 C++ files.
