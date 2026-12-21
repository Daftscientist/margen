# Plan: `resload`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

## Status (2026-12-17)

The crate exists (`crates/support/resload`, branch `agent/resload-crate`): 125 files and 44 translation units, git-moved from `webkit/`, `domtree` and `cssparse`: requests, responses, errors and load metrics, the fetch and loader options, cache validation, CORS and the preflight cache, form data, blob data and the blob registry interface, `SharedBuffer`, `DataURLDecoder`, integrity parsing, and the cached resource core (`CachedResource`, handle, client, request, `CachedRawResource`, `CachedScript`, `MemoryCache`, `KeepaliveRequestTracker`, `ResourceRequester`). It depends on `webdata`, `gfxtypes` and `margen-wtf`. Its tests build requests and responses, encode form data and run the memory cache's insert, lookup, prune and evict cycle; `tests/boundary.rs` checks its includes. The undefined-symbol lists of the `domtree`, `markdom` and `svgdom` test links each lost 42 symbols (153 to 111, 155 to 113, 153 to 111), with none added.

Different from this plan: resload sits **below** `cssparse`, which needs `ResourceLoaderOptions` and `CachePolicy` for CSS URL values and style sheet contents; `cssparse` and `domtree` depend on it (see [DECISIONS.md](../DECISIONS.md), 2026-12-17 "resload, the resource loading crate"). The CookieJar cut is done (cached resources hold a `CookieRequestHeaderProvider`), and `createPotentialAccessControlRequest` moved to `domtree`. The initiator-element and request-building cuts were already made. Not done: the cuts that let `CachedImage`, `CachedFont`, `CachedCSSStyleSheet`, `CachedResourceSlot`, `CachedSVGDocument` and `CachedSVGFont` move (Settings, render and decoder reach, SVG document factory, font realization); they stay in `webkit/` and `domtree` until then, and since resload is below `cssparse`, the CSS-facing ones go to the crates that own their objects rather than here. Subresource Integrity matching and digest hashing wait for a crypto backend ([STUBS.md](../STUBS.md)).

## Purpose

The CachedResource family: CachedResource/handle/client/request values, the in-process MemoryCache (LRU, live/dead accounting, revalidation decisions), Subresource Integrity, the CSS-facing resource slots, and the concrete cached resource kinds (CachedImage, CachedFont, CachedCSSStyleSheet, CachedRawResource, CachedScript, CachedSVGDocument). All loading happens through runtime-supplied interfaces (ResourceLoadDriver, ResourceLoadHandle, RequestOrigin, SVGImageCacheHandle, ResourceRequester). It sits above cssmodel (cssparse) and below dom, per CUT-PLAN.md:5,7.

## Depends on

- margen-wtf
- cssparse
- webdata (new crate: platform/network values, SharedBuffer, TextResourceDecoder and PAL text codecs, MIME and scheme registries, HTTPHeaderNames.cpp, ResourceCryptographicDigest and PAL CryptoDigest, plus the SecurityOrigin family relocated down from dom/)
- gfxtypes and paintlist (G6: geometry, the Image/ImageObserver base that CachedImage holds)
- imgcodec and textshape only as optional legal downward deps; the plan keeps them out through registered factories

## Where its code comes from

- webkit/Source/WebCore/loader/cache/CachedResource.{h,cpp}, CachedResourceHandle.{h,cpp}, CachedResourceClient.{h,cpp}, CachedResourceClientWalker.h
- webkit/Source/WebCore/loader/cache/CachedResourceRequest.{h,cpp} (core half only; the Document/FrameLoader/CSP half moves to pagerun)
- webkit/Source/WebCore/loader/cache/CachedResourceRequestInitiatorTypes.{h,cpp}, ResourceRequester.{h,cpp}, KeepaliveRequestTracker.{h,cpp}
- webkit/Source/WebCore/loader/cache/MemoryCache.{h,cpp}
- webkit/Source/WebCore/loader/cache/SubresourceIntegrity.{h,cpp}
- webkit/Source/WebCore/loader/cache/CachedResourceSlot.{h,cpp}, CachedSVGDocumentReference.{h,cpp}
- webkit/Source/WebCore/loader/cache/CachedImage.{h,cpp}, CachedImageClient.{h,cpp}, SVGImageCacheHandle.{h,cpp}
- webkit/Source/WebCore/loader/cache/CachedFont.{h,cpp}, CachedFontClient.h, FontLoadRequest.h
- webkit/Source/WebCore/loader/cache/CachedCSSStyleSheet.{h,cpp}, CachedStyleSheetClient.h
- webkit/Source/WebCore/loader/cache/CachedRawResource.{h,cpp}, CachedRawResourceClient.h, CachedScript.{h,cpp}
- webkit/Source/WebCore/loader/cache/CachedSVGDocument.{h,cpp}, CachedSVGDocumentClient.h (after the document-factory cut)
- webkit/Source/WebCore/loader/cache/{ResourceLoadDriver,ResourceLoadHandle,RequestOrigin,DefaultResourceLoadPriority,ResourceLoadInfo}.h (interface and data headers)
- NOT owned: loader/cache/CachedResourceLoader.{h,cpp}, DocumentResourceLoader.h, LinkPreloadResourceClients.h (pagerun); CachedSVGFont.{h,cpp} and CachedFontLoadRequest.h (move up); CachedTextTrack/CachedXSLStyleSheet/CachedApplicationManifest (empty TUs: ENABLE_VIDEO/XSLT/APPLICATION_MANIFEST are 0 in scripts/native/config/cmakeconfig.h)

## Status before this plan

G2 decision O2 gates resload as a component inside G2. The component is at zero, but no crate exists. Evidence: docs/cut/G2-resload-handoff.md ("Status at G2 L (2026-12-09): resload is at zero", 50 seams at the start, then 43, 33 and 0; plain closure 22.62 MB down to 2.69 MB); docs/CUT-PLAN.md:35; PR #58 (commits 51f09b33 and bd67da52 add ResourceLoadDriver, ResourceLoadHandle, RequestOrigin and SVGImageCacheHandle). scripts/g2-gate.sh:38-46 is zero-strict, but it measures only 4 roots: the CachedImage, CachedFont and CachedCSSStyleSheet constructors and ~CachedResourceHandleBase. The crate was never created: Cargo.toml has no crates/support/resload and `ls crates/support/resload` fails. docs/cut/G4-design.md:540 says "this checkout has no crates/support/resload". docs/cut/G3-resload-boundary.txt stands in for its manifest ("The resload crate does not exist yet ... When the resload crate lands, its scripts/native/resload.sources replaces this file in scripts/g3-gate.sh"). G3-design.md:1211 lists 82 of domtree's 203 undefined symbols as "Resource loading model (G2 resload, not a crate)". domtree vendors about 25 loader/cache headers but no loader/cache .cpp (crates/domtree/native/Source/WebCore/loader/cache/*.h; domtree.sources has no loader entries). The domtree link today probably shows only a handful of symbols because the linker's --gc-sections drops unreached code. The cut handoff's "Left, with owners" assigns the MemoryCache.cpp and CachedRawResource/Script/TextTrack relocation to G2, and the request building in CachedResourceRequest.cpp to G7 pagerun. Both are still open. The 4-root gate also misses couplings that appear once every TU is compiled: CachedImage.cpp:321 calls RenderElement::imageOrientation (out of line, rendering/RenderElement.cpp:2071); CachedImage.h:207 holds a RefPtr<const Settings>; CachedResourceRequest.h:30,34,68,81-86,122 includes Element, ContentSecurityPolicy and SecurityOrigin and holds a RefPtr<Element>; CachedResourceSlot.cpp:182 takes Document&; MemoryCache.cpp:532-612 uses SecurityOrigin; CachedSVGDocument.cpp:62 calls SVGDocument::create; CachedSVGFont.cpp needs SVGFontElement and SVGToOTFFontConversion; CachedFontLoadRequest.h:115 holds WeakPtr<ScriptExecutionContext>; CachedImage.cpp:225-234 calls ImageAdapter::loadPlatformResource, which creates a BitmapImage.

## Dependencies to cut

### CachedResourceRequest initiator element

**Evidence.** loader/cache/CachedResourceRequest.h:30 (#include Element.h), :68 setInitiator(Element&), :122 RefPtr<Element> m_initiatorElement; CachedResourceRequest.cpp:91-92 reads only localName(). Callers: dom/ImageLoader.cpp:272,304, html/HTMLLinkElement.cpp:369, svg/SVGUseElement.cpp:693, svg/SVGFontFaceUriElement.cpp:111, svg/SVGFEImageElement.cpp:97

**Cut.** Replace it with setInitiator(const AtomString& initiatorLocalName) and store the AtomString. The five callers pass element.localName(). The Element ref (and Node::removedLastRef) leaves resload.

### CachedResourceRequest runtime request building

**Evidence.** CachedResourceRequest.h:81 updateForAccessControl(Document&), :84 updateReferrerAndOriginHeaders(FrameLoader&), :85 updateUserAgentHeader(FrameLoader&), :86 upgradeInsecureRequestIfNeeded(Document&, ContentSecurityPolicy::AlwaysUpgradeRequest), :131 free upgradeInsecureResourceRequestIfNeeded(ResourceRequest&, Document&); .cpp includes Document.h, FrameLoader.h, LocalFrame.h, CrossOriginAccessControl.h (lines 34-40)

**Cut.** Move these five functions, as free functions over CachedResourceRequest&, into a new loader/CachedResourceRequestRuntime.{h,cpp} in the pagerun manifest (as G2-resload-handoff 'Left, with owners' assigns). Relocate the AlwaysUpgradeRequest enum to a value header (platform/network) so that CachedResourceRequest.h includes no CSP, Element or SecurityOrigin header. CachedResourceLoader.cpp call sites change mechanically.

### requestCSSImport takes Document

**Evidence.** loader/cache/CachedResourceSlot.h:82 and .cpp:182-224 use only document.host() (null check) and document.resourceRequester(); the single caller is dom/cssom/CSSStyleSheet.cpp:720

**Cut.** Change the signature to requestCSSImport(ResourceRequester&, URL&&, const CSSImportRequest&, CSSImportFetchClient&, CSSImportFetch*). CSSStyleSheet.cpp (domtree) does the host() null check and passes document.resourceRequester(). Remove Document.h from CachedResourceSlot.cpp.

### CookieJar (loader runtime) held by CachedResource

**Evidence.** CachedResource.h:59,94,116,292,356 RefPtr<const CookieJar>; CachedResource.cpp:32 includes loader/CookieJar.h (G7-pagerun-sources.txt lists loader/CookieJar.cpp); only use is collectVaryingRequestHeaders/verifyVaryingRequestHeaders, which already accept const CookieRequestHeaderProvider* (platform/network/CacheValidation.h:85,87)

**Cut.** Give CookieRequestHeaderProvider (platform/network) pure virtual ref()/deref(), implemented by CookieJar. CachedResource and every subclass constructor take and hold RefPtr<const CookieRequestHeaderProvider>. CachedResourceLoader passes its CookieJar.

### Settings (page runtime) held by CachedImage, CachedSVGDocument and the driver

**Evidence.** CachedImage.h:169,207 RefPtr<const Settings>; CachedImage.cpp:40 #include Settings.h, :90 m_settings = driver.settings(); ResourceLoadDriver.h:65 settings(); CachedSVGDocument.h:35 const Settings&; the only reader is page/svgimage/SVGImage.cpp:565-569 through ImageObserver::settings() (platform/graphics/ImageObserver.h:62)

**Cut.** Add an opaque ref-counted ResourceSettingsHandle (virtual ref/deref, no members), which Settings implements. ResourceLoadDriver::settings(), ImageObserver::settings() and CachedSVGDocument carry the handle, and SVGImage.cpp downcasts it to Settings. resload then includes neither the generated Settings.h nor SettingsBase.h.

### CachedImage reaches render (image orientation)

**Evidence.** CachedImage.cpp:321 `image->size(renderer ? renderer->imageOrientation() : ...)`, an out-of-line RenderElement::imageOrientation (rendering/RenderElement.cpp:2071); includes RenderElement.h, RenderImage.h, StyleComputedStyle+GettersInlines.h, FontCascadeInlines.h, Font.h (the RenderImage use at :317 sits under ENABLE(MULTI_REPRESENTATION_HEIC), which is off on GTK); Sources.txt:1064 '@header:RenderStyleGetters'

**Cut.** Add a registered resolver CachedImage::setRendererOrientationResolver(ImageOrientation(*)(const RenderElement*)), installed by rendertree or the page runtime next to Image::setSVGImageCreator, with FromImage as the default. Keep RenderObject/RenderElement as forward-declared identity keys only. Drop the render, style and font includes and the @header annotation.

### CachedSVGDocument builds an SVG DOM document

**Evidence.** CachedSVGDocument.cpp:27 #include SVGDocument.h, :62 SVGDocument::create(HostConstruction, nullptr, m_settings, url); the document is held as RefPtr<SVGDocument>

**Cut.** Add a registered factory CachedSVGDocument::setDocumentFactory(...) that returns an opaque ref-counted ResourceDocumentHandle (virtual ref/deref, plus a Document& accessor declared with a forward-declared Document). svgdom registers it in registerEngineDOMLayers(). Consumers above dom (SVGUseElement, SVGFEImageElement, style) unwrap it.

### CachedSVGFont requires the SVG font DOM and SVG-to-OTF conversion

**Evidence.** CachedSVGFont.cpp includes SVGDocument.h, SVGFontElement.h, SVGFontFaceElement.h, SVGToOTFFontConversion.h, ElementChildIteratorInlines.h, Settings.h; it is constructed only in CachedResourceLoader.cpp; style/fonts/CSSFontFaceSource.cpp:244 needs only is<CachedSVGFont> (a type() check)

**Cut.** Move CachedSVGFont.{h,cpp} out of resload into the crate that creates it (pagerun, with CachedResourceLoader), or into an svg-font adapter in stylecompose. Keep the CachedResource::Type::SVGFontResource enum in resload so that the is<> check still works below.

### CachedFont realizes platform fonts (textshape)

**Evidence.** CachedFont.h:30 #include Font.h, :60-67 platformDataFromCustomData/createFont; CachedFont.cpp:33-43 FontCustomPlatformData, FontPlatformData, WOFFFileFormat, plus a dead TypedElementDescendantIteratorInlines.h include; style/fonts/CSSFontFaceSource.cpp:160 calls the static CachedFont::createCustomFontData

**Cut.** Keep the bytes, the parsing policy and the trusted-types logic in CachedFont. Put createCustomFontData*, platformDataFromCustomData and createFont behind a registered CustomFontDecoder interface (textshape implements it; virtual for CachedSVGFont's override), or move them to textshape as free functions. Move CachedFontLoadRequest.h (WeakPtr<ScriptExecutionContext>, line 115) up to style/fonts (cssstyle), which is its only consumer besides Document.

### CachedImage broken-image and Image creation reach decoders

**Evidence.** CachedImage.cpp:225-234 ImageAdapter::loadPlatformResource (platform/graphics/ImageAdapter.cpp:37-40 creates a BitmapImage; glib/ImageAdapterGLib.cpp); CachedImage.cpp:399 Image::create(observer) -> platform/graphics/Image.cpp:131 BitmapImage::create; Image::nullImage() at Image.cpp:87-91 constructs a BitmapImage (G3 C12, G6 S17)

**Cut.** Add a registered broken-image provider (imgcodec or pagerun installs the GLib resource loader). Image::create and nullImage go through the G6 S17 factory, so that resload links only the abstract Image/ImageObserver base from paintlist and no decoder.

### MemoryCache origin APIs and image downcast

**Evidence.** MemoryCache.h:49-50,161,169-175 (ScriptExecutionContext, SecurityOrigin sets); MemoryCache.cpp:532-612 SecurityOrigin::create/equal, RegistrableDomain, ClientOrigin; :266-268 dynamicDowncast<CachedImage>()->image()->destroyDecodedData(); dead includes Document.h, FrameLoader.h, BitmapImage.h (lines 26,32,33)

**Cut.** Express the origin-removal APIs over SecurityOriginData/host strings (or move them to a pagerun file that iterates a MemoryCache enumeration API). Drop the unused ScriptExecutionContext& parameter of removeRequestFromSessionCaches. Replace the image downcast with a virtual CachedResource::destroyDecodedDataForMemoryPressure() that CachedImage overrides. Remove the dead includes.

### Dead runtime includes (header-level coupling that the -MM vendoring scan would pull in)

**Evidence.** CachedRawResource.cpp:32,36 (CachedResourceLoader.h, SubresourceLoader.h, unused); SubresourceIntegrity.cpp:30,31,34 (LocalFrame.h, LocalFrameInlines.h, SubresourceLoader.h, unused); CachedResource.cpp:34,35 (DiagnosticLoggingClient.h, DiagnosticLoggingKeys.h, unused); CachedCSSStyleSheet.h:44 restoreParsedStyleSheet(..., FrameLoader&), where the parameter is unused (.cpp:203)

**Cut.** Delete the includes and the unused FrameLoader& parameter (update the one caller in CachedResourceLoader.cpp).

### Value layer below resload is owned by no crate (SecurityOrigin family sits in dom)

**Evidence.** platform/network/ResourceRequestBase.cpp and HTTPParsers.cpp include SecurityOrigin.h and SecurityPolicy.h; dom/SecurityOrigin.cpp:66 calls ThreadableBlobRegistry::getCachedOrigin (one of domtree's current undefined symbols); domtree.sources:34,132,157,160 owns CrossOriginAccessControl, OriginAccessPatterns, SecurityOrigin and SecurityPolicy; no crate manifest owns platform/network, SharedBuffer, TextResourceDecoder or HTTPHeaderNames.cpp (G2-R-relocation.md:90 'resload destinations have no corresponding extraction manifest yet')

**Cut.** Create the webdata crate (G1-data-headers.md:43 defines it) holding platform/network values, the fileapi blob-registry core, the MIME and scheme registries, the text decoder and codecs, and the SecurityOrigin/SecurityOriginData/SecurityPolicy/OriginAccessPatterns/CrossOriginAccessControl values moved down from dom/. Cut the blob-registry lookup in SecurityOrigin behind a registered BlobOriginResolver. Both resload and domtree depend on webdata.

## Ready to start

No.

### Waits for

- webdata crate (platform/network values, SharedBuffer, TextResourceDecoder and PAL TextEncoding/codecs, MIMETypeRegistry, LegacySchemeRegistry, HTTPHeaderNames.cpp, ResourceCryptographicDigest and PAL CryptoDigest, and the SecurityOrigin family moved down from dom/). No crate or manifest owns these today, and both resload and domtree need them. Coordinate with the team fixing domtree's FormData, ThreadableBlobRegistry and cryptographicDigest symbols.
- G6 gfxtypes and paintlist crates (geometry and the abstract Image/ImageObserver base that CachedImage holds); G6 S17 (Image::create and nullImage moved out of Image.cpp to imgcodec) for the decoder-free Image base
- The configured whole-engine build dir on the old build container to run extract-native.py (vendor-crates.sh resload) and to re-vendor domtree, markdom and svgdom
- Not waiting: the source-level cuts in webkit/Source/WebCore/loader/cache (Phase A below) can start today

## First task

Goal: make the CachedResource family (webkit/Source/WebCore/loader/cache) compile and link as crates/support/resload with no DOM, render, page-runtime, Settings, decoder or font-stack symbols, then make domtree depend on it.

Phase A, startable now (edits in webkit/, on a g2-resload branch):
1. Dead includes: remove CachedResourceLoader.h and SubresourceLoader.h from CachedRawResource.cpp; LocalFrame.h, LocalFrameInlines.h and SubresourceLoader.h from SubresourceIntegrity.cpp; DiagnosticLoggingClient.h and DiagnosticLoggingKeys.h from CachedResource.cpp; Document.h, FrameLoader.h and BitmapImage.h from MemoryCache.cpp; TypedElementDescendantIteratorInlines.h from CachedFont.cpp. Drop the unused FrameLoader& from CachedCSSStyleSheet::restoreParsedStyleSheet.
2. CachedResourceRequest: setInitiator(const AtomString&) instead of Element& (update the five callers). Move updateForAccessControl, updateReferrerAndOriginHeaders, updateUserAgentHeader, upgradeInsecureRequestIfNeeded and upgradeInsecureResourceRequestIfNeeded into loader/CachedResourceRequestRuntime.{h,cpp} (pagerun), unchanged in body and call order. Relocate the AlwaysUpgradeRequest enum so that CachedResourceRequest.h includes no ContentSecurityPolicy.h, Element.h or SecurityOrigin.h.
3. requestCSSImport(ResourceRequester&, ...): the host null check moves to dom/cssom/CSSStyleSheet.cpp:720.
4. CachedResource holds RefPtr<const CookieRequestHeaderProvider>; CookieRequestHeaderProvider gains virtual ref/deref and CookieJar implements them.
5. Add an opaque ResourceSettingsHandle in place of Settings in ResourceLoadDriver::settings(), CachedImage, ImageObserver and CachedSVGDocument; SVGImage.cpp downcasts.
6. CachedImage: a registered renderer-orientation resolver replaces renderer->imageOrientation() (CachedImage.cpp:321); a registered broken-image provider replaces ImageAdapter; a virtual destroyDecodedDataForMemoryPressure() replaces MemoryCache's CachedImage downcast; remove the render, style and font includes and Sources.txt's @header:RenderStyleGetters.
7. CachedSVGDocument: a registered document factory (svgdom registers it) and an opaque document handle. Move CachedSVGFont and CachedFontLoadRequest.h out of resload. Put CachedFont's platform-font realization behind a CustomFontDecoder that textshape (today: the integrated build) registers.
8. MemoryCache: origin APIs over SecurityOriginData/hosts (or moved to pagerun); drop the ScriptExecutionContext& parameter.
Every rewritten call site keeps its call order, guards and lifetimes (docs/cut/WORKFLOW.md checklist). Registrations happen where the existing factories are installed, so integrated behaviour is unchanged.

Phase B (needs the build container and the webdata and G6 gfxtypes/paintlist crates):
9. Write scripts/native/resload.sources (about 19 TUs: CachedCSSStyleSheet, CachedFont, CachedImage, CachedImageClient, CachedRawResource, CachedResource, CachedResourceClient, CachedResourceHandle, CachedResourceRequest, CachedResourceRequestInitiatorTypes, CachedResourceSlot, CachedScript, CachedSVGDocument, CachedSVGDocumentReference, KeepaliveRequestTracker, MemoryCache, ResourceRequester, SVGImageCacheHandle, SubresourceIntegrity) and resload.flags. Add a vendor-crates.sh entry with --skip-vendored for margen-wtf, cssparse, webdata and paintlist. Create crates/support/resload (Cargo.toml with links = "margen_resload" and deps margen-wtf, cssparse, webdata, paintlist; build.rs copied from domtree's pattern; shim/resload_ffi.cpp with recording driver/handle, fake image creator, font decoder and RequestOrigin; src/lib.rs safe wrappers; tests as listed).
10. Re-vendor domtree, markdom and svgdom with --skip-vendored crates/support/resload and add the resload dependency to domtree. Swap docs/cut/G3-resload-boundary.txt for scripts/native/resload.sources in scripts/g3-gate.sh. Widen the g2-gate resload roots.

Done when: `margen-build resload` builds and passes all new tests (driver, memory_cache, revalidation, request, integrity, stylesheet, handles, image, font); `scripts/check-isolation.sh resload <forbidden regex>` reports 0 forbidden symbols; `margen-build cssparse htmlparse margen-wtf` still pass unchanged; domtree builds against resload and its undefined-symbol count from loader/cache is 0; the integrated build's g1 plumbing checkResourceLoadDriver, g2-gate (strict) and g3-gate (strict) stay GREEN; no test, golden list, tolerance or check script is weakened.

## Tests to add

- crates/resload/tests/driver.rs: port the frame-free half of checkResourceLoadDriver (webkit/Source/Margen/g1_plumbing.cpp:3498-3700). RecordingLoadDriver and RecordingLoadHandle live in the C++ shim. Assert the call trace 'loadScope,settings,shouldPerformImageLoad,mayStartLoad' on refusal and the full trace on an allowed load, fragment handling (extra fields see no fragment, the strategy receives it), priority and options passthrough, the Pending status, scope-token canSkipRevalidation, broken-image query counts, the terminal-state skip, keep-alive cancel and trusted font types. Use a test RequestOrigin instead of SecurityOrigin.
- crates/support/resload/tests/memory_cache.rs: add, lookup by request and session, remove; LRU order and pruneDeadResources/pruneLiveResourcesToSize against capacities; live/dead/decoded size accounting via setDecodedSize/setEncodedSize; fragment-identifier stripping (shouldRemoveFragmentIdentifier/removeFragmentIdentifierIfNeeded); revalidationSucceeded and revalidationFailed swapping the resource and its clients.
- crates/resload/tests/revalidation.rs: makeRevalidationDecision for each CachePolicy against Cache-Control no-store/no-cache/max-age/Expires responses; validator headers (If-None-Match/If-Modified-Since) added for Revalidate and Verify.
- crates/resload/tests/request.rs: CachedResourceRequest acceptHeaderValueFromType per type, splitFragmentIdentifierFromRequestURL, initiator type from setInitiator(AtomString) and setInitiatorType, isRequestCrossOrigin over a test RequestOrigin.
- crates/support/resload/tests/integrity.rs: parseIntegrityMetadata (sha256/384/512, options, malformed tokens), matchIntegrityMetadata against a finished resource, integrityMismatchDescription text.
- crates/resload/tests/stylesheet.rs: a CachedCSSStyleSheet fed bytes with charset/BOM/@charset yields sheetText; the MIME check (Strict vs Lax, text/css vs text/plain), the HTTP status check, and the saveParsedStyleSheet/restoreParsedStyleSheet round-trip parsed by cssparse.
- crates/resload/tests/handles.rs: CachedResourceHandle keeps a resource alive and deleteIfPossible frees it once the last handle and client go; CachedResourceClientWalker survives client removal during notifyFinished.
- crates/support/resload/tests/image.rs: CachedImage with a fake image creator and broken-image provider registered by the test. Client add/remove notifications, setContainerContextForClient queued until the image exists, the SVGImageCacheHandle factory called only for SVG images, and the renderer-orientation resolver consulted (default FromImage).
- crates/resload/tests/font.rs: CachedFont trusted-types policy and refusal flags with a fake CustomFontDecoder; errors clear the data.
- Isolation assertion (scripts/check-isolation.sh resload): the test binary contains no symbol matching WebCore::(Document|Node|Element|ContainerNode|Render[A-Za-z]*|LocalFrame|Frame|FrameLoader|DocumentLoader|CachedResourceLoader|SubresourceLoader|ResourceLoader|LoaderStrategy|PlatformStrategies|Page|Settings|SettingsBase|ScriptExecutionContext|SVGDocument|SVGImage|BitmapImage|FontCascade|FontCustomPlatformData|Style::)|Sk[A-Z]

## Files outside the crate that change

- webkit/Source/WebCore/loader/cache/CachedResourceRequest.{h,cpp}
- webkit/Source/WebCore/loader/cache/CachedResourceSlot.{h,cpp}
- webkit/Source/WebCore/loader/cache/CachedResource.{h,cpp} and every subclass constructor (CachedImage, CachedFont, CachedCSSStyleSheet, CachedRawResource, CachedScript, CachedSVGDocument, CachedSVGFont)
- webkit/Source/WebCore/loader/cache/CachedImage.{h,cpp}, MemoryCache.{h,cpp}, CachedFont.{h,cpp}, CachedSVGDocument.{h,cpp}, CachedCSSStyleSheet.{h,cpp}, CachedRawResource.cpp, SubresourceIntegrity.cpp, ResourceLoadDriver.h
- webkit/Source/WebCore/loader/cache/CachedResourceLoader.{h,cpp} (runtime callers: request-building free functions, CookieJar as provider, settings handle, restoreParsedStyleSheet signature, factory registration)
- new webkit/Source/WebCore/loader/CachedResourceRequestRuntime.{h,cpp} (pagerun) and its entry in docs/cut/G7-pagerun-sources.txt
- webkit/Source/WebCore/loader/cache/CachedSVGFont.{h,cpp} and CachedFontLoadRequest.h (moved to their upper owner: pagerun or stylecompose for the SVG font, style/fonts for the load request)
- webkit/Source/WebCore/platform/network/CookieRequestHeaderProvider.h (virtual ref/deref); webkit/Source/WebCore/loader/CookieJar.h
- webkit/Source/WebCore/platform/graphics/ImageObserver.h (settings handle); webkit/Source/WebCore/page/svgimage/SVGImage.cpp:565-569
- webkit/Source/WebCore/dom/ImageLoader.cpp:272,304; html/HTMLLinkElement.cpp:369; svg/SVGUseElement.cpp:693; svg/SVGFontFaceUriElement.cpp:111; svg/SVGFEImageElement.cpp:97 (setInitiator(localName))
- webkit/Source/WebCore/dom/cssom/CSSStyleSheet.cpp:720 (requestCSSImport via ResourceRequester)
- webkit/Source/WebCore/style/fonts/CSSFontFaceSource.cpp:31-32,160,243-244 and style/fonts/CSSFontFace.cpp (font decoder and CachedFontLoadRequest location)
- registration sites: dom/DOMLayerRegistry.cpp registerEngineDOMLayers() (SVG document factory, from svgdom) and the page runtime's PageRuntimeServicesProvider::registerOnce (orientation resolver, broken-image provider, custom font decoder)
- webkit/Source/WebCore/Sources.txt:1053-1082 (drop '@header:RenderStyleGetters' at :1064, add the runtime file)
- webkit/Source/Margen/g1_plumbing.cpp checkResourceLoadDriver (adapt to the new signatures; the frame-free half also becomes crate tests)
- Cargo.toml (workspace member crates/support/resload)
- scripts/native/resload.sources and scripts/native/resload.flags (new); scripts/vendor-crates.sh (resload entry; domtree, markdom and svgdom gain --skip-vendored crates/support/resload)
- scripts/g3-gate.sh:63-67 (replace docs/cut/G3-resload-boundary.txt with scripts/native/resload.sources) and delete docs/cut/G3-resload-boundary.txt
- scripts/g2-gate.sh:38-46 (extend RESLOAD_ROOTS to every manifest TU's exported functions, or add a per-TU include scan, so the couplings above cannot come back)
- crates/domtree/Cargo.toml and build.rs (depend on resload, .dep("margen_resload")), and the re-vendored crates/domtree/native (its loader/cache/*.h copies go away), plus crates/markdom and crates/svgdom re-vendored
- docs/cut/G7-unlinked.txt (CachedTextTrack.cpp, CachedXSLStyleSheet.cpp, CachedApplicationManifest.cpp: empty TUs under disabled features)
- docs/ARCHITECTURE-PHASE2.md:81 and docs/CUT-PLAN.md (status rows)

## Risks

- Overlap with webdata: ARCHITECTURE-PHASE2.md:81 says resload depends on 'cssmodel + webdata', but G3-design.md:1211 files platform/network, fileapi, LegacySchemeRegistry, MIMETypeRegistry, PublicSuffixStore, Site and HTTPHeaderNames.cpp under 'G2 resload'. No webdata crate exists or is planned in Cargo.toml. If resload vendors these TUs itself and domtree (or the team now fixing domtree's FormData, blob and digest symbols) also takes them, g7-partition.py's one-TU-one-crate rule breaks. The owner of webdata must be decided first.
- The SecurityOrigin family (dom/SecurityOrigin.cpp, SecurityPolicy, OriginAccessPatterns, CrossOriginAccessControl) is in domtree's manifest, but platform/network/ResourceRequestBase.cpp and HTTPParsers.cpp, which sit below resload, use it. Moving it down touches domtree, which another team is changing right now.
- The g2-gate 'zero seams' is measured from only 4 roots (scripts/g2-gate.sh:38-43). Compiling every loader/cache TU in a crate exposes couplings the gate never saw (RenderElement::imageOrientation, Settings, Element and Document in CachedResourceRequest, SVGDocument::create, SVGFontElement). Expect more of these when the first isolation link runs; --gc-sections in test links can hide them until a test reaches the code.
- Overlap with pagerun: CachedResourceLoader.cpp implements resload's driver interfaces and creates every resource kind. The request-building half of CachedResourceRequest.cpp, CachedSVGFont and LinkPreloadResourceClients.h must go to pagerun, which is an empty stub today.
- Overlap with cssstyle and textshape over fonts: CachedFontLoadRequest (the FontLoadRequest implementation) and CSSFontFaceSource.cpp:160 call CachedFont::createCustomFontData. Moving font realization out of resload needs a registration point that textshape (not yet a crate) fills.
- Overlap with G6: CachedImage needs the Image base (paintlist) and the S17 move of Image::create/nullImage to imgcodec. Until G6 lands, CachedImage cannot link without pulling BitmapImage and the decoders.
- Vendoring needs the whole-engine CMake build dir (extract-native.py runs compiler -MM against it), which exists only on the old container. Every Phase B step, and the re-vendor of domtree, markdom and svgdom, depends on access to it. HTTPHeaderNames.cpp is generated (create-http-header-name-table with gperf) and is vendored by no crate today.
- Behaviour drift: CachedResourceRequest's RefPtr<Element> currently keeps the initiator alive for the request's lifetime. Replacing it with the local name must be checked for no lifetime-dependent callers (only localName() is read today, CachedResourceRequest.cpp:91-92).
- Settings handle: SVGImage copies four parent settings through ImageObserver::settings(). The downcast must stay exact, or SVG-as-image rendering changes (fonts, d property, LBSE). The parity tier must cover an SVG image with font-family generics.

## Size

About 40 hours; about 19 C++ files.
