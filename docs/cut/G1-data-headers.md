# G1 data and model header classification (closing step Z1)

Base: `rust-workspace` 75183424 (P0, P4, P1, P6 and P2 merged). Author: Claude Sonnet 5.5. This record is the justification for every line that Z1 adds to `scripts/layer-includes-allow.txt` and for the `MODEL` set change in `scripts/check-layer-includes.py`. `python3 scripts/g1-include-entries.py --check-decisions docs/cut/G1-data-headers.md` verifies it against the gate.

## Why

About 5,000 of the 8,368 include-gate violations on rust-workspace came from headers that hold only values but live in `page/`, `loader/`, `editing/` or `accessibility/`. Lower-layer headers (`SecurityContext.h`, `ResourceLoaderOptions.h`, `CachedResource.h`, `SettingsBase.h`, `Position.h`, `Document.h`) include them, so every object that reaches those headers counted a violation for a value type. Allowlisting such a header does not hide a runtime dependency: the gate still reads the real Ninja dependencies and checks every allowed header transitively, so a header that pulls Page, LocalFrame, FrameLoader or an editor class in would still be reported, and the link gate (`g1-gate.sh`) is untouched.

## Rules

A header is **allow-data** when it holds only enums, structs, identifiers or value classes. Every page-runtime type in its declarations is an opaque forward declaration, and every include it makes is allowed or itself decided here.

A header is **allow-model** when it is a DOM-level model or an abstract interface (pure virtuals or default no-op virtuals, no state that belongs to a frame or page). Editing models are added to the gate's `MODEL` set instead of the allowlist.

A header is **not-data** when it contains runtime state or behaviour. It gets no allowlist entry; its owner (a P package or a Z item) removes the coupling. Headers that Z2 moves or removes (TextIndicator, DragActions, WheelEventTestMonitor, CookieJar, PagePasteboardContext), the CSP headers (Z4) and `AXTextStateChangeIntent.h` (P3 empties it) are recorded here and not allowlisted.

An allowed header may still have a `.cpp` whose bodies call the runtime. The include gate does not look at bodies, the link gate does. Such bodies are listed in the "runtime bodies" column and keep their owner (Z4 or Z5); the header being data does not clear them.

## Gate changes

- `MODEL` in `scripts/check-layer-includes.py`: `TextIteratorBehaviors` was a misspelling (the file is `TextIteratorBehavior.h`); `EditingBoundary` and `EditingInlines` were missing. P8 PR #6 asked for all three. The `.cpp` stems of those names do not exist, so no source changes layer.
- `load_allow()` is the allowlist parser that `main()` used inline; it is now a function so `scripts/g1-include-entries.py` imports it. Dependency reading, counting and the exit logic are unchanged.
- `scripts/layer-includes-allow.txt`: one new section starting at `# ---- Z1 data and model headers`, grouped by target crate, each group commented with a pointer to this file. No glob was added; every entry is one header path.
- Z-D (Z9) superseded the `MODEL` set: the models moved to `dom/editing/`, `dom/csp/` and `dom/`, the stem and prefix lists are deleted, and the allowlist keeps only headers that G2 relocates plus the P0 `page/` entries (see "Z-D relocation", "G2 boundary" and "Remaining allowlist entries" below). The gate reports the G2 resource boundary in its own section.

## Tool

`scripts/g1-include-entries.py` is a read-only report. For every non-forbidden file that the gate treats as lower layer (via the gate's own `lower_source()`), plus `platform/**` and allowlisted headers, it lists each direct `#include` of a forbidden header with `file:line`, the enclosing `#if` guard and the number of violation pairs that header causes in a `check-layer-includes.py` report.

```
python3 scripts/check-layer-includes.py --build build/g1 --report-only > build/z1-includes-before.txt
python3 scripts/g1-include-entries.py build/z1-includes-before.txt --by-header
python3 scripts/g1-include-entries.py build/z1-includes-before.txt --delta build/z1-includes-after.txt
python3 scripts/g1-include-entries.py --check-decisions docs/cut/G1-data-headers.md
```

## Target crates

The "target crate" column says where the header belongs after the crate split, so no header stays in `page/` or `loader/` by default. An allowlist entry is a G1 gate classification, not a final location. Crate names follow `docs/ARCHITECTURE-PHASE2.md`; `webdata`, `resload` and `htmlparse` placement are proposals for the lead to confirm.

| Crate | Meaning | Physical home |
|---|---|---|
| `webdata` | Value types of loading and security policy below `domtree` (no DOM, no runtime). `platform/network/ResourceRequestBase.h`, `ResourceResponseBase.h`, `BlobData.h` already include them, so the home is `platform/` | `platform/network/` |
| `domtree` | DOM-level security policy, editing models, Settings enums and abstract interfaces that the DOM holds | `dom/`, `dom/editing/` (Z9 relocation) |
| `cssmodel` | Abstract interface held by CSS values | `css/` |
| `rendertree` | Values and models over render objects and inline iterators | `rendering/` |
| `htmlparse` | Text decoding that depends only on the HTML meta charset parser | `html/parser/` |
| `resload` | The G2 resource boundary: the CachedResource family and its clients, which G2 inverts. These headers stay together with `CachedResource.h` | `loader/cache/` (crate root; relocation owner: G2, which moves the whole CachedResource family as one unit) |

Moves are `git mv` with the same basename, so includers do not change (the `<WebCore/X.h>` forwarding headers resolve by basename). They are not done in Z1: `Sources.txt`, `Headers.cmake` and the P3/P5/P7/P8 files are out of Z1's scope, and Z9 owns the relocation.

## Decisions

Columns: header; decision; reason; transitive `page/`, `loader/`, `editing/`, `accessibility/` includes through headers decided here (each is allowed); bodies in its `.cpp` that call the runtime; owner (not-data); target crate and physical move (allowed); violations before (objects that reached the header on rust-workspace, from `build/z1-includes-before.txt`).

| Header | Decision | Reason | Transitive includes | Runtime bodies in .cpp | Owner | Target crate and move | Violations before | Moved to (Z-D) |
|---|---|---|---|---|---|---|---|---|
| `loader/CrossOriginEmbedderPolicy.h` | allow-data | Value struct (two enum values, two reporting endpoint strings, encode/decode); `LocalFrame` and `ScriptExecutionContext` are forward declarations only. | CrossOriginEmbedderPolicyValue | none. `obtainCrossOriginEmbedderPolicy` (COEP.cpp:43) reads only `ScriptExecutionContext::settingsValues()`; the FrameLoader.h and LocalFrame.h includes (lines 29, 31) are unused. | - | webdata: `platform/network/` | 193 | `platform/network/CrossOriginEmbedderPolicy.h` |
| `loader/CrossOriginEmbedderPolicyValue.h` | allow-data | One enum and a constexpr array. | none | none (header only) | - | webdata: `platform/network/` | 193 | `platform/network/CrossOriginEmbedderPolicyValue.h` |
| `loader/CrossOriginOpenerPolicy.h` | allow-data | Value structs and enums plus pure policy functions over `ResourceResponse`, `SecurityOrigin` and `NavigationRequester`; `ContentSecurityPolicy*` is a forward declaration. | FrameLoaderTypes | none call Page/Frame. `computeResponseOriginAndCOOP` (COOP.cpp:116) and `doCrossOriginOpenerHandlingOfResponse` (:221) read `ContentSecurityPolicy::sandboxFlags()`: Z4. The LocalFrame.h and Page.h includes (lines 33, 35) are unused. | - | webdata: `platform/network/` | 193 | `platform/network/CrossOriginOpenerPolicy.h` |
| `loader/FrameLoaderTypes.h` | allow-data | Only enums (`PolicyAction`, `FrameLoadType`, `NavigationType`, ...); includes platform/network/FrameLoadState.h and platform/ProcessIdentifier.h. Included by platform/network/ResourceRequestBase.h. | none | none (header only) | - | webdata: `platform/network/` | 193 | `platform/network/FrameLoaderTypes.h` |
| `loader/IPAddressSpace.h` | allow-data | Enum plus constexpr rank helpers; `determineIPAddressSpace(URL)` is a pure URL classification. Included by platform/network/ResourceRequestBase.h, ResourceResponseBase.h. | none | none | - | webdata: `platform/network/` | 193 | `platform/network/IPAddressSpace.h` |
| `loader/LoadedFromOpaqueSource.h` | allow-data | Only enums, identifiers and constexpr helpers; includes only allowed or platform headers. | none | none (header only) | - | webdata: `platform/network/` | 193 | `platform/network/LoadedFromOpaqueSource.h` |
| `editing/FindOptions.h` | allow-data | One `OptionSet` enum. | none | none (header only) | - | domtree: `dom/editing/` (Z9 relocation group for editing models) | 191 | `dom/editing/FindOptions.h` |
| `loader/FetchIdentifier.h` | allow-data | Only enums, identifiers and constexpr helpers; includes only allowed or platform headers. | none | none (header only) | - | webdata: `platform/network/` | 183 | `platform/network/FetchIdentifier.h` |
| `loader/RequestPriority.h` | allow-data | Only enums, identifiers and constexpr helpers; includes only allowed or platform headers. | none | none (header only) | - | webdata: `platform/network/` | 183 | `platform/network/RequestPriority.h` |
| `page/csp/ContentSecurityPolicyResponseHeaders.h` | allow-data | Value class holding response header strings; `ContentSecurityPolicy` appears only as a `friend` forward declaration. The CSP object itself is Z4. | none | none (`ResourceResponse` header reads only) | - | webdata: `platform/network/` | 183 | `platform/network/ContentSecurityPolicyResponseHeaders.h` |
| `loader/LoaderMalloc.h` | allow-data | Only `DECLARE_ALLOCATOR_WITH_HEAP_IDENTIFIER(Loader)`, the allocator tag of loader types. | none | LoaderMalloc.cpp defines the allocator only; its LocalFrameLoaderClient.h include (line 29) is unused. | - | webdata: `platform/network/` | 181 | `platform/network/LoaderMalloc.h` |
| `loader/PolicyContainer.h` | allow-data | Plain struct of COEP, COOP, CSP response headers, referrer policy and IP address space; `addPolicyContainerHeaders` writes only a `ResourceResponse`. | CrossOriginEmbedderPolicy, CrossOriginEmbedderPolicyValue, CrossOriginOpenerPolicy, FrameLoaderTypes, IPAddressSpace, ContentSecurityPolicyResponseHeaders | none | - | webdata: `platform/network/` | 181 | `platform/network/PolicyContainer.h` |
| `loader/ResourceCryptographicDigest.h` | allow-data | Digest value struct, hash traits and parse helpers; no runtime type. | none | none | - | webdata: `platform/network/` | 181 | `platform/network/ResourceCryptographicDigest.h` |
| `loader/ResourceLoaderIdentifier.h` | allow-data | Only enums, identifiers and constexpr helpers; includes only allowed or platform headers. | none | none (header only) | - | webdata: `platform/network/` | 181 | `platform/network/ResourceLoaderIdentifier.h` |
| `accessibility/ForcedAccessibilityValue.h` | allow-data | One enum, included by SettingsBase.h (Settings is support-level data, D4). | none | none (header only) | - | domtree: `dom/` next to Settings.h | 161 | `dom/ForcedAccessibilityValue.h` |
| `editing/ClipboardAccessPolicy.h` | allow-data | One enum, included by SettingsBase.h (Settings is support-level data, D4). | none | none (header only) | - | domtree: `dom/` next to Settings.h | 161 | `dom/ClipboardAccessPolicy.h` |
| `editing/EditableLinkBehavior.h` | allow-data | One enum, included by SettingsBase.h (Settings is support-level data, D4). | none | none (header only) | - | domtree: `dom/` next to Settings.h | 161 | `dom/EditableLinkBehavior.h` |
| `page/StorageBlockingPolicy.h` | allow-data | One enum, included by SettingsBase.h (Settings is support-level data, D4). | none | none (header only) | - | domtree: `dom/` next to Settings.h | 161 | `dom/StorageBlockingPolicy.h` |
| `page/TextDirectionSubmenuInclusionBehavior.h` | allow-data | One enum, included by SettingsBase.h (Settings is support-level data, D4). | none | none (header only) | - | domtree: `dom/` next to Settings.h | 161 | `dom/TextDirectionSubmenuInclusionBehavior.h` |
| `page/UserInterfaceDirectionPolicy.h` | allow-data | One enum, included by SettingsBase.h (Settings is support-level data, D4). | none | none (header only) | - | domtree: `dom/` next to Settings.h | 161 | `dom/UserInterfaceDirectionPolicy.h` |
| `loader/TextResourceDecoder.h` | allow-data | Byte-to-string decoder over PAL text codecs and `HTMLMetaCharsetParser`; no document, frame or page state. | none | none (TextResourceDecoder.cpp includes no runtime header and uses no runtime type) | - | text: `platform/text/` (moved there by G3 Z with HTMLMetaCharsetParser: the decoder is used by Document, the loaders and the XML parser, and dom/html may not include `html/parser/`) | 139 | `platform/text/TextResourceDecoder.h` |
| `page/InteractionRegion.h` | allow-data | Region value struct over geometry types; `Page` and `RenderObject` are forward declarations. | none | `interactionRegionForRenderedRegion` (InteractionRegion.cpp:~430-460, called from rendering/EventRegion.cpp:147) reads `renderer.document().frame()->mainFrame()`, `LocalFrame::view()` and the page (LocalFrame/LocalFrameView/Page/AXObjectCache includes at :30-73): **Z5**. `InteractionRegion::clearCache` is called only from page/MemoryRelease.cpp. | - | rendertree: `rendering/` | 86 | `rendering/InteractionRegion.h` |
| `page/ScriptTrackingPrivacyCategory.h` | allow-data | Enums, flag set and pure helpers (`description`, `shouldEnableScriptTrackingPrivacy`). | none | none | - | domtree: `dom/` | 85 | `dom/ScriptTrackingPrivacyCategory.h` |
| `page/EventTimingInteractionID.h` | allow-data | Plain struct or enum; includes only allowed or platform headers. | none | none (header only) | - | domtree: `dom/` | 36 | `dom/EventTimingInteractionID.h` |
| `loader/AttributionSecondsUntilSendData.h` | allow-data | Private Click Measurement value classes (sites, tokens, trigger data, timing); no runtime type. | none | none (header only) | - | webdata: `platform/network/` | 28 | `platform/network/AttributionSecondsUntilSendData.h` |
| `loader/AttributionTimeToSendData.h` | allow-data | Private Click Measurement value classes (sites, tokens, trigger data, timing); no runtime type. | none | none (header only) | - | webdata: `platform/network/` | 28 | `platform/network/AttributionTimeToSendData.h` |
| `loader/AttributionTriggerData.h` | allow-data | Private Click Measurement value classes (sites, tokens, trigger data, timing); no runtime type. | EphemeralNonce, PCMTokens | none | - | webdata: `platform/network/` | 28 | `platform/network/AttributionTriggerData.h` |
| `loader/EphemeralNonce.h` | allow-data | Private Click Measurement value classes (sites, tokens, trigger data, timing); no runtime type. | none | none (header only) | - | webdata: `platform/network/` | 28 | `platform/network/EphemeralNonce.h` |
| `loader/PCMSites.h` | allow-data | Private Click Measurement value classes (sites, tokens, trigger data, timing); no runtime type. | none | none (header only) | - | webdata: `platform/network/` | 28 | `platform/network/PCMSites.h` |
| `loader/PCMTokens.h` | allow-data | Private Click Measurement value classes (sites, tokens, trigger data, timing); no runtime type. | none | none (header only) | - | webdata: `platform/network/` | 28 | `platform/network/PCMTokens.h` |
| `loader/PrivateClickMeasurement.h` | allow-data | Private Click Measurement value classes (sites, tokens, trigger data, timing); no runtime type. | AttributionSecondsUntilSendData, AttributionTimeToSendData, AttributionTriggerData, EphemeralNonce, PCMSites, PCMTokens | none | - | webdata: `platform/network/` | 28 | `platform/network/PrivateClickMeasurement.h` |
| `page/UserContentTypes.h` | allow-data | Plain struct or enum; includes only allowed or platform headers. | none | none (header only) | - | domtree: `dom/` | 26 | `dom/UserContentTypes.h` |
| `page/ClientOrigin.h` | allow-data | Value struct of two `SecurityOriginData`; SecurityOrigin* is already DOM-level. | SecurityOriginData | none (header only) | - | domtree: `dom/` | 24 | `dom/ClientOrigin.h` |
| `page/FocusEventData.h` | allow-data | Plain struct or enum; includes only allowed or platform headers. | none | none (header only) | - | domtree: `dom/` | 24 | `dom/FocusEventData.h` |
| `editing/InlineRunAndOffset.h` | allow-data | One struct over `InlineIterator::LeafBoxIterator` (rendering data). | none | none (header only) | - | rendertree: `rendering/` | 21 | `rendering/InlineRunAndOffset.h` |
| `editing/DictationContext.h` | allow-data | Identifier and range value structs. | none | none (header only) | - | domtree: `dom/editing/` (Z9 relocation group for editing models) | 16 | `dom/editing/DictationContext.h` |
| `editing/MarkupExclusionRule.h` | allow-data | One struct of atom strings. | none | none (header only) | - | domtree: `dom/editing/` (Z9 relocation group for editing models) | 11 | `dom/editing/MarkupExclusionRule.h` |
| `editing/DictationAlternative.h` | allow-data | Identifier and range value structs. | CharacterRange, DictationContext | none (header only) | - | domtree: `dom/editing/` (Z9 relocation group for editing models) | 9 | `dom/editing/DictationAlternative.h` |
| `page/ElementTargetingTypes.h` | allow-data | Targeted-element request/info value structs. Note: it uses `PositionType` from RenderStyleConstants.h, so dom/Quirks.cpp must stop including it at the crate split (Z9). | FrameIdentifier | none | - | domtree: `dom/` | 9 | `dom/ElementTargetingTypes.h` |
| `loader/CanvasActivityRecord.h` | allow-data | Statistics value structs (`ResourceLoadStatistics`, `CanvasActivityRecord`); no runtime type. | none | none | - | webdata: `platform/network/` | 3 | `platform/network/CanvasActivityRecord.h` |
| `loader/ResourceLoadStatistics.h` | allow-data | Statistics value structs (`ResourceLoadStatistics`, `CanvasActivityRecord`); no runtime type. | CanvasActivityRecord | none | - | webdata: `platform/network/` | 3 | `platform/network/ResourceLoadStatistics.h` |
| `loader/DefaultResourceLoadPriority.h` | allow-data | Priority table and content-extension enums keyed by `CachedResource::Type`; no runtime type. | CachedResource | none | - | resload: moves with the CachedResource family to `loader/cache/` (the resload crate root; relocation owner: G2) | 2 | `loader/cache/DefaultResourceLoadPriority.h` |
| `page/ScrollLogicalPosition.h` | allow-data | Plain struct or enum; includes only allowed or platform headers. | none | none (header only) | - | domtree: `dom/` | 2 | `dom/ScrollLogicalPosition.h` |
| `page/ScrollOptions.h` | allow-data | Plain struct or enum; includes only allowed or platform headers. | ScrollBehavior | none (header only) | - | domtree: `dom/` | 2 | `dom/ScrollOptions.h` |
| `loader/LinkHeader.h` | allow-data | Link header parser value classes (`LinkHeader`, `LinkHeaderSet`); no runtime type. | none | none | - | domtree: `dom/` | 1 | `dom/LinkHeader.h` |
| `loader/ResourceLoadInfo.h` | allow-data | Priority table and content-extension enums keyed by `CachedResource::Type`; no runtime type. | CachedResource | none | - | resload: moves with the CachedResource family to `loader/cache/` (the resload crate root; relocation owner: G2) | 1 | `loader/cache/ResourceLoadInfo.h` |
| `loader/cache/CachePolicy.h` | allow-data | Only enums, identifiers and constexpr helpers; includes only allowed or platform headers. | none | none (header only) | - | webdata: `platform/network/` | 1 | `platform/network/CachePolicy.h` |
| `page/DiagnosticLoggingDomain.h` | allow-data | One enum. | none | none (header only) | - | domtree: `dom/` | 1 | `dom/DiagnosticLoggingDomain.h` |
| `page/FragmentDirective.h` | allow-data | Plain struct or enum; includes only allowed or platform headers. | none | none (header only) | - | domtree: `dom/` | 1 | `dom/FragmentDirective.h` |
| `page/SystemPreviewInfo.h` | allow-data | Plain struct or enum; includes only allowed or platform headers. | none | none (header only) | - | domtree: `dom/` | 1 | `dom/SystemPreviewInfo.h` |
| `page/UserScriptTypes.h` | allow-data | Plain struct or enum; includes only allowed or platform headers. | none | none (header only) | - | domtree: `dom/` | 1 | `dom/UserScriptTypes.h` |
| `page/WindowFeatures.h` | allow-data | Plain struct or enum; includes only allowed or platform headers. | DisabledAdaptations | none | - | domtree: `dom/` | 1 | `dom/WindowFeatures.h` |
| `loader/HTTPHeaderField.h` | allow-data | Name/value header field value class; no runtime type. Included by platform/network/HTTPParsers.cpp. | none | none | - | webdata: `platform/network/` | 0 | `platform/network/HTTPHeaderField.h` |
| `loader/CrossOriginAccessControl.h` | allow-model | CORS algorithms over requests, responses and origins; runtime facts use DocumentHost. | none | createPotentialAccessControlRequest uses pageHost for the CORS override and boundHost plus optional lastNavigationWasAppInitiated(Document) for the current committed loader; absent loader preserves the request flag. | Z-C | domtree: `dom/` | 183 | `dom/CrossOriginAccessControl.h` |
| `editing/EditingBoundary.h` | allow-model | Editing model header: boundary-crossing enums, `TextIterator` behavior flags, inline position helpers over `Editing.h` and `PositionInlines.h`. Added to the gate MODEL set (P8 PR #6 request), not to the allowlist. | none | none (header only) | - | domtree: `dom/editing/` (Z9 relocation group for editing models) | 170 | `dom/editing/EditingBoundary.h` |
| `editing/TextIteratorBehavior.h` | allow-model | Editing model header: boundary-crossing enums, `TextIterator` behavior flags, inline position helpers over `Editing.h` and `PositionInlines.h`. Added to the gate MODEL set (P8 PR #6 request), not to the allowlist. | none | none (header only) | - | domtree: `dom/editing/` (Z9 relocation group for editing models) | 83 | `dom/editing/TextIteratorBehavior.h` |
| `loader/cache/CachedStyleSheetClient.h` | allow-model | G2 resource-boundary class (same set as CachedCSSStyleSheet and CachedSVGDocument, already allowed); no page-runtime type, `CookieJar` and `Settings` only as pointer/reference parameters. | CachedResourceClient | none | - | resload: moves with the CachedResource family to `loader/cache/` (the resload crate root; relocation owner: G2) | 21 | stays: resload (loader/cache/ is its crate root, G2) |
| `page/PopupOpeningObserver.h` | allow-model | Abstract interface (pure virtuals only, `Document` forward-declared) implemented by an upper layer. | none | none (header only) | - | domtree: `dom/` | 12 | `dom/PopupOpeningObserver.h` |
| `editing/HTMLInterchange.h` | allow-model | Interchange-format constants and `convertHTMLTextToInterchangeFormat(String, const Text*)`; DOM-level markup model. | none | none (HTMLInterchange.cpp includes Editing.h) | - | domtree: `dom/editing/` (Z9 relocation group for editing models) | 11 | `dom/editing/HTMLInterchange.h` |
| `editing/EditingInlines.h` | allow-model | Editing model header: boundary-crossing enums, `TextIterator` behavior flags, inline position helpers over `Editing.h` and `PositionInlines.h`. Added to the gate MODEL set (P8 PR #6 request), not to the allowlist. | Editing | none (header only) | - | domtree: `dom/editing/` (Z9 relocation group for editing models) | 10 | `dom/editing/EditingInlines.h` |
| `page/OriginAccessPatterns.h` | allow-model | Origin access allow-list and referrer-policy functions; static state only, no document, frame or page access. | none | none (OriginAccessPatterns.cpp, OriginAccessEntry.cpp, SecurityPolicy.cpp and UserContentURLPattern.cpp use no runtime type) | - | domtree: `dom/` | 7 | `dom/OriginAccessPatterns.h` |
| `loader/FontLoadRequest.h` | allow-model | Abstract interface (`FontLoadRequest`, `FontLoadRequestClient`) that CSSFontFaceSource holds; implemented by CachedFontLoadRequest. | none | none (header only) | - | resload: `loader/cache/FontLoadRequest.h` | 5 | `loader/cache/FontLoadRequest.h` |
| `editing/ICUSearcher.h` | allow-model | ICU string-search helper behind `TextIterator` (find in range); no document or frame state. | FindOptions | none | - | domtree: `dom/editing/` (Z9 relocation group for editing models) | 3 | `dom/editing/ICUSearcher.h` |
| `editing/RenderedPosition.h` | allow-model | Render-level position model over inline iterators, used by Editing.cpp, VisibleUnits.cpp and RenderObject.cpp; includes only editing models and rendering headers. | TextAffinity | none (RenderedPosition.cpp includes only editing models and InlineRunAndOffset.h) | - | rendertree: `rendering/` | 3 | `rendering/RenderedPosition.h` |
| `loader/ResourceLoadObserver.h` | allow-model | Abstract observer singleton with default no-op virtuals; `Document`, `LocalFrame` and `ResourceRequest` appear only as forward declarations and parameter types. `singleton()` returns a no-op observer unless one is registered. | CanvasActivityRecord, LoaderMalloc, ResourceLoadStatistics | none (ResourceLoadObserver.cpp: `singleton`, `singletonIfExists`, `setShared`) | - | domtree: `dom/` | 3 | `dom/ResourceLoadObserver.h` |
| `page/SecurityPolicy.h` | allow-model | Origin access allow-list and referrer-policy functions; static state only, no document, frame or page access. | FetchOptions | none (OriginAccessPatterns.cpp, OriginAccessEntry.cpp, SecurityPolicy.cpp and UserContentURLPattern.cpp use no runtime type) | - | domtree: `dom/` | 3 | `dom/SecurityPolicy.h` |
| `page/UserContentURLPattern.h` | allow-model | Origin access allow-list and referrer-policy functions; static state only, no document, frame or page access. | none | none (OriginAccessPatterns.cpp, OriginAccessEntry.cpp, SecurityPolicy.cpp and UserContentURLPattern.cpp use no runtime type) | - | domtree: `dom/` | 3 | `dom/UserContentURLPattern.h` |
| `editing/MarkupAccumulator.h` | allow-model | Markup serializer base class of markup.h (a gate MODEL header); no runtime state. | markup | none in bodies; the DocumentLoader.h, Editor.h, FrameDestructionObserverInlines.h and FrameLoader.h includes (MarkupAccumulator.cpp:36-42) are unused | - | domtree: `dom/editing/` (Z9 relocation group for editing models) | 2 | `dom/editing/MarkupAccumulator.h` |
| `editing/WebCorePasteboardFileReader.h` | allow-model | Pasteboard file reader that builds `File`/`Blob` objects in a `ScriptExecutionContext`; DOM-level. | none | none (creates File and Blob only) | - | domtree: `dom/` | 2 | `dom/WebCorePasteboardFileReader.h` |
| `loader/IntegrityPolicy.h` | allow-model | Integrity-Policy header parse plus `shouldRequestBeBlockedByIntegrityPolicy(ScriptExecutionContext&, ...)`; DOM-level security policy. | none | none (IntegrityPolicy.cpp includes Document.h only) | - | domtree: `dom/` (SecurityContext owns the policy) | 2 | `dom/IntegrityPolicy.h` |
| `loader/SubresourceIntegrity.h` | allow-model | Integrity matching over `CachedResource` and `ResourceCryptographicDigest` (G2 resource boundary). | ResourceCryptographicDigest, CachedResource | none; the LocalFrame.h, LocalFrameInlines.h and SubresourceLoader.h includes (SubresourceIntegrity.cpp:30,31,34) are unused | - | resload: moves with the CachedResource family to `loader/cache/` (the resload crate root; relocation owner: G2) | 2 | `loader/cache/SubresourceIntegrity.h` |
| `page/DeviceClient.h` | allow-model | Abstract interface (pure virtuals only, `Document` forward-declared) implemented by an upper layer. | none | none (header only) | - | domtree: `dom/` | 2 | `dom/DeviceClient.h` |
| `loader/cache/CachedSVGFont.h` | allow-model | G2 resource-boundary class (same set as CachedCSSStyleSheet and CachedSVGDocument, already allowed); no page-runtime type, `CookieJar` and `Settings` only as pointer/reference parameters. | CachedFont | none | - | resload: moves with the CachedResource family to `loader/cache/` (the resload crate root; relocation owner: G2) | 1 | stays: resload (loader/cache/ is its crate root, G2) |
| `page/DiagnosticLoggingClient.h` | allow-model | Abstract client interface (pure virtuals, `Document` and `Element` forward-declared); the access path `page()->...Client()` is a Page edge in the including file, not in this header. | DiagnosticLoggingDomain | none (both are header only) | - | domtree: `dom/` | 1 | `dom/DiagnosticLoggingClient.h` |
| `page/MediaCanStartListener.h` | allow-model | Abstract interface (pure virtuals only, `Document` forward-declared) implemented by an upper layer. | none | none (header only) | - | domtree: `dom/` | 1 | `dom/MediaCanStartListener.h` |
| `page/MediaProducer.h` | allow-model | Media state enums and the abstract `MediaProducer` interface. | none | none (header only) | - | domtree: `dom/` | 1 | `dom/MediaProducer.h` |
| `page/OriginAccessEntry.h` | allow-model | Origin access allow-list and referrer-policy functions; static state only, no document, frame or page access. | none | none (OriginAccessPatterns.cpp, OriginAccessEntry.cpp, SecurityPolicy.cpp and UserContentURLPattern.cpp use no runtime type) | - | domtree: `dom/` | 1 | `dom/OriginAccessEntry.h` |
| `page/ValidationMessageClient.h` | allow-model | Abstract client interface (pure virtuals, `Document` and `Element` forward-declared); the access path `page()->...Client()` is a Page edge in the including file, not in this header. | none | none (both are header only) | - | domtree: `dom/` | 1 | `dom/ValidationMessageClient.h` |
| `accessibility/AXTextStateChangeIntent.h` | not-data | Forwarding header: P3 left only `#include <WebCore/SetSelectionOptions.h>`. | n/a | n/a | P3 (emptied it); Z-B made dom/DocumentServicesProvider.cpp, the last lower includer, include `SetSelectionOptions.h` directly. Page and accessibility includers keep the forwarder | - | 193 | - |
| `page/TextIndicator.h` | not-data | Page-runtime class whose creation reads Frame, Editor and FrameSelection. | n/a | n/a | Z2 (moves the data class to platform/graphics/) | - | 191 | `platform/graphics/TextIndicator.h` (not by Z-D) |
| `page/Frame.h` | not-data | Runtime class `Frame` (base of LocalFrame and RemoteFrame) and the frame tree; P3 moves HTMLFrameOwnerElement.h to BrowsingContext.h. | n/a | n/a | P3 + P5 | - | 105 | - |
| `page/FrameTree.h` | not-data | Runtime class `Frame` (base of LocalFrame and RemoteFrame) and the frame tree; P3 moves HTMLFrameOwnerElement.h to BrowsingContext.h. | n/a | n/a | P3 + P5 | - | 105 | - |
| `page/LocalFrame.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P7 + P8 + Z3/Z8 | - | 97 | - |
| `page/FrameDestructionObserverInlines.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P7 + P8 + Z3/Z8 | - | 96 | - |
| `page/LocalFrameView.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P7 + P8 + Z2 + Z3/Z8 | - | 91 | - |
| `page/Page.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P7 + P8 + Z2 + Z3/Z8 | - | 85 | - |
| `page/DocumentPage.h` | not-data | Transitional page-layer accessor header: inline definitions of `Document::page()/view()/window()/frame()` and their frame helpers (D10). | n/a | n/a | Z5, Z7 and Z8 (transitional accessors) | - | 84 | - |
| `editing/Editor.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P8 | - | 76 | - |
| `editing/FrameSelection.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P7 | - | 76 | - |
| `page/LocalFrameInlines.h` | not-data | Transitional page-layer accessor header: inline definitions of `Document::page()/view()/window()/frame()` and their frame helpers (D10). | n/a | n/a | Z5, Z7 and Z8 (transitional accessors) | - | 76 | - |
| `loader/FormState.h` | not-data | Runtime: form submission state bound to LocalFrame and Document; P3 replaces its use in HTMLFormElement.h with FormSubmissionAttributes. | n/a | n/a | P3 | - | 73 | - |
| `loader/FormSubmission.h` | not-data | Runtime: form submission state bound to LocalFrame and Document; P3 replaces its use in HTMLFormElement.h with FormSubmissionAttributes. | n/a | n/a | P3 | - | 73 | - |
| `page/DocumentView.h` | not-data | Transitional page-layer accessor header: inline definitions of `Document::page()/view()/window()/frame()` and their frame helpers (D10). | n/a | n/a | Z5, Z7 and Z8 (transitional accessors) | - | 68 | - |
| `page/csp/ContentSecurityPolicyClient.h` | allow-model | Pure virtual DOM policy client; forward-facing violation event and console operations only. CSP runtime reads now use DocumentHost. | ConsoleTypes, SecurityPolicyViolationEvent | none | Z-C; Z-D relocates | domtree: `dom/csp/` | 34 | `dom/csp/ContentSecurityPolicyClient.h` |
| `page/csp/ContentSecurityPolicy.h` | allow-model | Page-free DOM policy model. Frame ancestors are origin values supplied by DocumentLoader; page/frame reads use DocumentHost with the original pageHost/boundHost lifetime guards. | CSP models, SecurityContext, SecurityOrigin | none; report delivery was already removed in M7 | Z-C; Z-D relocates | domtree: `dom/csp/` | 32 | `dom/csp/ContentSecurityPolicy.h` |
| `page/csp/ContentSecurityPolicyHash.h` | allow-model | CSP digest/hash values and algorithms; classified with the page-free CSP model prefix. | ResourceCryptographicDigest | none | Z-C; Z-D relocates | domtree: `dom/csp/` | 32 | `dom/csp/ContentSecurityPolicyHash.h` |
| `loader/LocalFrameLoaderClient.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P8 + Z3/Z8 | - | 31 | - |
| `accessibility/AccessibilityObject.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P8 | - | 27 | - |
| `accessibility/AccessibilityRole.h` | allow-data | One enum (`AccessibilityRole`); includes only `<cstdint>`. Moved by the lead at the G7 P0A merge (PR #28) so `dom/ARIARoles.cpp` adds no G1 violation. | none | none (header only) | - | domtree: `dom/` | 27 | `dom/AccessibilityRole.h` |
| `rendering/HitTestRequest.h` | allow-data | Hit-test request flags and value class; includes only HitTestSource.h and WTF. Moved by G3 N1 (PR #35). | HitTestSource | none (header only) | - | domtree: `dom/` | 27 | `dom/HitTestRequest.h` |
| `rendering/HitTestSource.h` | allow-data | One enum. Moved by G3 N1 (PR #35). | none | none (header only) | - | domtree: `dom/` | 7 | `dom/HitTestSource.h` |
| `rendering/RenderPtr.h` | allow-data | Owning-pointer template alias; includes only WTF. Moved by G3 N1 (PR #35). | none | none (header only) | - | domtree: `dom/` | 11 | `dom/RenderPtr.h` |
| `rendering/ScrollRectToVisibleOptions.h` | allow-data | Plain struct of scroll alignment and behaviour options over platform value types. Moved by G3 N1 (PR #35). | ScrollAlignment, ScrollBehavior | none (header only) | - | domtree: `dom/` | 6 | `dom/ScrollRectToVisibleOptions.h` |
| `style/StyleValidity.h` | allow-data | Three enums (`Validity`, `InvalidationMode`, `InvalidationScope`); no includes. Moved by G3 N2 (`Node.h` names `Style::Validity` in declarations). | none | none (header only) | - | domtree: `dom/` | 30 | `dom/StyleValidity.h` |
| `html/parser/HTMLParserScriptingFlagPolicy.h` | allow-data | One enum (`HTMLParserScriptingFlagPolicy`); no includes. Moved by G3 Z (`SettingsBase.h` names it and dom may not include `html/parser/`). | none | none (header only) | - | domtree: `dom/` | 69 | `dom/HTMLParserScriptingFlagPolicy.h` |
| `style/HasSelectorFilter.h` | allow-model | The :has() bloom filter of selector matching (decision O4); includes CSSSelector.h and WTF. Moved by G3 D3. | CSSSelector, BloomFilter | none | G3 D3 | domtree: `dom/selectors/` | - | `dom/selectors/HasSelectorFilter.h` |
| `style/StyleScopeOrdinal.h` | allow-data | One enum (`ScopeOrdinal`) and its operators; includes only WTF. Moved by G2 Z to `style/values/` because the model header `style/values/ScopedName.h` includes it and the model may not include `dom/` (G2 design, g3-d3 merge note); G3 D3 left it there; the `Style::ScopeOrdinal` spelling stays as an alias. | none | none (header only) | G2 Z | cssmodel: `style/values/` | ScopedName, StyleViewTransitionName | `style/values/StyleScopeOrdinal.h` |
| `style/StyleScrollbarState.h` | allow-data | Plain struct of scrollbar part and orientation state that the scrollbar pseudo-classes read. Moved by G3 D3. | ScrollTypes | none (header only) | G3 D3 | domtree: `dom/selectors/` | - | `dom/selectors/StyleScrollbarState.h` |
| `style/selectors/SelectorChecker.h` | allow-model | Selector matching, DOM-level by decision O4 (the checker, its checking context and relations). G2 R moved it to style/selectors/; G3 D3 moves it to dom/selectors/. | SelectorMatchCaches, SelectorRelations, StyleScopeOrdinal, StyleScrollbarState, PseudoElementIdentifier, Element | none | G3 D3 | domtree: `dom/selectors/` | - | `dom/selectors/SelectorChecker.h` |
| `style/selectors/SelectorCheckerTestFunctions.h` | allow-model | Inline pseudo-class tests of the checker over DOM state. Moved by G3 D3. | HTML element headers, Document headers | none (header only) | G3 D3 | domtree: `dom/selectors/` | - | `dom/selectors/SelectorCheckerTestFunctions.h` |
| `style/selectors/SelectorFilter.h` | allow-model | The ancestor bloom filter of selector matching. Moved by G3 D3. | Element | none | G3 D3 | domtree: `dom/selectors/` | - | `dom/selectors/SelectorFilter.h` |
| `style/StyleSheetContentsCache.h` | allow-model | Cache of parsed inline stylesheet contents (InlineStyleSheetOwner, CSSStyleSheet::replace); keys and values are cssmodel types. Moved by G3 D3 and out of namespace Style. | CSSParserContext, StyleSheetContents | none | G3 D3 | domtree: `dom/cssom/` | - | `dom/cssom/StyleSheetContentsCache.h` |
| `accessibility/AXObjectCache.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P8 | - | 26 | - |
| `page/DragActions.h` | not-data | Pure enums, but Z2 moves it to platform/ with git mv, so no allowlist entry. | n/a | n/a | Z2 | - | 21 | `platform/DragActions.h` (not by Z-D) |
| `page/Chrome.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P8 + Z2 + Z3/Z8 | - | 18 | - |
| `page/ChromeClient.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P8 + Z2 + Z3/Z8 | - | 16 | - |
| `page/LocalDOMWindow.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P8 + Z3/Z8 | - | 15 | - |
| `loader/FrameLoader.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P7 + P8 + Z3/Z8 | - | 13 | - |
| `page/EventHandler.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P7 + Z3/Z8 | - | 12 | - |
| `page/PageConfiguration.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P8 | - | 11 | - |
| `page/svgimage/SVGImage.h` | not-data | Runtime class: creates a Page and a LocalFrame. Platform creation uses the Image SVG creator the page runtime registers; style and RenderView use Image virtuals (svgDocument, createForContainer, isSVGImage, resumeAnimation); rendering asks DocumentHost::isSVGImageDocument (same chrome-client predicate) and isInSVGImage is deleted. No platform, style, rendering or css file includes it. | n/a | page-only SVG-as-image runtime | Z-C | pagerun: remains runtime | 10 | - |
| `loader/DocumentLoader.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P8 + Z3/Z8 | - | 9 | - |
| `loader/MixedContentChecker.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 | - | 9 | - |
| `loader/cache/CachedResourceLoader.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P8 | - | 8 | - |
| `loader/cache/DocumentResourceLoader.h` | not-data | Transitional page-layer accessor header: inline definitions of `Document::page()/view()/window()/frame()` and their frame helpers (D10). | n/a | n/a | Z5, Z7 and Z8 (transitional accessors) | - | 8 | - |
| `page/FocusController.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 | - | 8 | - |
| `editing/TextManipulationController.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 + P5 + P8 | - | 5 | - |
| `page/FrameInlines.h` | not-data | Transitional page-layer accessor header: inline definitions of `Document::page()/view()/window()/frame()` and their frame helpers (D10). | n/a | n/a | Z5, Z7 and Z8 (transitional accessors) | - | 5 | - |
| `page/WheelEventTestMonitor.h` | not-data | Runtime class: constructor takes `Page&`, schedules rendering updates. | n/a | n/a | Z2 | - | 5 | `platform/WheelEventTestMonitor.h` (not by Z-D) |
| `page/EditorClient.h` | not-data | Embedder client owned by Editor, reached through `page().editorClient()`; includes EditorInsertAction, UndoStep and SerializedAttachmentData. | n/a | n/a | P8 (markup.cpp) + P3 + P5 | - | 4 | - |
| `loader/CookieJar.h` | not-data | Runtime class: `CookieJar.cpp` calls Page and FrameLoader. | n/a | n/a | Z2 | - | 3 | - |
| `page/LocalDOMWindowProperty.h` | not-data | Base class bound to LocalDOMWindow and its frame; Screen.h and VisualViewport.h derive from it. | n/a | n/a | P8 (Screen, VisualViewport) | - | 3 | - |
| `page/RemoteFrame.h` | not-data | Remote-frame runtime (RemoteFrameClient derives FrameLoaderClient). | n/a | n/a | P3 + P5 | - | 3 | - |
| `loader/EmptyClients.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P8 | - | 2 | - |
| `loader/LoaderStrategy.h` | not-data | Platform strategy whose signatures take `LocalFrame&`, `FrameLoader&` and `Page&`; LoaderStrategy.cpp calls Page. G2 STOP set (`LoaderStrategy::`). | n/a | n/a | G2 (STOP boundary) with P3/P8 | - | 2 | - |
| `loader/archive/ArchiveResource.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P8 | - | 2 | - |
| `loader/cache/MemoryCache.h` | not-data | Runtime cache singleton: MemoryCache.cpp calls FrameLoader and LocalFrameView. G2 STOP set (`MemoryCache::`). | n/a | n/a | G2 (STOP boundary) with P8 | - | 2 | - |
| `page/DeviceController.h` | not-data | Moved by Z-B to `dom/DeviceController.h` (same basename). Since P2 it holds only `WindowServices` listeners, a timer and `Event` dispatch; `Page` is a forward-declared `Supplement` key. Z-B removed the four `LocalDOMWindow&` overloads, which only converted the window. `page/DeviceClient.h` (allow-model) is its client interface. | n/a | n/a | Z-B (moved to dom/) | domtree: `dom/` (done) | 2 | `dom/DeviceController.h` (not by Z-D) |
| `page/FrameSnapshotting.h` | not-data | Runtime functions that snapshot a LocalFrame (FrameSelection, LocalFrameView, Page). | n/a | n/a | Z2 (DragImage). Z-B removed the unused include from dom/ViewTransition.cpp; the snapshot goes through `DocumentHost::snapshotElementForViewTransition` | - | 2 | - |
| `page/LocalFrameViewInlines.h` | not-data | Transitional page-layer accessor header: inline definitions of `Document::page()/view()/window()/frame()` and their frame helpers (D10). | n/a | n/a | Z5, Z7 and Z8 (transitional accessors) | - | 2 | - |
| `page/RemoteFrameView.h` | not-data | Remote-frame runtime (RemoteFrameClient derives FrameLoaderClient). | n/a | n/a | P3 + P5 | - | 2 | - |
| `page/SpatialNavigation.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P5 | - | 2 | - |
| `page/svgimage/SVGImageForContainer.h` | not-data | Runtime SVG image wrapper. Style calls Image::createForContainer (SVGImage::createForContainer returns SVGImageForContainer::create). | n/a | page-only SVG image wrapper | Z-C | pagerun: remains runtime | 2 | - |
| `accessibility/AXUtilities.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P5 | - | 1 | - |
| `loader/cache/LinkPreloadResourceClients.h` | not-data | Includes CachedRawResource.h, CachedRawResourceClient.h, CachedScript.h and CachedTextTrack.h, which are not part of the G2 allow set; classify together with LinkLoader. | n/a | n/a | P8 (LinkLoader) with G2 | - | 1 | - |
| `loader/NavigationScheduler.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P3 | - | 1 | - |
| `loader/PingLoader.h` | not-data | Runtime class: calls FrameLoader and CachedResourceLoader. The unused CSP include is removed; anchor pings already use DocumentHost::sendPing. | n/a | page-only ping delivery | Z-C | pagerun: remains runtime | 1 | - |
| `page/DebugPageOverlays.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P5 | - | 1 | - |
| `page/DocumentWindow.h` | not-data | Transitional page-layer accessor header: inline definitions of `Document::page()/view()/window()/frame()` and their frame helpers (D10). | n/a | n/a | Z5, Z7 and Z8 (transitional accessors) | - | 1 | - |
| `page/ImageOverlayController.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P5 + Z3/Z8 | - | 1 | - |
| `page/PagePasteboardContext.h` | not-data | Page-bound pasteboard context. | n/a | n/a | Z2 | - | 1 | `platform/PagePasteboardContext.h` (not by Z-D) |
| `page/Performance.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | Z3/Z8 | - | 1 | - |
| `page/PrintContext.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P5 | - | 1 | - |
| `page/RemoteFrameClient.h` | not-data | Remote-frame runtime (RemoteFrameClient derives FrameLoaderClient). | n/a | n/a | P3 + P5 | - | 1 | - |
| `page/scrolling/ScrollingCoordinator.h` | not-data | Runtime class: page, frame, loader, editor or accessibility state or behaviour. | n/a | n/a | P5 | - | 1 | - |
| `page/svgimage/SVGImageClients.h` | not-data | Runtime class: creates a Page and a LocalFrame. | n/a | n/a | Z6 (with P7) | - | 1 | - |
| `editing/SelectionGeometryGatherer.h` | not-data | Runtime class: `SelectionGeometryGatherer.cpp` reads frame, page and Editor; included only under ENABLE(SERVICE_CONTROLS)=0. | n/a | n/a | P5 (RenderSelection) | - | 0 | - |
| `loader/ContentFilter.h` | not-data | Runtime class, included from platform/ only under a disabled or non-Linux feature flag (CONTENT_FILTERING, VIDEO, WEB_ARCHIVE, MEDIA_ACCESSIBILITY_FRAMEWORK). | n/a | n/a | Z2 (platform entry; no gate violation today) | - | 0 | - |
| `loader/PolicyChecker.h` | not-data | Runtime class, included from platform/ only under a disabled or non-Linux feature flag (CONTENT_FILTERING, VIDEO, WEB_ARCHIVE, MEDIA_ACCESSIBILITY_FRAMEWORK). | n/a | n/a | Z2 (platform entry; no gate violation today) | - | 0 | - |
| `loader/archive/ArchiveFactory.h` | not-data | Runtime class, included from platform/ only under a disabled or non-Linux feature flag (CONTENT_FILTERING, VIDEO, WEB_ARCHIVE, MEDIA_ACCESSIBILITY_FRAMEWORK). | n/a | n/a | Z2 (platform entry; no gate violation today) | - | 0 | - |
| `page/CaptionUserPreferences.h` | not-data | Runtime class, included from platform/ only under a disabled or non-Linux feature flag (CONTENT_FILTERING, VIDEO, WEB_ARCHIVE, MEDIA_ACCESSIBILITY_FRAMEWORK). | n/a | n/a | Z2 (platform entry; no gate violation today) | - | 0 | - |
| `page/PageInlines.h` | not-data | Transitional page accessor header (`Page` inline members). | n/a | n/a | Z2 (CaretAnimator rewrite removes the include) | - | 0 | - |
| `page/PointerLockController.h` | not-data | Runtime controller, included only under a disabled feature (POINTER_LOCK, WRITING_TOOLS; D12). | n/a | n/a | Z3/Z8 (no gate violation today) | - | 0 | - |
| `page/writing-tools/TextEffectController.h` | not-data | Runtime controller, included only under a disabled feature (POINTER_LOCK, WRITING_TOOLS; D12). | n/a | n/a | Z3/Z8 (no gate violation today) | - | 0 | - |

## Headers reached only through a not-data header

No lower file includes these directly, so none needs its own decision. Each disappears from the include report when the not-data header that includes it falls (see the Owner column above). Several are plain enums (`EditAction`, `EditorInsertAction`, `WritingDirection`, `LoadSchedulingMode`, `AdjustViewSize`); if a lower header ever includes one directly, the entry report lists it and it is allowed on its own merits. Violations are the baseline counts.

| Header | Violations before | Included by |
|---|---|---|
| `page/FrameDestructionObserver.h` | 110 | `DocumentLoader`, `FormState`, `FrameDestructionObserverInlines`, `PrintContext` |
| `page/RemoteFrameLayoutInfo.h` | 106 | a .cpp include |
| `page/LocalFrameServices.h` | 97 | `LocalFrame` |
| `page/AdjustViewSize.h` | 91 | `LocalFrameView` |
| `page/FrameViewServices.h` | 91 | `LocalFrameView`, `RemoteFrameView` |
| `loader/LoadSchedulingMode.h` | 85 | `LoaderStrategy`, `Page` |
| `editing/EditAction.h` | 77 | `ChangeListTypeCommand`, `EditCommand`, `Editor`, `FormatBlockCommand` +3 |
| `editing/EditorInsertAction.h` | 77 | `Editor`, `EditorClient` |
| `editing/EditingStyle.h` | 76 | `Editor` |
| `editing/WritingDirection.h` | 76 | `ApplyStyleCommand`, `EditingStyle`, `Editor`, `TextAnimationTypes` |
| `loader/NavigationIdentifier.h` | 32 | `DocumentLoader`, `FrameLoaderClient` |
| `loader/FrameLoaderClient.h` | 31 | `LocalFrameLoaderClient`, `RemoteFrameClient` |
| `accessibility/AXCoreObject.h` | 27 | `AXComputedObjectAttributeCache`, `AXGeometryManager`, `AXLiveRegionManager`, `AXLogger` +8 |
| `accessibility/AXID.h` | 27 | `AXAnnouncementTypes`, `AXCoreObject`, `AXCrossProcessSearch`, `AXStitchGroup` |
| `accessibility/AXLoggerBase.h` | 27 | `AXStitchGroup`, `AXTextRun`, `AXTreeStore`, `AccessibilitySVGObject` +2 |
| `accessibility/AXObjectTypes.h` | 27 | `AXObjectCache`, `CompositeEditCommand`, `RemoteFrame`, `RemoteFrameClient` |
| `accessibility/AXStitchGroup.h` | 27 | `AXCoreObject` |
| `accessibility/AXTextRun.h` | 27 | `AXCoreObject`, `AccessibilityObject`, `AXIsolatedTree` |
| `accessibility/atspi/AccessibilityAtspi.h` | 27 | `AccessibilityObjectAtspi` |
| `accessibility/atspi/AccessibilityAtspiEnums.h` | 27 | `AccessibilityObjectAtspi`, `AccessibilityRootAtspi` |
| `accessibility/atspi/AccessibilityObjectAtspi.h` | 27 | `AXCoreObject` |
| `accessibility/atspi/AccessibilityRootAtspi.h` | 27 | `AccessibilityObjectAtspi` |
| `accessibility/AXAnnouncementTypes.h` | 26 | `AXLiveRegionManager`, `AXObjectCache` |
| `accessibility/AXTreeStore.h` | 26 | `AXObjectCache`, `AXIsolatedTree` |
| `accessibility/AccessibilityRemoteToken.h` | 26 | `AXCrossProcessSearch`, `AXObjectCache`, `AXSearchManager` |
| `page/WebCoreKeyboardUIMode.h` | 16 | `ChromeClient` |
| `page/DOMWindow.h` | 15 | `LocalDOMWindow`, `RemoteDOMWindow` |
| `page/GlobalWindowIdentifier.h` | 15 | `DOMWindow` |
| `loader/FrameLoadRequest.h` | 14 | `NavigationAction` |
| `loader/NavigationAction.h` | 14 | `DocumentLoader`, `DocumentWriter`, `FrameLoader` |
| `loader/NavigationRequester.h` | 14 | `DocumentLoader`, `FrameLoader`, `NavigationAction` |
| `loader/ShouldTreatAsContinuingLoad.h` | 14 | `FrameLoadRequest`, `HistoryController` |
| `loader/SubstituteData.h` | 14 | `DocumentLoader`, `FrameLoadRequest` |
| `loader/cache/CachedRawResourceClient.h` | 14 | `ApplicationManifestLoader`, `DocumentLoader`, `DocumentPrefetcher`, `LinkPreloadResourceClients` +2 |
| `loader/FrameLoaderStateMachine.h` | 13 | `FrameLoader` |
| `loader/ResourceLoadNotifier.h` | 13 | `FrameLoader` |
| `page/ImmediateActionStage.h` | 12 | `EventHandler` |
| `loader/ContentFilterClient.h` | 9 | `DocumentLoader` |
| `loader/DocumentLoadTiming.h` | 9 | `DocumentLoader` |
| `loader/DocumentWriter.h` | 9 | `DocumentLoader` |
| `loader/ResourceLoadTiming.h` | 9 | `DocumentLoadTiming`, `ResourceLoader` |
| `loader/cache/CachedRawResource.h` | 8 | `LinkPreloadResourceClients`, `CachedResourceLoader` |
| `loader/cache/KeepaliveRequestTracker.h` | 8 | `CachedResourceLoader` |
| `editing/TextManipulationControllerExclusionRule.h` | 5 | `TextManipulationController` |
| `editing/TextManipulationControllerManipulationFailure.h` | 5 | `TextManipulationController` |
| `editing/TextManipulationItem.h` | 5 | `TextManipulationController`, `TextManipulationControllerManipulationFailure` |
| `editing/TextManipulationItemIdentifier.h` | 5 | `TextManipulationItem` |
| `editing/TextManipulationToken.h` | 5 | `TextManipulationItem` |
| `editing/UndoStep.h` | 5 | `CompositeEditCommand`, `EditorClient` |
| `editing/CompositeEditCommand.h` | 4 | `ApplyBlockElementCommand`, `ApplyStyleCommand`, `BreakBlockquoteCommand`, `ChangeListTypeCommand` +21 |
| `editing/EditCommand.h` | 4 | `AppendNodeCommand`, `CompositeEditCommand`, `DeleteFromTextNodeCommand`, `InsertIntoTextNodeCommand` +7 |
| `editing/SerializedAttachmentData.h` | 4 | `EditorClient` |
| `editing/ApplyStyleCommand.h` | 3 | a .cpp include |
| `editing/AlternativeTextController.h` | 2 | a .cpp include |
| `editing/ApplyBlockElementCommand.h` | 2 | `FormatBlockCommand`, `IndentOutdentCommand` |
| `editing/BreakBlockquoteCommand.h` | 2 | a .cpp include |
| `editing/CachedMatchFinder.h` | 2 | a .cpp include |
| `editing/ChangeListTypeCommand.h` | 2 | a .cpp include |
| `editing/DeleteSelectionCommand.h` | 2 | a .cpp include |
| `editing/InsertTextCommand.h` | 2 | `TypingCommand` |
| `editing/ReplaceSelectionCommand.h` | 2 | a .cpp include |
| `editing/SpellingCorrectionCommand.h` | 2 | a .cpp include |
| `editing/TextCheckingHelper.h` | 2 | a .cpp include |
| `editing/TextInsertionBaseCommand.h` | 2 | `DictationCommand`, `TypingCommand` |
| `editing/TypingCommand.h` | 2 | a .cpp include |
| `editing/UnlinkCommand.h` | 2 | a .cpp include |
| `editing/WebContentReader.h` | 2 | a .cpp include |
| `loader/ResourceLoader.h` | 2 | `NetscapePlugInStreamLoader`, `SubresourceLoader`, `SubstituteResource` |
| `loader/ResourceLoaderTypes.h` | 2 | `ResourceLoader` |
| `loader/SubstituteResource.h` | 2 | `ArchiveResource` |
| `loader/archive/ArchiveError.h` | 2 | `ArchiveResource` |
| `page/AlternativeTextClient.h` | 2 | `AlternativeTextController` |
| `editing/AppendNodeCommand.h` | 1 | a .cpp include |
| `editing/CreateLinkCommand.h` | 1 | a .cpp include |
| `editing/DictationCommand.h` | 1 | a .cpp include |
| `editing/FontAttributeChanges.h` | 1 | a .cpp include |
| `editing/FontAttributes.h` | 1 | a .cpp include |
| `editing/FontShadow.h` | 1 | `FontAttributeChanges`, `FontAttributes` |
| `editing/FormatBlockCommand.h` | 1 | a .cpp include |
| `editing/IndentOutdentCommand.h` | 1 | a .cpp include |
| `editing/InsertLineBreakCommand.h` | 1 | a .cpp include |
| `editing/InsertListCommand.h` | 1 | a .cpp include |
| `editing/InsertNestedListCommand.h` | 1 | a .cpp include |
| `editing/InsertParagraphSeparatorCommand.h` | 1 | a .cpp include |
| `editing/ModifySelectionListLevel.h` | 1 | a .cpp include |
| `editing/RemoveFormatCommand.h` | 1 | a .cpp include |
| `editing/ReplaceRangeWithTextCommand.h` | 1 | a .cpp include |
| `editing/SimplifyMarkupCommand.h` | 1 | a .cpp include |
| `editing/SpellChecker.h` | 1 | a .cpp include |
| `editing/WrapContentsInDummySpanCommand.h` | 1 | a .cpp include |
| `editing/WritingToolsCompositionCommand.h` | 1 | a .cpp include |
| `loader/cache/CachedScript.h` | 1 | `LinkPreloadResourceClients` |
| `loader/cache/CachedTextTrack.h` | 1 | `LinkPreloadResourceClients` |
| ~~`page/DebugOverlayRegions.h`~~ | ~~1~~ 0 | done: moved to `rendering/` by Z-A (e91eca1b); now 0 violations |
| `page/PageOverlay.h` | 1 | `ImageOverlayController`, `PageOverlayController` |
| `page/RenderingUpdateScheduler.h` | 1 | a .cpp include |
| `page/UserAgentStringData.h` | 1 | a .cpp include |
| `page/UserAgentStringParser.h` | 1 | a .cpp include |
| `page/VisitedLinkStore.h` | 1 | a .cpp include |
| `page/WheelEventDeltaFilter.h` | 1 | a .cpp include |

## Runtime that stays behind allowed headers

The link gate reports these; the headers being data does not clear them.

| Body | Where | Owner |
|---|---|---|
| `createPotentialAccessControlRequest` calls `Page::shouldDisableCorsForRequestTo` and `DocumentLoader::lastNavigationWasAppInitiated` | `loader/CrossOriginAccessControl.cpp:149-165`, reached from HTMLLinkElement, ImageLoader, LinkLoader | Z4 |
| `computeResponseOriginAndCOOP` and `doCrossOriginOpenerHandlingOfResponse` read `ContentSecurityPolicy::sandboxFlags()` | `loader/CrossOriginOpenerPolicy.cpp:116,221` | Z4 (CSP) |
| `interactionRegionForRenderedRegion` reads `document().frame()->mainFrame()`, `LocalFrame::view()` and the page | `page/InteractionRegion.cpp` (called from `rendering/EventRegion.cpp:147`) | Z5 |

Unused page includes in the `.cpp` of allowed headers. They compile Page, LocalFrame, Editor or FrameLoader headers into objects without using them (the include gate does not count `.cpp` files of `loader/` and `editing/` that are not lower sources, but a crate that vendors these files would pull them in). They are outside Z1's edit scope; Z7 (include-only repairs) should delete them:

- `loader/CrossOriginEmbedderPolicy.cpp:29,31` (FrameLoader.h, LocalFrame.h)
- `loader/CrossOriginOpenerPolicy.cpp:33,35` (LocalFrame.h, Page.h)
- `loader/LoaderMalloc.cpp:29` (LocalFrameLoaderClient.h)
- `loader/SubresourceIntegrity.cpp:30,31,34` (LocalFrame.h, LocalFrameInlines.h, SubresourceLoader.h)
- `editing/MarkupAccumulator.cpp:36,38,41,42` (DocumentLoader.h, Editor.h, FrameDestructionObserverInlines.h, FrameLoader.h)

## Entry edges that remain in platform/

`platform/**` is not a lower-layer source for the gate (its objects are not counted unless a lower unit includes them), so these do not show up in the 207-object report. Z2's verification ("platform/** has no active include of a forbidden header") should use `scripts/g1-include-entries.py`. After Z1 the platform entries are:

- `platform/DragImage.cpp:40` includes `page/TextIndicator.h`
- `platform/DragImage.h:33` includes `page/TextIndicator.h`
- `platform/skia/DragImageSkia.cpp:27` includes `page/TextIndicator.h`
- `platform/DragImage.cpp:33` includes `page/LocalFrameView.h`
- `platform/KeyboardScrollingAnimator.cpp:30` includes `page/LocalFrameView.h`
- `platform/Scrollbar.cpp:30` includes `page/LocalFrameView.h`
- `platform/gtk/PlatformScreenGtk.cpp:37` includes `page/LocalFrameView.h`
- `platform/network/FormData.cpp:32` includes `page/Page.h`
- `platform/CaretAnimator.cpp:29` includes `page/DocumentPage.h`
- `platform/DragImage.cpp:32` includes `page/LocalFrameInlines.h`
- `platform/DragData.h:29` includes `page/DragActions.h`
- `platform/DragItem.h:28` includes `page/DragActions.h`
- `platform/ScrollableArea.cpp:35` includes `page/Chrome.h`
- `platform/network/FormData.cpp:27` includes `page/Chrome.h`
- `platform/ScrollableArea.cpp:36` includes `page/ChromeClient.h`
- `platform/graphics/Image.cpp:38` includes `page/svgimage/SVGImage.h`
- `platform/ScrollAnimator.h:38` includes `page/WheelEventTestMonitor.h`
- `platform/ScrollingEffectsController.h:38` includes `page/WheelEventTestMonitor.h`
- `platform/network/CacheValidation.cpp:29` includes `loader/CookieJar.h`
- `platform/network/CookieRequestHeaderFieldProxy.h:28` includes `loader/CookieJar.h`
- `platform/network/NetworkStorageSession.cpp:31` includes `loader/CookieJar.h`
- `platform/PlatformStrategies.cpp:30` includes `loader/LoaderStrategy.h`
- `platform/DragImage.cpp:30` includes `page/FrameSnapshotting.h`
- `platform/DragData.cpp:28` includes `page/PagePasteboardContext.h`
- `platform/LegacySchemeRegistry.cpp:37` includes `loader/ContentFilter.h` (guard: `ENABLE(CONTENT_FILTERING)`)
- `platform/graphics/PlatformMediaResourceLoader.h:30` includes `loader/PolicyChecker.h` (guard: `ENABLE(VIDEO)`)
- `platform/MIMETypeRegistry.cpp:53` includes `loader/archive/ArchiveFactory.h` (guard: `ENABLE(WEB_ARCHIVE) || ENABLE(MHTML)`)
- `platform/CaptionPreferencesDelegate.h:30` includes `page/CaptionUserPreferences.h` (guard: `HAVE(MEDIA_ACCESSIBILITY_FRAMEWORK)`)
- `platform/CaretAnimator.cpp:31` includes `page/PageInlines.h`

## G1 gate exceptions

One class is exempt from the link gate's PAGE count. The `Accessibility[A-Za-z]*` class pattern in `scripts/g1-gate.sh` is not narrowed (lead decision, 2026-12-01); the exception is a separate, explicit rule (`EXEMPT` in the gate), and it is conditional (see the evidence column).

| Class | File | Decision | Reason | Evidence | Owner |
|---|---|---|---|---|---|
| `WebCore::AccessibilityRegionContext` (`::takeBounds`, `::onPaint`, `::~AccessibilityRegionContext`, vtable and typeinfo) | `rendering/AccessibilityRegionContext.{h,cpp}` | exempt from PAGE (reclassified as a render-layer paint class) | It is a `RegionContext` subclass that the painters (`InlineBoxPainter`, `InlineContentPainter`, `RenderBlock`, `RenderListMarker`, `RenderReplaced`, `RenderTable`, `RenderTableRow`, `RenderTableSection`, `TextBoxPainter`) fill during paint. It gathers paint geometry and hands it to the accessibility cache only through `AXNotificationSink::onPaint` (virtual) via `Document::ensureAXSink()`. The `.cpp` includes only `AXNotificationSink.h`, `LocalFrameViewBase.h` and render headers. It matches the gate's name pattern only by its prefix. | Closure rooted at every member and the vtable (`symbol-closure.py --seams` with the gate's PAGE regex minus this class, 2026-12-01 on `6859cff2`): 24 PAGE cuts, none with a source inside the class; the sources are `Document::*` (18, Z3), `Style::CachedImage`/`Style::CrossfadeImage`/`CachedImage` (5) and `createPotentialAccessControlRequest` (2), all owned elsewhere. `symbol-closure.py --why` from the members reaches a page class only through `RenderView::documentRect` → … → `Style::CrossfadeImage::image` → `SVGImageForContainer` (Z-C), never through a body of the class. The gate re-checks this on every run: the `g1-axregion` seams run uses the same forbidden set as the component runs (`($PAGE_NOAX)|($STOP)`), and the link gate goes red ("exception INVALID") if any of its page cuts is missing, after deduplication, from the forbidden list of the dom, style or render run (each reaches the class). That covers helpers, lambdas and template instantiations reached through the class, not only its members. The 9 edges into `takeBounds` (one per painter listed above) drop out of the PAGE count of every component. | Z-A introduced it; Z-D keeps it during the gate sync |

## Other findings

- `dom/Quirks.cpp` (P8) includes `ElementTargetingTypes.h`, which needs `PositionType` from `RenderStyleConstants.h`. At the crate split, `Quirks` must not depend on the targeting types, or the type moves to `cssstyle`.
- `page/DeviceController.h` is a page `Supplement` included only by the DeviceMotion and DeviceOrientation controllers (feature disabled, D12). It is not allowed; Z8 should delete it with those controllers.
- `loader/LinkPreloadResourceClients.h` is the one P8-side header that cannot be decided in Z1: it includes `CachedScript.h` and `CachedTextTrack.h`, which are neither in the G2 allow set nor in the STOP regex. P8 or G2 decides.
- No P0b operation was needed; Z1 changes only scripts and this document.

## Results

Measured on the build of 75183424 (no source file changed, so no rebuild was needed; `ninja: no work to do`) with `python3 scripts/check-layer-includes.py --build build/g1 --report-only`.

| | Objects | Violations |
|---|---|---|
| before (`build/z1-includes-before.txt`) | 207 | 8,368 |
| after (`build/z1-includes-after.txt`) | 207 | 3,545 |

Violations by source layer (before to after): rendering 1,932 to 1,037; html 1,440 to 805; style 1,193 to 265; dom 986 to 381; css 788 to 125; svg 689 to 246; editing 485 to 326; layout 423 to 151; page 165 to 90; animation 141 to 57; loader 94 to 57; xml 32 to 5. The 3,545 that remain name 165 distinct forbidden headers (page 1,810, editing 555, loader 558, accessibility 622 pairs). All of them are runtime headers (not-data rows) or headers reached only through one.

Link gate (`BUILD_DIR=build/g1 scripts/g1-gate.sh --report-only`), before and after: dom 289 PAGE / 373 STOP, style 289 / 370, render 289 / 370, css 289 / 370. The PAGE and STOP counts and their per-class breakdown are identical, as they must be: an allowlist cannot change a link edge.

Per-header delta (every header whose count changed; the rest are unchanged):

| Header | Before | After | Delta |
|---|---|---|---|
| `loader/CrossOriginEmbedderPolicy.h` | 193 | 0 | -193 |
| `loader/CrossOriginEmbedderPolicyValue.h` | 193 | 0 | -193 |
| `loader/CrossOriginOpenerPolicy.h` | 193 | 0 | -193 |
| `loader/FrameLoaderTypes.h` | 193 | 0 | -193 |
| `loader/IPAddressSpace.h` | 193 | 0 | -193 |
| `loader/LoadedFromOpaqueSource.h` | 193 | 0 | -193 |
| `editing/FindOptions.h` | 191 | 0 | -191 |
| `loader/CrossOriginAccessControl.h` | 183 | 0 | -183 |
| `loader/FetchIdentifier.h` | 183 | 0 | -183 |
| `loader/RequestPriority.h` | 183 | 0 | -183 |
| `page/csp/ContentSecurityPolicyResponseHeaders.h` | 183 | 0 | -183 |
| `loader/LoaderMalloc.h` | 181 | 0 | -181 |
| `loader/PolicyContainer.h` | 181 | 0 | -181 |
| `loader/ResourceCryptographicDigest.h` | 181 | 0 | -181 |
| `loader/ResourceLoaderIdentifier.h` | 181 | 0 | -181 |
| `editing/EditingBoundary.h` | 170 | 0 | -170 |
| `accessibility/ForcedAccessibilityValue.h` | 161 | 0 | -161 |
| `editing/ClipboardAccessPolicy.h` | 161 | 0 | -161 |
| `editing/EditableLinkBehavior.h` | 161 | 0 | -161 |
| `page/StorageBlockingPolicy.h` | 161 | 0 | -161 |
| `page/TextDirectionSubmenuInclusionBehavior.h` | 161 | 0 | -161 |
| `page/UserInterfaceDirectionPolicy.h` | 161 | 0 | -161 |
| `loader/TextResourceDecoder.h` | 139 | 0 | -139 |
| `page/InteractionRegion.h` | 86 | 0 | -86 |
| `page/ScriptTrackingPrivacyCategory.h` | 85 | 0 | -85 |
| `editing/TextIteratorBehavior.h` | 83 | 0 | -83 |
| `page/EventTimingInteractionID.h` | 36 | 0 | -36 |
| `loader/AttributionSecondsUntilSendData.h` | 28 | 0 | -28 |
| `loader/AttributionTimeToSendData.h` | 28 | 0 | -28 |
| `loader/AttributionTriggerData.h` | 28 | 0 | -28 |
| `loader/EphemeralNonce.h` | 28 | 0 | -28 |
| `loader/PCMSites.h` | 28 | 0 | -28 |
| `loader/PCMTokens.h` | 28 | 0 | -28 |
| `loader/PrivateClickMeasurement.h` | 28 | 0 | -28 |
| `page/UserContentTypes.h` | 26 | 0 | -26 |
| `page/ClientOrigin.h` | 24 | 0 | -24 |
| `page/FocusEventData.h` | 24 | 0 | -24 |
| `editing/InlineRunAndOffset.h` | 21 | 0 | -21 |
| `loader/cache/CachedStyleSheetClient.h` | 21 | 0 | -21 |
| `editing/DictationContext.h` | 16 | 0 | -16 |
| `page/PopupOpeningObserver.h` | 12 | 0 | -12 |
| `editing/HTMLInterchange.h` | 11 | 0 | -11 |
| `editing/MarkupExclusionRule.h` | 11 | 0 | -11 |
| `editing/EditingInlines.h` | 10 | 0 | -10 |
| `editing/DictationAlternative.h` | 9 | 0 | -9 |
| `page/ElementTargetingTypes.h` | 9 | 0 | -9 |
| `page/OriginAccessPatterns.h` | 7 | 0 | -7 |
| `loader/FontLoadRequest.h` | 5 | 0 | -5 |
| `editing/ICUSearcher.h` | 3 | 0 | -3 |
| `editing/RenderedPosition.h` | 3 | 0 | -3 |
| `loader/CanvasActivityRecord.h` | 3 | 0 | -3 |
| `loader/ResourceLoadObserver.h` | 3 | 0 | -3 |
| `loader/ResourceLoadStatistics.h` | 3 | 0 | -3 |
| `page/SecurityPolicy.h` | 3 | 0 | -3 |
| `page/UserContentURLPattern.h` | 3 | 0 | -3 |
| `editing/MarkupAccumulator.h` | 2 | 0 | -2 |
| `editing/WebCorePasteboardFileReader.h` | 2 | 0 | -2 |
| `loader/DefaultResourceLoadPriority.h` | 2 | 0 | -2 |
| `loader/IntegrityPolicy.h` | 2 | 0 | -2 |
| `loader/SubresourceIntegrity.h` | 2 | 0 | -2 |
| `page/DeviceClient.h` | 2 | 0 | -2 |
| `page/ScrollLogicalPosition.h` | 2 | 0 | -2 |
| `page/ScrollOptions.h` | 2 | 0 | -2 |
| `loader/LinkHeader.h` | 1 | 0 | -1 |
| `loader/ResourceLoadInfo.h` | 1 | 0 | -1 |
| `loader/cache/CachePolicy.h` | 1 | 0 | -1 |
| `loader/cache/CachedSVGFont.h` | 1 | 0 | -1 |
| `page/DiagnosticLoggingClient.h` | 1 | 0 | -1 |
| `page/DiagnosticLoggingDomain.h` | 1 | 0 | -1 |
| `page/FragmentDirective.h` | 1 | 0 | -1 |
| `page/MediaCanStartListener.h` | 1 | 0 | -1 |
| `page/MediaProducer.h` | 1 | 0 | -1 |
| `page/OriginAccessEntry.h` | 1 | 0 | -1 |
| `page/SystemPreviewInfo.h` | 1 | 0 | -1 |
| `page/UserScriptTypes.h` | 1 | 0 | -1 |
| `page/ValidationMessageClient.h` | 1 | 0 | -1 |
| `page/WindowFeatures.h` | 1 | 0 | -1 |

## Z-B decision: `editing/EditingStyle.h`

| Header | Decision | Reason | Transitive includes | Runtime bodies in .cpp | Owner | Target crate and move | Violations before | Moved to (Z-D) |
|---|---|---|---|---|---|---|---|---|
| `editing/EditingStyle.h` | not-data | Editing model used by markup serialization (`editing/markup.cpp:51`). Z-B (2026-12-01) checked the bodies serialization reaches: `EditingStyle::create`, `wrappingStyleForSerialization`, `mergeStyleFromRules`, `mergeStyleFromRulesForSerialization`, `removePropertiesInElementDefaultStyle`, `removeStyleConflictingWithStyleOfNode`, `addDisplayContents`, `convertPositionStyle`, `isFloating`, `isEmpty`, `setProperty`, `style`. A `symbol-closure.py --seams` run from those roots, with Editor, FrameSelection, the edit commands, ApplyStyleCommand, StyleChange and `mergeTypingStyle` forbidden, found 0 cuts into them and none sourced from `EditingStyle`. Serialization reaches no editing runtime, so the coupling is classification, not behaviour, and no inversion through DocumentEditing is needed. The row was not-data only because the gate still forbade `editing/EditingStyle.h`. Z-D (2026-12-01) moved both runtime bodies to the page TU `editing/EditingStylePageRuntime.cpp` (`StyleChange` now takes the CSS-styling fact as a parameter in the model constructor) and relocated the header: allow-model. | `WritingDirection` | `EditingStyle::mergeTypingStyle(Document&)` (reads `frame()->selection().typingStyle()`) and `StyleChange::StyleChange` (reads `document->editor().shouldStyleWithCSS()`); reached only from edit commands | Z-D: relocate as an editing model (`MODEL` set or `dom/editing/`) and, in the same change, move those two runtime bodies to a page-layer TU or behind `DocumentEditing` | domtree: `dom/editing/` | 6 (entry report at 6859cff2) | Superseded by G3 Z (2026-12-08): the header and its `.cpp` moved above the DOM, to `rendering/editing/EditingStyle.{h,cpp}` (the style half reads `Style::Extractor` and `Style::Resolver`; no dom or html file includes it any more), so it is no longer a lower-layer model. Z-D's destination `dom/editing/EditingStyle.h` is gone. |

## Z-D relocation (Z9)

Author: Claude Opus 5.5 (2026-12-01/02). Every model and data header that G1 can place now lives in a directory of its layer, so the include gate classifies by directory again: `MODEL`, `RECLASSIFIED`, `MODEL_DIRECTORIES`, `MODEL_PREFIXES`, `is_model()` and the stem cases of `lower_source()` are gone from `scripts/check-layer-includes.py`, and the stem and prefix overrides are gone from the `dom:` line of `docs/layers.txt`. The "Moved to (Z-D)" column of the tables above names each header's new path; `g1-include-entries.py --check-decisions` checks that the file is there, that the old path is gone and that the gate allows the new directory.

Each group is one commit of `git mv` (same basename, so no includer changed) plus the moved files' lines in `Sources.txt`, `Headers.cmake` and (for IDL) `CMakeLists.txt`, followed by a fresh configure and a full Margen build. 165 files renamed.

| Group | Commit | Files | Destination |
|---|---|---|---|
| a. Editing models, Z1 `dom/editing/` group, `EditingStyle` (Z-B row), `WritingDirection.h` (included by `EditingStyle.h`) | 86ee0a39 | 36 (25 `.h`) | `dom/editing/` |
| b. DOM models (`VisualViewport`, `Screen` incl. IDL, `SecurityOrigin*`, `UserStyleSheet*`, `ImageLoader`, `LinkLoader`, `LinkLoaderClient`, `LinkHeader`), Z1 `dom/` group, the six Settings enums, `IntegrityPolicy`, `CrossOriginAccessControl` with `CrossOriginPreflightResultCache` | fa6bd67d | 67 (45 `.h`) | `dom/` |
| c. `page/csp/**` | 1cd1c1b3 | 20 (11 `.h`) | `dom/csp/`; `ContentSecurityPolicyResponseHeaders.{h,cpp}` to `platform/network/` |
| d. Render values, text decoding, CSS model interface | 1ec2f1ae | 7 (5 `.h`) | `rendering/`, `html/parser/`, `css/` |
| e. The other 23 `webdata` headers, with the 8 `.cpp` files that hold no runtime body | 922e8531 | 31 (23 `.h`) | `platform/network/` |
| e (cont.). `CrossOriginEmbedderPolicy.cpp`, `CrossOriginOpenerPolicy.cpp` after their policy functions left (8e3d2ea3) | b342df95 | 2 | `platform/network/` |
| f. Platform TUs left by Z2 | f2c55cc5 | 2 | `platform/`, `platform/graphics/` |

Not moved, with reason: `loader/LoaderMalloc.cpp` (defines the `LocalFrameLoaderClient` TZone allocator) stays in `loader/` while its header moved; the resload family, `ResourceLoaderOptions.h` and the fetch options stay for G2 R (decision O2). No moved file was changed by an open G2 branch (`g2-p1`, `g2-p5` touch only css/style/animation/svg files and `Sources.txt` lines of their own).

Code changes that the relocation needed, each in its own commit before the moves: the COEP and COOP policy functions (`obtainCrossOriginEmbedderPolicy`, which reads `ScriptExecutionContext` settings, and the COOP matching, enforcement and navigation handling over `SecurityOrigin`, `ContentSecurityPolicy` and `NavigationRequester`) moved verbatim to `loader/CrossOriginEmbedderPolicyLoading.cpp` and `loader/CrossOriginOpenerPolicyLoading.cpp` (8e3d2ea3, wiring c03853c2), so the value members could join their headers; without it `PolicyContainer::isolatedCopy` (webdata) reached `loader/` through `CrossOriginOpenerPolicy::isolatedCopy` (found by the file-level dir-deps run below); `EditingStyle` runtime bodies to `editing/EditingStylePageRuntime.cpp` (77d69eca, the Z-B row's instruction), the `page/TextIndicator.cpp` split into the data class and `page/TextIndicatorCreation.cpp` (521e3443), unused runtime includes removed from `MarkupAccumulator.cpp` (5dcb277e). One build fix after a re-bundling: `page/LocalFrame.cpp` now includes `FormSubmission.h`, which it used but had received from a unified-bundle neighbour (in fa6bd67d, recorded in its message). Wiring: P0b c0942e5b (two include directories, two page TUs) and P0b c03853c2 (two loader TUs).

**Evidence that the moves change no behaviour and no dependency** (final tree 2bd13b31: Z-D merged with rust-workspace 8b42fd14, which brings G2 P5, G3 P0 and G5 P0; fresh configure and clean build/g1):
- Every commit builds on its own. Each move group got a fresh configure and a full build of the seven Margen targets: 86ee0a39, fa6bd67d and 1cd1c1b3 were re-verified on 2026-12-02, and the logs of the other groups are `build/pkg-build-{e,f,split,g,p0b2,merge}.log` and `build/pkg-build-verify-*.log` in the worktree.
- Include report: 211 objects / 378 pairs at the start (4054e9a0), then 206 objects (209 after the G3 P0 and G5 P0 merge) / 0 violations plus 10 "G2 boundary" pairs. Each of the 378 starting pairs falls into one of two groups. 363 came from 9 mixed unified bundles (`editing-1`, `editing-3`, `editing-8`, `editing-9`, `loader-4`, `page-9`, `page-10`, `page-11`, `page-12`), where a stem-classified model `.cpp` shared an object with page, editing or loader runtime files. Once moved, those models compile in bundles of their own layer, and those bundles report 0 pairs. The other 15 are pairs into the G2 boundary headers, which are now listed separately: 15 at the start (378 = 363 + 15), 10 after, because the moves split the bundles that reached `CachedRawResource*.h` three times and `LoaderStrategy.h` once. No new header appears in the report.
- Link gate seams (`build/closure/seams-g1-*.txt`, all five runs): identical before and after the six move groups. After the G2 P5 merge, one STOP seam (`Style::crossfadeBlend`, inlined) is gone. PAGE stays 0.
- File-level dir-deps (`dir-deps.py` with each moved file as its own group, layers = `docs/layers.txt` plus those groups): 24 upward pairs have a moved file as source. 15 are dom→css/style/render/layout/paint edges (and `RenderedPosition` render→paint) that the models already had in their old place. They are G3/G4 work and are unchanged. 2 are the G2 boundary (`ImageLoader`/`LinkLoader` → the `CachedImageClient`/`CachedResourceClient` bases in `loader/cache`). The 6 page-layer targets are attributed by argument type and not by their real source. Their real sources are `accessibility/AXObjectCache.cpp` (`AccessibilityReplacedText`), `editing/Editor.cpp` (`TemporarySelectionChange`), `history/BackForwardCache.cpp`, and the generated `Settings` and `FrameTreeSyncData`. None of them is in a moved file. The seventh, `CrossOriginEmbedderPolicyValue → SecurityOrigin`, is `validateCrossOriginResourcePolicy` in `dom/CrossOriginAccessControl.cpp` (dom to dom). So no moved file has an upward edge into the page runtime.
- Tests on the final tree: check-quick and check-full ratchets GREEN with 0 lost and features 29/29, check-viewer OK, `check-isolation.sh cssparse` and `htmlparse` OK, `margen_g1_plumbing` PASS. Golden lists are unchanged.
- `check-phase1.sh` on the final tree (run with `BUILD_DIR` unset, so that `--sanitize` and `--profile core` configure their own trees and not build/g1): D1 to D7, D10, D11 and D13 PASS. D12 failed only on this commit's uncommitted docs. D8 and D9 FAIL on a defect that is not Z-D's. `Style::BuilderResolutionContext` (`style/StyleResolutionContexts.h`, G2 P1 #18) derives from `CanMakeCheckedPtr<LengthResolutionContext>` but is held by value in `Style::BuilderState::m_resolutionContext`. Its destructor therefore trips `ASSERT_WITH_SECURITY_IMPLICATION(m_didBeginDeletion ...)` in `CanMakeCheckedPtrBase`, which is enabled in the ASan tree. The first `Style::Resolver::applyMatchedProperties` of any page hits it, so the reftest canary and both fuzzers stop on the first input. Z-D changes no file under `style/`. The earlier D8 PASS on this branch was not valid: with `~/g1env.sh`'s `BUILD_DIR` exported, `configure.sh --sanitize` had configured build/g1 and not build/asan. Owner: G2 (P1 code), reported to the lead.
- One more build fix the re-bundling needed: `dom/ContainerNode.cpp` now includes `VisibleSelection.h` (2bd13b31). It calls `VisibleSelection::isOrphan()` in `ASSERT_WITH_SECURITY_IMPLICATION` and had received the type from a bundle neighbour, so only assert-enabled trees failed.
- Shared ccache: a compile can be served a `.d` file from a sibling worktree, where the moved headers still sit at their old paths. That produces stale `page/` and `loader/` entries in `ninja -t deps`. Since the fail-closed change (PR #30 review F1) the include gate exits 2 and names such objects ("recorded dependencies do not exist") instead of reporting false pairs. After a fresh build, delete the objects it names and rebuild them with `CCACHE_RECACHE=1` (five objects on the merged tree: `UnifiedSource-html-8`, `layout-7`, `layout-10`, `style-6`, `svg-7`).

## G2 boundary

Lead decision 2 (2026-12-01): resource-loader runtime that the G2 design assigns to the resload gate (decision O2) is reported by `check-layer-includes.py` in a separate "G2 boundary" section and is not counted as a G1 violation. The list is explicit (`G2_BOUNDARY` in the script) and must equal this table; `--check-decisions` fails otherwise. G1 counts as green only when every remaining pair is in this list. G2 solves them.

| Header | Why it is G2 | Entry edges (lower layer) | Pairs at Z-D | Owner |
|---|---|---|---|---|
| `loader/cache/CachedResourceSlot.h` | G2 P0 resload adapter; `CachedResourceSlot<>::` is in the gate's STOP set | `css/CSSFontFace.cpp:42`, `css/CSSStyleSheet.cpp:29`, `style/StyleImageCreation.cpp:42`, `style/values/images/kinds/StyleCachedImage.cpp:30` | 4 | G2 (resload gate, G2 Z step 1) |
| `loader/cache/MemoryCache.h` | STOP `MemoryCache::`; runtime cache singleton | `dom/ImageLoader.cpp:44` | 1 | G2 (resload) |
| `loader/cache/LinkPreloadResourceClients.h` | Preload clients of `CachedRawResource`, `CachedScript`, `CachedTextTrack`; G2 R step 5 decides it as resload | `dom/LinkLoader.cpp:47` | 1 | G2 R step 5 |
| `loader/cache/CachedRawResource.h` | STOP `CachedRawResource::`; reached only through `LinkPreloadResourceClients.h` | (through `LinkPreloadResourceClients.h`) | 1 | G2 (resload) |
| `loader/cache/CachedRawResourceClient.h` | resload client interface; reached only through `LinkPreloadResourceClients.h` | (through `LinkPreloadResourceClients.h`) | 1 | G2 (resload) |
| `loader/cache/CachedScript.h` | resload resource; reached only through `LinkPreloadResourceClients.h` | (through `LinkPreloadResourceClients.h`) | 1 | G2 (resload) |
| `loader/cache/CachedTextTrack.h` | resload resource; reached only through `LinkPreloadResourceClients.h` | (through `LinkPreloadResourceClients.h`) | 1 | G2 (resload) |
| `loader/LoaderStrategy.h` | STOP `LoaderStrategy::`; signatures take `LocalFrame&`, `FrameLoader&`, `Page&` | `platform/PlatformStrategies.cpp:30` (platform/, so no gate pair) | 0 | G2 (resload) with P3/P8 |

## Remaining allowlist entries

After Z-D, `scripts/layer-includes-allow.txt` held 38 entries. G2 R (2026-12-02, `docs/cut/G2-R-relocation.md`) moved 22 of them out of the gate's forbidden directories (the 19 `page/` value entries, `ResourceLoaderOptions.h`, `FetchOptions*.h` and `TrustedFonts.h`) and re-pointed the resload headers that were still in `loader/` to `loader/cache/`, so the allowlist now holds 18 entries, all in `loader/cache/` (the resload crate root). Each has one row in the table below (entry, decision, target layer, owner, reason), and `scripts/g1-include-entries.py --check-decisions` fails for an allowlist entry without a row, without a target layer or without a G2 owner, and for a row without an entry. Every other G1 model and data header has moved to a directory of its layer.

Lead decision (2026-12-02, PR #30 review finding 2; later reassigned to **G2 R**, which moved all 19, see `docs/cut/G2-R-relocation.md`): the 19 P0 `page/` value entries were assigned to **G2 Z**, which is already in G2 Z's scope list. They are value headers, not runtime: G1-design D4 classed Settings and these value types as support-level data, the gate has allowed them since P0, and none of them reaches a G1 PAGE cut. G1 is complete except these 19 recorded allow entries (owner G2 Z) and the loader entries owned by G2 R. `SettingsBase.h` needs its `*Changed` runtime handlers split into a page TU before it can move.

| Entry | Decision | Target layer | Owner | Reason |
|---|---|---|---|---|
| `loader/cache/CachedResourceRequest*.h` | allow-data | crate `resload` | G2 R | Resource-request values of the CachedResource family; G2 R step 5. |
| `loader/cache/CachedResourceHandle.h` | allow-data | crate `resload` | G2 R | Handle template of the CachedResource family; G2 R step 5. |
| `loader/cache/CachedResource.h` | allow-data | crate `resload` | G2 R | Base class of the family; G2 R step 5. |
| `loader/cache/CachedResourceClient.h` | allow-data | crate `resload` | G2 R | Abstract client interface; G2 R step 5. |
| `loader/cache/CachedResourceClientWalker.h` | allow-data | crate `resload` | G2 R | Client iteration helper; G2 R step 5. |
| `loader/cache/CachedResourceRequestInitiatorTypes.h` | allow-data | crate `resload` | G2 R | Initiator-type names; G2 R step 5. |
| `loader/cache/CachedImage*.h` | allow-data | crate `resload` | G2 R | Image resource and client; G2 R step 5. |
| `loader/cache/CachedFont*.h` | allow-data | crate `resload` | G2 R | Font resource and client; G2 R step 5. |
| `loader/cache/CachedCSSStyleSheet*.h` | allow-data | crate `resload` | G2 R | Style-sheet resource and client; G2 R step 5. |
| `loader/cache/CachedSVGDocument*.h` | allow-data | crate `resload` | G2 R | SVG-document resource and client; G2 R step 5. |
| `loader/cache/CachedXSLStyleSheet*.h` | allow-data | crate `resload` | G2 R | XSL resource and client; G2 R step 5. |
| `loader/cache/CachedSVGFont.h` | allow-data | crate `resload` | G2 R | Z1 row; G2 R step 5. |
| `loader/cache/CachedStyleSheetClient.h` | allow-data | crate `resload` | G2 R | Z1 row; G2 R step 5. |
| `loader/cache/FontLoadRequest.h` | allow-model | crate `resload` | G2 R | Abstract font-load interface (`FontLoadRequest`, `FontLoadRequestClient`) that CachedFontLoadRequest implements and the font runtime (`style/fonts`) holds; moved here from `css/` by G2 R step 4 because the implementation (resload) sits below the font runtime. |
| `loader/cache/DefaultResourceLoadPriority.h` | allow-data | crate `resload` | G2 R | Z1 row; moved here from `loader/` by G2 R step 5 (priority table keyed by `CachedResource::Type`). |
| `loader/cache/ResourceLoadInfo.h` | allow-data | crate `resload` | G2 R | Z1 row; moved here from `loader/` by G2 R step 5. |
| `loader/cache/SubresourceIntegrity.h` | allow-model | crate `resload` | G2 R | Z1 row; integrity matching over `CachedResource`, moved here from `loader/` by G2 R step 5. |
| `loader/cache/ResourceRequester.h` | allow-model | crate `resload` | G2 R | Abstract resource-request interface (G1 P0 service interface, all signatures are loader types), moved here from `css/` by G2 R step 5; implemented by the runtime, held by the DOM and style layers above resload. |
| `loader/cache/ResourceLoadDriver.h` | allow-model | crate `resload` | G2 L | Abstract load driver (frame, back/forward-cache and security-state checks, cache policy, extra request fields, loader strategy, image-load decision, document scope token, settings) that `CachedResource::load` and `CachedImage` call; implemented by `CachedResourceLoader` (a forbidden runtime class that no lower layer includes). Reached through `CachedResource.h` and `CachedImage.h`. |
| `loader/cache/ResourceLoadHandle.h` | allow-model | crate `resload` | G2 L | Abstract handle of the loader that serves a resource (`CachedResource::m_loader`); implemented by `SubresourceLoader`. Included by `CachedResource.h`. |
| `loader/cache/RequestOrigin.h` | allow-model | crate `resload` | G2 L | Abstract request origin (`CachedResource::origin()`, `CachedResourceRequest`); `SecurityOrigin` implements it, `dom/SecurityOrigin.h` includes it. Included by `CachedResource.h`. `securityOrigin()` is a runtime-side accessor that returns the upper type (`SecurityOrigin` is forward-declared and the only implementer; resload must not call it, and the callers are the runtime and `CachedResourceRequest.cpp`); this is acceptable because the type is never defined in the header and no lower layer can name a member of it. Side effect: `SecurityOrigin` gains a vtable and a virtual destructor (8 bytes per origin). |
| `loader/cache/SVGImageCacheHandle.h` | allow-model | crate `resload` | G2 L | Abstract per-client SVG image cache that `CachedImage` owns; `SVGImageCache` (svg/) implements it except `resolvedIntrinsicSize`, and the page runtime registers a factory for its page-side subclass. Included by `CachedImage.h`. |

Rows of the loader section: G2 R moves the `loader/` entries (steps 1 and 5, decision O2), so they carry owner "G2 R". The Z1 section's five resload headers (the last five rows) also have their Z1 decision rows in the Decisions tables above.

Removed as dead (no file matches): `page/Settings.h` (the file is generated into `DerivedSources/`, which the gate never classifies) and `loader/cache/CachedResourceClientCountedSet.h` (no longer in the tree).

## G3 D1 contracts moved down

| Header | Decision | Reason | Includes | Scope | Owner | Target crate | Uses | New path |
|---|---|---|---|---|---|---|---|---|
| `style/StyleEnvironment.h` | allow-interface | Pure abstract environment queried by Document and style; no implementation. | lower data and WTF | no runtime | G3 D1 | domtree: `dom/` | Document | `dom/StyleEnvironment.h` |
| `style/PseudoElementIdentifier.h` | allow-data | Pseudo-element key and hash traits used in DOM declarations. | enum data and WTF | no runtime | G3 D1 | domtree: `dom/` | Document, Element | `style/values/PseudoElementIdentifier.h` |
| `animation/CompositeOperation.h` | allow-data | The enum, its hash traits and its text-stream operator; the CSS keyword mapping `toCompositeOperation` stays in the animation layer (`animation/CompositeOperationParsing.h`, `animation/CompositeOperation.cpp`). `AffineTransform.h`, `TransformationMatrix.h`, `Quaternion.h`, `TransformOperation.h` and `FilterOperations.h` include it, which put `animation/` into the closure of 272 domtree translation units (G6 S11). | enum data and WTF | no runtime | G3 Z (G6 P2 row S11 done here; basename unchanged, no includer edits) | gfxtypes (G6 D2): `platform/graphics/` | dom, style, animation, platform transforms | `platform/graphics/CompositeOperation.h` |

## G3 Z2 (PR #61) header moves

None of these is in `scripts/layer-includes-allow.txt`; `g1-include-entries.py --check-decisions` still reports 0 problems.

| Header | Decision | Reason | Includes | Scope | Owner | Target crate | Uses | New path |
|---|---|---|---|---|---|---|---|---|
| `loader/LinkLoader.h` | not-data | The preload and prefetch runtime (`CachedResourceClient` base, `CachedResourceHandle`, the resource loader); dom reached it only through `HTMLLinkElement`, which now uses `LinkLoaderHandle` | CachedResource, CachedResourceClient, CachedResourceHandle | runtime | G7 pagerun | pagerun: `loader/` | FrameLoader, SubresourceLoader, LinkPreloadResourceClients | moved from `dom/LinkLoader.h` |
| `dom/LinkLoadParameters.h` (new) | allow-data | The value struct `HTMLLinkElement` fills (rel attribute, URL, strings, two platform enums), moved out of `LinkLoader.h` | LinkRelAttribute, ReferrerPolicy, RequestPriority, WTF | no runtime | G3 M1 | domtree: `dom/` | HTMLLinkElement, LinkLoader | `dom/LinkLoadParameters.h` |
| `dom/LinkLoaderHandle.h` (new) | allow-model | `LinkLoaderHandle` and `LinkLoadingService`: what dom and html ask of the link loader; the engine registers its implementation, the crates get the null one | LinkLoadParameters, WTF | no runtime | G3 M1 | domtree: `dom/` | HTMLLinkElement, HTMLDocumentParser, DOMLayerRegistry | `dom/LinkLoaderHandle.h` |
| `rendering/svg/SVGPathFromElement.h` | stays | declares `pathFromGraphicsElement` (a forwarder to `shapeElementPath`) and `pathFromStyledShapeElement` for the render layer; svg/ no longer includes it | none | render | G5 S1A | rendering | RenderSVG*, style conversion | unchanged |
| `svg/SVGShapePath.h` (new) | allow-model | `shapeElementPath`: the path of a shape element; circle, ellipse and rect through `DOMSVGRenderLayer::styledShapePath` | forward declarations | no runtime | G3 SV | svgdom: `svg/` | SVGGraphicsElement, SVGAnimateMotionElement, rendering/svg | `svg/SVGShapePath.h` |

Translation units moved or added by the same round: `Modules/highlight/{Highlight,HighlightRegistry}.cpp` to `dom/` (the headers and the IDL stay), `html/FormSubmissionAttributes.cpp` (from `loader/FormSubmission.cpp`), `svg/SVGShapePath.cpp`.
