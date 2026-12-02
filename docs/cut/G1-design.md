# G1 design: page runtime inverted

Status: P0 implemented and verified, 2026-11-21; P1–P8 and closing step Z remain. Gate G1 of `docs/CUT-PLAN.md`. Scope: `dom/`, `xml/`, `html/` (elements, shadow trees, tree builder; the loader half of the parser driver is in scope only where it is cheap), `css/`, `style/`, `animation/`, `rendering/`, `layout/`, `svg/` stop referencing the page runtime. The page runtime is `Page`, `Frame`/`LocalFrame`/`RemoteFrame`, `LocalFrameView`, `Chrome`/`ChromeClient`, `FrameLoader`/`DocumentLoader`/`LocalFrameLoaderClient`, `CachedResourceLoader`, `Editor`, `FrameSelection`/`DragCaretController`, `EventHandler`, `FocusController`, `PointerCaptureController`, `AXObjectCache` and the rest of `accessibility/`, `ScrollingCoordinator`, `PageOverlayController`, `LocalDOMWindow`, `SVGImage` (it creates a `Page`).

Every count below was mined from the `rust-workspace` worktree at `dc1af869` (the grep scripts are in the appendix). They are line counts from a regex, so they include a few false positives (`StyleRulePage`, `CSSPageRule`); treat them as size estimates, not exact numbers.

## 0. What counts as an edge, and the two G1 criteria

The relocation graph (`scripts/symbol-closure.py`) links a function to everything its object code references. For this cut, that means:

| Construct in lower-layer code | Edge to the page runtime? |
|---|---|
| inline accessor (`page.chrome()`, `chrome.client()`, `frame.loader()`, `Page::deviceScaleFactor()`) | no; it compiles to a load |
| call to a virtual function through a base pointer (`chrome().client().didLayout()`) | no; it compiles to a vtable load |
| call to an out-of-line non-virtual function (`Page::scheduleRenderingUpdate`, `Chrome::createPopupMenu`, `LocalFrame::screenSize`) | **yes** |
| `RefPtr<Page>`, `Ref<LocalFrame>`, `RefPtr<CachedResourceLoader>` going out of scope | **yes**: the inlined `deref()` calls `~Page()`, which is 117 to 201 of the measured edges |
| constructing a page-runtime object (`makeUnique<AXObjectCache>`, `makeUniqueRef<FrameSelection>`, `LocalDOMWindow::create`, `Page::create` in `SVGImage`) | **yes**, and it pulls in the whole vtable (the 183 `ChromeClient` edges are the vtables of `EmptyChromeClient`, reached through `SVGImage`, then `Page::create`, then `pageConfigurationWithEmptyClients`) |
| inline header code of a page class compiled into a lower TU (`AXObjectCache::childrenChanged(Node&)` inline calling an out-of-line overload) | **yes** |

G1 therefore has two criteria. Both must hold.

1. **Link level:** the seams run (section 6.1) reports zero cut edges that land on the page-runtime set.
2. **Build level:** no translation unit in the lower directories includes a page-runtime header, directly or transitively. This is what `scripts/extract-native.py` vendors from. A crate that compiles `Page.h` is not "buildable" in the sense of `docs/ARCHITECTURE-PHASE2.md`, even when the linker drops the code. The check reads the real dependency lists from `ninja -t deps` (section 6.2).

Criterion 2 also enforces criterion 1 at compile time. Without the header, lower-layer code cannot call a page-class method or destroy a `RefPtr<Page>`. The compiler finds the call sites for us.

## 1. Decisions

- **D1. One adapter object per frame implements the frame and page services.** `page/LocalFrameServices` (new) implements `DocumentHost`, `StyleEnvironment`, `DocumentUIClient` and `DocumentInteraction`. `LocalFrame` owns it (`UniqueRef<LocalFrameServices> m_services`), and its `ref()`/`deref()` forward to the frame. Putting the interfaces on `LocalFrame` itself was rejected. `Frame` already has non-virtual `isMainFrame()`, `settings()`, `page()` and `ownerElement()`, and making them virtual overrides would change about 3,000 page-layer call sites and their codegen.
- **D2. The other implementers are the existing classes:** `CachedResourceLoader : public ResourceRequester`; `AXObjectCache : public AXNotificationSink`; `LocalFrameView : public LocalFrameViewBase, public FrameViewHost`; `ScrollingCoordinator : public ScrollingNodeRegistry`; `LocalDOMWindow : public WindowServices`; `Frame : public BrowsingContext`. One new class, `editing/DocumentEditingController`, implements `DocumentEditing` and takes over ownership of `Editor` and `FrameSelection` from `Document`.
- **D3. Objects that `Document` used to construct come from a registered provider.** `dom/DocumentServicesProvider` is a process-wide abstract factory: it creates the editing controller, the AX sink, the resource requester and the window. `Page::Page` registers the page-runtime provider the first time it runs, so `webkit/Source/Margen/Engine.cpp` needs no change. Without a provider, null implementations in `dom/` are used. That gives a usable `domtree`/`cssstyle`/`rendertree` stack with no page runtime at all. This is the "registered extension interfaces" mechanism that G3 already plans.
- **D4. `Settings` is support-level data.** Lower layers may include `Settings.h` and call getters on `const Settings&` (`Document::settings()` and `RenderObject::settings()` are already const). The setters and `SettingsBase::*Changed()` handlers call `Page`, so they stay page-only. No lower-layer code calls a setter today. The seams run would catch one, because `SettingsBase::m_page` leads to `Page`. `page()->settings()` (13 sites) and `frame()->settings()` (17 sites) are rewritten to `document().settings()`, which is the same object for any document that is in a frame. `DeprecatedGlobalSettings` (static data) is also support-level.
- **D5. Classes in `page/`, `editing/` and `loader/` that are really DOM-level are reclassified down rather than wrapped.** `Quirks` (4,038 lines, 10 page lookups), `IntersectionObserver`, `ResizeObserver`/`ResizeObservation`, `VisualViewport`, `Screen`, `SecurityOrigin*`, `UserStyleSheet`; `ImageLoader` and `LinkLoader` (owned by elements); and the editing model (`Position`, `VisiblePosition`, `VisibleSelection`, `VisibleUnits`, `TextIterator`, `Editing`, `markup`, `EditingBehavior`, `TextAffinity`). They get fixed (package P8) and `docs/layers.txt` is updated to match. `FrameSelection`, `Editor`, edit commands and `DragCaretController` stay in the page runtime.
- **D6. `LocalDOMWindow` stays page runtime.** It has 111 frame and page lookups. `Document` holds it through `WindowServices`, so `Document` no longer creates it or destroys it inline.
- **D7. `SVGImage` moves up into the page layer** (`svg/graphics/SVGImage*` to `page/svgimage/`). Only `CachedImage` creates it, and `CachedImage` is in the G2 stop set (section 6.1). Lower layers see it only as `Image` (all virtual). This one move removes the 183-edge `ChromeClient` group and a large part of the `Page::~Page` group.
- **D8. `FrameView`, `LocalFrameViewLayoutContext` and `ScrollAnchoringController` move down to `rendering/`, and a new `LocalFrameViewBase` (rendering) is inserted between `FrameView` and `LocalFrameView`** (section 3). `LocalFrameView` keeps its name and stays in `page/`, so the roughly 2,000 page-layer uses of it are unaffected.
- **D9. `Document` stops deriving from `FrameDestructionObserver`.** The base class's constructor and destructor live in `page/` and call `LocalFrame::add/removeDestructionObserver`. `Document` keeps the `WeakPtr<LocalFrame> m_frame` member, which is header-only and incomplete-type safe (`FrameDestructionObserver.h` already proves this). It adds `WeakPtr<DocumentHost> m_host`. `LocalFrame` calls the document explicitly instead of going through the observer list.
- **D10. Page-layer accessors on lower classes are kept but defined only in page-layer headers.** `Document::frame()`, `page()`, `view()`, `window()`, `editor()`, `selection()`, `axObjectCache()`, `existingAXObjectCache()`, `cachedResourceLoader()` and `loader()` stay declared in `Document.h`, so about 4,000 page-layer call sites do not change. Their `inline` definitions live in headers in `page/`, `editing/`, `accessibility/` and `loader/`. The whole engine is built with `-Werror=undefined-inline` (clang 20 is the compiler, per `build/cut/CMakeCache.txt`). A lower-layer TU that calls one of these accessors without the page header therefore fails to compile, and the include ban (6.2) stops it from including that header. `RenderObject::frame()`, `RenderObject::page()` and `RenderLayer::page()` are deleted in the closing step Z instead: about 700 rendering call sites are converted in P5 and P6, and no page-layer code uses these accessors.
- **D11. Interfaces are pure abstract classes with no data and no out-of-line non-virtual members.** Reference-counted interfaces derive from `WTF::AbstractRefCountedAndCanMakeWeakPtr` (or `AbstractThreadSafeRefCountedAndCanMakeWeakPtr`), so `RefPtr<Interface>` releases through the vtable. Every type in a signature is either a forward declaration or a header from the same layer or below. Data types that today live in page headers move into standalone headers in P0 (list in 2.11).
- **D12. Code under disabled `ENABLE()` flags is left alone.** `build/cut/cmakeconfig.h` sets `FULLSCREEN_API`, `POINTER_LOCK`, `DEVICE_ORIENTATION`, `VIDEO`, `MEDIA_STREAM`, `WEB_RTC`, `TOUCH_EVENTS`, `TEXT_AUTOSIZING`, `SERVICE_CONTROLS` and `ACCESSIBILITY_ISOLATED_TREE` to 0. That removes about 35% of the `DocumentFullscreen`/`DocumentImmersive`/device-orientation/media sites. The include ban reads real dependencies, so includes guarded by a disabled flag never trigger it. Interfaces declare no methods for disabled features. A package that hits one wraps it in the same `#if`.

## 2. The interface set

Lowest user decides the home directory. css < dom < style < render, so an interface used by css and dom lives in `css/`.

| Header (new) | Layer | Implemented by (page runtime) | Lower users |
|---|---|---|---|
| `css/ResourceRequester.h` | cssmodel | `CachedResourceLoader` | css values, style images, `StyleRuleImport`, `ImageLoader`, `LinkLoader`, svg, xml |
| `css/StyleEnvironment.h` | cssmodel | `LocalFrameServices` | media queries, style resolution, image sets, animation, rendering |
| `dom/DocumentHost.h` | dom | `LocalFrameServices` | `Document` and everything that asked `document.frame()`/`page()`/`loader()` |
| `dom/DocumentUIClient.h` | dom | `LocalFrameServices` (forwards to `Chrome`/`ChromeClient`) | dom, html (popups, choosers, validation, focus/form notifications) |
| `dom/DocumentInteraction.h` | dom | `LocalFrameServices` (forwards to `EventHandler`, `FocusController`, `PointerCaptureController`) | dom, html, rendering, svg |
| `dom/DocumentEditing.h` | dom | `editing/DocumentEditingController` (new; owns `FrameSelection`, `Editor`) | dom, html, rendering |
| `dom/AXNotificationSink.h` (+`.cpp`) | dom | `AXObjectCache` | dom, html, rendering, style |
| `dom/WindowServices.h` | dom | `LocalDOMWindow` | dom, html, css (`StyleMedia`), animation |
| `dom/BrowsingContext.h` | dom | `Frame` (Local and Remote) | `HTMLFrameOwnerElement`, `RenderWidget`, `RenderIFrame`, compositor |
| `dom/DocumentServicesProvider.h` (+`.cpp` with null implementations) | dom | `page/PageRuntimeServicesProvider` (new) | `Document` |
| `rendering/FrameViewHost.h` | render | `LocalFrameView` | rendering, layout, `LocalFrameViewBase`, `FrameView`, layout context |
| `rendering/ScrollingNodeRegistry.h` | render | `ScrollingCoordinator` | compositor, backing, scrollable areas |
| `rendering/LocalFrameViewBase.h` (+`.cpp`) | render | concrete render-level base of `LocalFrameView` (section 3) | rendering, style geometry |

Common header boilerplate (not repeated below): `#pragma once`, `namespace WebCore {`, forward declarations, `WTF_MAKE_TZONE_NON_HEAP_ALLOCATABLE` where WebKit's style lint asks for it.

### 2.1 `css/ResourceRequester.h`

Mined: `requestImage` 3, `requestCSSStyleSheet` 3, `requestFont`, `requestSVGDocument`, `requestXSLStyleSheet`, `requestUserCSSStyleSheet`, `incrementRequestCount`/`decrementRequestCount` 3, `cachedResource`, `clearPreloads`, `stopUnusedPreloadsTimer`, `defaultCachedResourceOptions` 10 (static). There are 17 `StyleImage::load(CachedResourceLoader&, ...)` virtuals; their parameter type changes. The signatures copy `loader/cache/CachedResourceLoader.h`. The cached-resource handle types stay as they are: they are G2's seam, and G1 allows them (stop set, section 6.1).

```cpp
// css/ResourceRequester.h
#include <WebCore/CachedResourceType.h>   // P0: enum CachedResource::Type moved out of CachedResource.h
#include <WebCore/ImageLoadingTypes.h>    // P0: enum class ImageLoading moved out of CachedResourceLoader.h
#include <WebCore/ResourceErrorOr.h>      // P0: alias moved out of CachedResourceLoader.h
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
class CachedCSSStyleSheet; class CachedFont; class CachedImage; class CachedResource;
class CachedResourceRequest; class CachedSVGDocument; class CachedXSLStyleSheet; class Document;
struct ResourceLoaderOptions; enum class ClearPreloadsMode : bool;

class ResourceRequester : public AbstractRefCountedAndCanMakeWeakPtr<ResourceRequester> {
public:
    virtual ~ResourceRequester() = default;

    virtual ResourceErrorOr<RefPtr<CachedImage>> requestImage(CachedResourceRequest&&, ImageLoading = ImageLoading::Immediate) = 0;
    virtual ResourceErrorOr<Ref<CachedCSSStyleSheet>> requestCSSStyleSheet(CachedResourceRequest&&) = 0;
    virtual CachedResourceHandle<CachedCSSStyleSheet> requestUserCSSStyleSheet(CachedResourceRequest&&) = 0; // impl passes its own Page
    virtual ResourceErrorOr<Ref<CachedFont>> requestFont(CachedResourceRequest&&, bool isSVG) = 0;
    virtual ResourceErrorOr<Ref<CachedSVGDocument>> requestSVGDocument(CachedResourceRequest&&) = 0;
    virtual ResourceErrorOr<Ref<CachedXSLStyleSheet>> requestXSLStyleSheet(CachedResourceRequest&&) = 0;
    virtual ResourceErrorOr<Ref<CachedResource>> requestLinkResource(CachedResourceType, CachedResourceRequest&&) = 0;

    virtual CachedResource* cachedResource(const URL&) const = 0;
    virtual bool imagesEnabled() const = 0;
    virtual bool autoLoadImages() const = 0;
    virtual bool shouldDeferImageLoad(const URL&) const = 0;
    virtual void incrementRequestCount(const CachedResource&) = 0;
    virtual void decrementRequestCount(const CachedResource&) = 0;
    virtual void clearPreloads(ClearPreloadsMode) = 0;
    virtual void stopUnusedPreloadsTimer() = 0;
    virtual Document* document() const = 0;
    virtual void setDocument(Document*) = 0;   // XMLDocumentParserScope swaps the loader's document

    // Replaces CachedResourceLoader::defaultCachedResourceOptions(); defined in css/ResourceRequester.cpp.
    static const ResourceLoaderOptions& defaultOptions();
};
```

`CachedResourceLoader` adds `final` overrides plus `void ref() const final { RefCounted::ref(); }` and the matching `deref()`. `Document::resourceRequester()` replaces `Document::cachedResourceLoader()` below the page layer.

### 2.2 `css/StyleEnvironment.h`

Mined: `frame()->pageZoomFactor` 15, `textZoomFactor` 5, `frameScaleFactor` 8, `page()->deviceScaleFactor` 6, `useDarkAppearance` 3, `MediaQueryFeatures.cpp` 37 lines (pointer/hover via `ChromeClient`, `mainFrame().virtualView()` for screen queries, `view()->layoutWidth/Height`, `mediaType`, `applicationManifest`, `frameOwnerElementAncestorsUseDarkAppearance`), `StyleAdjuster` (`initialScaleIgnoringContentSize`, `shouldBuildInteractionRegions`, `view()->pagination`), `StyleDocumentScope` (`view()->layoutSize`), `StyleImageSet` (`deviceScaleFactor`), `DocumentTimeline` (`displayNominalFramesPerSecond`). The viewport sizes are given to style as values, not as a view pointer. That also removes the style-to-render edge that G4 would otherwise have to cut.

```cpp
// css/StyleEnvironment.h
class Widget;
class StyleEnvironment {
public:
    virtual ~StyleEnvironment() = default;
    // zoom and scale
    virtual float pageZoomFactor() const = 0;
    virtual float textZoomFactor() const = 0;
    virtual float frameScaleFactor() const = 0;
    virtual float deviceScaleFactor() const = 0;
    virtual float initialScaleIgnoringContentSize() const = 0;
    // appearance
    virtual bool useDarkAppearance() const = 0;                        // Page::useDarkAppearance && settings
    virtual bool ownerElementAncestorsUseDarkAppearance() const = 0;   // walks the frame tree in the impl
    virtual OptionSet<StyleColorOptions> styleColorOptions() const = 0;
    // media queries
    virtual AtomString mediaType() const = 0;                          // LocalFrameView::mediaType
    virtual IntSize layoutSizeForMediaQueries() const = 0;             // view()->layoutWidth/layoutHeight
    virtual Widget* screenQueryWidget() const = 0;                     // main frame's view, for screenDepth()/screenSupportsExtendedColor()
    virtual FloatSize screenSize() const = 0;                          // LocalFrame::screenSize / Chrome::screenSize
    virtual std::optional<PointerCharacteristics> primaryPointingDevice() const = 0;
    virtual OptionSet<PointerCharacteristics> allPointingDevices() const = 0;
    virtual bool hoverSupportedByPrimaryPointingDevice() const = 0;
    virtual bool hoverSupportedByAnyAvailablePointingDevice() const = 0;
    virtual Headroom displayEDRHeadroom() const = 0;
    virtual bool isPrinting() const = 0;
    // viewport units and pagination
    virtual FloatSize sizeForCSSSmallViewportUnits() const = 0;
    virtual FloatSize sizeForCSSLargeViewportUnits() const = 0;
    virtual FloatSize sizeForCSSDynamicViewportUnits() const = 0;
    virtual FloatSize sizeForCSSDefaultViewportUnits() const = 0;
    virtual const Pagination& viewPagination() const = 0;              // LocalFrameView::pagination
    virtual bool shouldBuildInteractionRegions() const = 0;
    // animation clock
    virtual std::optional<FramesPerSecond> displayNominalFramesPerSecond() const = 0;
    virtual std::optional<FramesPerSecond> preferredRenderingUpdateFramesPerSecond() const = 0;
    virtual Seconds preferredRenderingUpdateInterval() const = 0;
    virtual bool imageAnimationEnabled() const = 0;
};
```

`Document::styleEnvironment()` returns `const StyleEnvironment*`: null when the document has no host, which matches today's `if (!document.frame())` guards. Callers that need defaults use the dom-level `NullStyleEnvironment` singleton (`DocumentServicesProvider.cpp`), whose values match today's no-frame fallbacks (zoom 1, scale 1, `"screen"`, empty sizes).

### 2.3 `dom/DocumentHost.h`

This is what `Document` and the dom, html, svg and xml code ask of "my frame and page". Mined: `loader()` 41 (`activeDocumentLoader` 8, `client` 7, `referrer` 3, `policyChecker` 3, `checkLoadComplete` 3, `changeLocation` 2, `submitForm`, `finishedParsing`, `dispatchOnloadEvents`, `checkCompleted`, `checkCallImplicitClose`, `completePageTransitionIfNeeded`, `didReachLayoutMilestone`, `scheduleRefreshIfNeeded`, `stopAllLoaders`, `userAgent`, `subresourceCachePolicy`, `shouldTreatURLAsSrcdocDocument`, `setOutgoingReferrer`, `prefetch`, `findFrameForNavigation`), `isMainFrame` 22, `tree` 14, `ownerElement` 7, `ownerRenderer` 7, `page()->mainFrame`/`localMainFrame` 8, `scheduleRenderingUpdate` 4, `isVisible` 6, `visibilityState`, `sessionID`/`usesEphemeralSession`/`canUseCredentialStorage`, `cookieJar` 4, `applyLinkDecorationFiltering` 7, `mainFrameURL` 3, `autofocusProcessed` 3/`setAutofocusProcessed` 3, `setUserDidInteractWithPage`, `isEditable`, `requestedLayoutMilestones` 2, `overrideViewportArguments` 2, `hasHadUserInteraction` 2, `invalidateContentEventRegionsIfNeeded` 2, `documentIsBeingReplaced`, `effectiveSandboxFlags`, `nonUtilityPageCount` 10, `didFinishLoadingImageForElement`.

```cpp
// dom/DocumentHost.h
class BrowsingContext; class CookieJar; class Document; class DocumentInteraction; class DocumentUIClient;
class Element; class Event; class FormSubmission; class HTMLFrameOwnerElement; class HTMLImageElement;
class LocalFrame; class LocalFrameViewBase; class ResourceResponse; class SVGImageElement; class StyleEnvironment;

class DocumentHost : public AbstractRefCountedAndCanMakeWeakPtr<DocumentHost> {
public:
    virtual ~DocumentHost() = default;

    // --- sibling services (same lifetime as the host; do not store) ---
    virtual const StyleEnvironment& styleEnvironment() const = 0;
    virtual DocumentUIClient& uiClient() = 0;
    virtual DocumentInteraction& interaction() = 0;
    virtual LocalFrameViewBase* frameView() const = 0;              // replaces document.view() below page
    virtual LocalFrame* localFrame() const = 0;                     // opaque back pointer for Document::frame(); never dereferenced below page

    // --- position in the frame tree ---
    virtual bool isMainFrame() const = 0;
    virtual bool isRootFrame() const = 0;
    virtual std::optional<FrameIdentifier> frameID() const = 0;
    virtual std::optional<PageIdentifier> pageID() const = 0;
    virtual HTMLFrameOwnerElement* ownerElement() const = 0;
    virtual Document* parentDocument() const = 0;                   // frame().tree().parent()->document()
    virtual Document* mainFrameDocument() const = 0;                // null when the main frame is remote
    virtual BrowsingContext* findFrameForNavigation(const AtomString& name, Document* activeDocument) = 0;
    virtual unsigned connectedSubframeCount() const = 0;
    virtual SandboxFlags effectiveSandboxFlags() const = 0;
    virtual bool documentIsBeingReplaced() const = 0;

    // --- load lifecycle (FrameLoader) ---
    virtual void didFinishParsing() = 0;                            // loader().finishedParsing()
    virtual void checkCompleted() = 0;
    virtual void checkLoadComplete() = 0;
    virtual void checkCallImplicitClose() = 0;
    virtual void dispatchOnloadEvents() = 0;
    virtual void completePageTransitionIfNeeded() = 0;
    virtual void didReachLayoutMilestone(OptionSet<LayoutMilestone>) = 0;
    virtual OptionSet<LayoutMilestone> requestedLayoutMilestones() const = 0;
    virtual void setDocumentVisualUpdatesAllowed(bool) = 0;
    virtual void stopAllLoaders() = 0;
    virtual FrameLoadState loadState() const = 0;                   // P0: FrameState enum moved to FrameLoadState.h
    virtual bool isLoadingMultipartContent() const = 0;             // ImageDocument
    virtual RefPtr<FragmentedSharedBuffer> mainResourceData() const = 0; // ImageDocument
    virtual void didExplicitOpen() = 0;
    virtual void advanceStatePastInitialEmptyDocument() = 0;
    virtual bool isInitialAboutBlank() const = 0;

    // --- loader facts ---
    virtual String referrer() const = 0;
    virtual String userAgent(const URL&) const = 0;
    virtual const ResourceResponse* mainResourceResponse() const = 0; // activeDocumentLoader()->response()
    virtual String responseMIMEType() const = 0;
    virtual URL responseURL() const = 0;
    virtual CachePolicy subresourceCachePolicy(const URL&) const = 0;
    virtual bool shouldTreatURLAsSrcdocDocument(const URL&) const = 0;
    virtual bool shouldSuppressTextInputFromEditing() const = 0;
    virtual void setOutgoingReferrer(const URL&) = 0;
    virtual void setTitle(const StringWithDirection&) = 0;          // DocumentLoader::setTitle via loader client
    virtual void startIconLoading() = 0;
    virtual void loadApplicationManifest() = 0;
    virtual OptionSet<AdvancedPrivacyProtections> advancedPrivacyProtections() const = 0;
    virtual AutoplayPolicy autoplayPolicy() const = 0;

    // --- navigation requests (anchors, forms, meta refresh, link prefetch) ---
    virtual void changeLocation(const URL&, const AtomString& target, Event*, const ReferrerPolicy&, ShouldOpenExternalURLsPolicy,
        std::optional<NewFrameOpenerPolicy>, const AtomString& downloadAttribute) = 0;
    virtual void submitForm(Ref<FormSubmission>&&) = 0;
    virtual void scheduleRefreshIfNeeded(Document&, const String& content, IsMetaRefresh) = 0;
    virtual void prefetch(const URL&, const Vector<String>& tags, std::optional<ReferrerPolicy>, bool lowPriority) = 0;
    virtual URL applyLinkDecorationFiltering(const URL&, LinkDecorationFilteringTrigger) const = 0;

    // --- page facts ---
    virtual PAL::SessionID sessionID() const = 0;
    virtual bool usesEphemeralSession() const = 0;
    virtual bool canUseCredentialStorage() const = 0;
    virtual CookieJar* cookieJar() const = 0;
    virtual const URL& mainFrameURL() const = 0;
    virtual bool isVisible() const = 0;
    virtual VisibilityState visibilityState() const = 0;
    virtual bool isEditablePage() const = 0;
    virtual bool autofocusProcessed() const = 0;
    virtual void setAutofocusProcessed() = 0;
    virtual void setUserDidInteractWithPage(bool) = 0;
    virtual bool hasHadUserInteraction() const = 0;
    virtual void setHasHadUserInteraction() = 0;
    virtual const ViewportArguments* overrideViewportArguments() const = 0;
    virtual UserInterfaceLayoutDirection userInterfaceLayoutDirection() const = 0;
    virtual std::optional<Seconds> customHTMLTokenizerTimeDelay() const = 0; // HTMLParserScheduler

    // --- rendering-update scheduling ---
    virtual void scheduleRenderingUpdate(OptionSet<RenderingUpdateStep>) = 0;
    virtual void invalidateContentEventRegionsIfNeeded(InvalidateContentEventRegionsReason) = 0;
    virtual void didFinishLoadingImageForElement(HTMLImageElement&) = 0;
    virtual void didFinishLoadingImageForSVGImage(SVGImageElement&) = 0;
    virtual void updateIsPlayingMedia() = 0;
    virtual MediaProducerMutedStateFlags mutedState() const = 0;

    // --- console ---
    virtual void addConsoleMessage(MessageSource, MessageLevel, const String&) = 0;
};
```

`Page::nonUtilityPageCount()` (10 asserts and guards in `SMILTimeContainer`) becomes the static `DocumentServicesProvider::nonUtilityPageCount()`, a counter in `dom/` that `Page` increments and decrements. `Page::maxNumberOfFrames` (a constant used by `Node.cpp` and `NodeRareData.cpp`) moves to `dom/FrameLimits.h`.

### 2.4 `dom/DocumentUIClient.h`

These are the chrome calls from dom and html. Mined: `chrome().client()` 63 (fullscreen and immersive calls are excluded as `#if`-dead), `createPopupMenu`, `createSearchPopupMenu` 3, `createDataListSuggestionPicker`, `createColorChooser`, `createDateTimeChooser`, `runOpenPanel`, `loadIconForFiles`, `registerPopupOpeningObserver`/`unregister`, `didReceiveDocType` 2, `focusedElementChanged`, `dispatchViewportPropertiesDidChange`, `dispatchDisabledAdaptationsDidChange`, `validationMessageClient` 2, `scheduleValidationMessageUpdate`.

```cpp
// dom/DocumentUIClient.h
class ColorChooser; class ColorChooserClient; class DataListSuggestionPicker; class DataListSuggestionsClient;
class DateTimeChooser; class DateTimeChooserClient; class Element; class FileChooser; class FileIconLoader;
class HTMLInputElement; class HTMLSelectElement; class HTMLTextFormControlElement; class PopupMenu; class PopupMenuClient;
class PopupOpeningObserver; class SearchPopupMenu; struct FocusOptions;

class DocumentUIClient {
public:
    virtual ~DocumentUIClient() = default;
    // form-control UI
    virtual RefPtr<PopupMenu> createPopupMenu(PopupMenuClient&) const = 0;
    virtual RefPtr<SearchPopupMenu> createSearchPopupMenu(PopupMenuClient&) const = 0;
    virtual RefPtr<DataListSuggestionPicker> createDataListSuggestionPicker(DataListSuggestionsClient&) = 0;
    virtual RefPtr<ColorChooser> createColorChooser(ColorChooserClient&, const Color& initialColor) = 0;
    virtual RefPtr<DateTimeChooser> createDateTimeChooser(DateTimeChooserClient&) = 0;
    virtual void runOpenPanel(FileChooser&) = 0;
    virtual void loadIconForFiles(const Vector<String>&, FileIconLoader&) = 0;
    virtual void registerPopupOpeningObserver(PopupOpeningObserver&) = 0;
    virtual void unregisterPopupOpeningObserver(PopupOpeningObserver&) = 0;
    virtual bool canShowDataListSuggestionLabels() const = 0;
    virtual void handleAutoFillButtonClick(HTMLInputElement&) = 0;
    virtual void didProgrammaticallyClearTextFormControl(const HTMLTextFormControlElement&) = 0;
    virtual void inputElementDidResignStrongPasswordAppearance(HTMLInputElement&) = 0;
    virtual void performSwitchHapticFeedback() = 0;
    virtual bool showDataDetectorsUIForElement(const Element&, const Event&) = 0;
    // validation bubbles (ValidationMessageClient)
    virtual void showValidationMessage(const Element& anchor, const String& message) = 0;
    virtual void hideValidationMessage(const Element& anchor) = 0;
    virtual bool isValidationMessageVisible(const Element& anchor) const = 0;
    virtual void scheduleValidationMessageUpdate(ValidatedFormListedElement&, HTMLElement& anchor) = 0;
    // focus and form notifications
    virtual void focusedElementChanged(Element*, const FocusOptions&, BroadcastFocusedElement) = 0;
    virtual void elementDidFocus(Element&, const FocusOptions&) = 0;
    virtual void elementDidRefocus(Element&, const FocusOptions&) = 0;
    virtual void elementDidBlur(Element&) = 0;
    virtual void focusedSelectElementDidChangeOptions(const HTMLSelectElement&) = 0;
    virtual void focusedElementDidChangeReadOnly(Element&) = 0;
    virtual void focusedElementDidChangeInputMode(Element&, InputMode) = 0;
    virtual bool shouldNotifyOnFormChanges() = 0;
    virtual void didAssociateFormControls(const Vector<Ref<Element>>&) = 0;
    // document-level notifications
    virtual void didReceiveDocType() = 0;
    virtual void dispatchViewportPropertiesDidChange(const ViewportArguments&) const = 0;
    virtual void dispatchDisabledAdaptationsDidChange(const OptionSet<DisabledAdaptations>&) const = 0;
    virtual void themeColorChanged() const = 0;
    virtual void wheelEventHandlersChanged(bool hasHandlers) = 0;
    virtual void didInvalidateDocumentMarkerRects() = 0;
    virtual void imageOrMediaDocumentSizeChanged(const IntSize&) = 0;
};
```

### 2.5 `dom/DocumentInteraction.h`

These are the event-handling and focus hooks. Mined: `eventHandler()` 41 (`setCapturingMouseEventsElement` 9, `lastKnownMousePosition` 5, `tabsToLinks` 2, `scheduleCursorUpdate` 2, `nodeWillBeRemoved` 2, `autoscroll*` 6, `default*EventHandler` 4, `scheduleHoverStateUpdate`, `dispatchFakeMouseMoveEventSoonInQuad`, `isHandlingWheelEvent`, `mousePressed`, `resizeLayerDestroyed`, `accessibilityPreventsEventPropagation`, `needsKeyboardEventDisambiguationQuirks`), `focusController()` 18 (`isActive` 8, `isFocused` 4, `setFocusedElement` 2, `focusedFrame` 2, `advanceFocus`), `pointerCaptureController()` 6, `LocalFrameView::scrollRectToVisible` 6 (static; called from `Element` and `RenderLayer`).

```cpp
// dom/DocumentInteraction.h
class Element; class KeyboardEvent; class Node; class RenderBox; class RenderElement; class RenderObject;
class TextEvent; class WheelEvent; struct FocusEventData; struct FocusOptions; struct ScrollRectToVisibleOptions;

class DocumentInteraction {
public:
    virtual ~DocumentInteraction() = default;
    // focus (FocusController)
    virtual bool isPageActive() const = 0;                          // focusController().isActive()
    virtual bool isPageFocused() const = 0;                         // focusController().isFocused()
    virtual bool isFocusedDocument(const Document&) const = 0;      // focusedFrame() == this frame
    virtual bool setFocusedElement(Element*, const FocusOptions&, BroadcastFocusedElement) = 0;
    virtual bool advanceFocus(FocusDirection, KeyboardEvent*, bool initialFocus) = 0;
    virtual bool tabsToLinks(KeyboardEvent*) const = 0;
    virtual bool tabsToLinks(const FocusEventData&) const = 0;
    virtual bool tabsToAllFormControls(KeyboardEvent*) const = 0;
    // pointer, mouse and hover state (EventHandler)
    virtual void setCapturingMouseEventsElement(RefPtr<Element>&&) = 0;
    virtual DoublePoint lastKnownMousePosition() const = 0;
    virtual DoublePoint lastKnownMouseGlobalPosition() const = 0;
    virtual bool mousePressed() const = 0;
    virtual bool isHandlingWheelEvent() const = 0;
    virtual void scheduleHoverStateUpdate() = 0;
    virtual void scheduleCursorUpdate() = 0;
    virtual void dispatchFakeMouseMoveEventSoonInQuad(const FloatQuad&) = 0;
    virtual void nodeWillBeRemoved(Node&) = 0;                      // EventHandler + PointerCaptureController
    // autoscroll
    virtual RenderBox* autoscrollRenderer() const = 0;
    virtual bool autoscrollInProgress() const = 0;
    virtual void updateAutoscrollRenderer() = 0;
    virtual void stopAutoscrollTimer(bool rendererIsBeingDestroyed) = 0;
    virtual void startPanScrolling(RenderElement&) = 0;
    virtual void setMouseDownMayStartAutoscroll() = 0;
    virtual void resizeLayerDestroyed() = 0;
    // default event actions (Node/Element::defaultEventHandler)
    virtual void defaultKeyboardEventHandler(KeyboardEvent&) = 0;
    virtual void defaultTextInputEventHandler(TextEvent&) = 0;
    virtual void defaultWheelEventHandler(Node*, WheelEvent&) = 0;
    virtual bool accessibilityPreventsEventPropagation(KeyboardEvent&) = 0;
    virtual bool needsKeyboardEventDisambiguationQuirks() const = 0;
    virtual OptionSet<PlatformEventModifier> accessKeyModifiers() const = 0; // EventHandler::accessKeyModifiers (static today)
    // pointer capture (PointerCaptureController)
    virtual ExceptionOr<void> setPointerCapture(Element&, PointerID) = 0;
    virtual ExceptionOr<void> releasePointerCapture(Element&, PointerID) = 0;
    virtual bool hasPointerCapture(Element&, PointerID) = 0;
    virtual void elementWasRemoved(Element&) = 0;
    // scrolling an element into view (static LocalFrameView::scrollRectToVisible today)
    virtual bool scrollRectToVisible(const LayoutRect& absoluteRect, const RenderObject&, bool insideFixed, const ScrollRectToVisibleOptions&) = 0;
};
```

### 2.6 `dom/DocumentEditing.h`

Today `Document` owns `UniqueRef<FrameSelection> m_selection` (built in the constructor) and `std::unique_ptr<Editor> m_editor` (built lazily). Both move into `editing/DocumentEditingController`, and `Document` holds `std::unique_ptr<DocumentEditing>`. Mined: `selection().nodeWillBeRemoved` 3, `textWasReplaced` 2, `willBeRemovedFromFrame`, `updateFromAssociatedLiveRange`, `revealSelection` 2, `setSelection`, `moveWithoutValidationTo`, `isFocusedAndActive` 8, `setNeedsSelectionUpdate` 4, `setCaretRectNeedsUpdate`, `paintCaret`, `caretRendererWithoutUpdatingLayout`, `caretAnimator().serviceCaretAnimation`, `shouldShowBlockCursor`, `contains(LayoutPoint)`, `shouldChangeSelection`; `editor()` 18 (`behavior` 4, composition 7, writing suggestions 5, `markedTextMatchesAreHighlighted` 2, `textField*` 4, `shouldBeginEditing`, `did{Begin,End}Editing`, `markMisspellingsAndBadGrammar`, `clearMisspellingsAndBadGrammar`, `doTextFieldCommandFromEvent`, `shouldDrawVisuallyContiguousBidiSelection`, `renderLayerDidScroll`, `dictationAlternativesForMarker`, `command`); `dragCaretController()` 5; `textEffectController()` 4.

```cpp
// dom/DocumentEditing.h
#include <WebCore/EditingBehavior.h>     // header-only value class (reclassified down, D5)
#include <WebCore/SetSelectionOptions.h> // P0: FrameSelection::SetSelectionOption etc. moved out
class CaretAnimator; class CharacterData; class CompositionHighlight; class CompositionUnderline; class DocumentMarker;
class GraphicsContext; class KeyboardEvent; class Node; class Position; class RenderBlock; class RenderInline;
class RenderLayer; class Text; class VisibleSelection; struct SimpleRange; struct WritingSuggestionData;

class DocumentEditing : public CanMakeCheckedPtr<DocumentEditing> {
public:
    virtual ~DocumentEditing() = default;
    // DOM mutation notifications (Document, ContainerNode, CharacterData, Range)
    virtual void nodeWillBeRemoved(Node&) = 0;                      // FrameSelection + DragCaretController
    virtual void textWasReplaced(CharacterData&, unsigned offset, unsigned oldLength, unsigned newLength) = 0;
    virtual void updateFromAssociatedLiveRange() = 0;
    virtual void willBeRemovedFromFrame() = 0;                      // selection + editor clear
    virtual void documentWillBeDestroyed() = 0;
    // selection state (FrameSelection)
    virtual const VisibleSelection& selection() const = 0;
    virtual void setSelection(const VisibleSelection&, OptionSet<SetSelectionOption>, AXTextStateChangeIntent, CursorAlignOnScroll, TextGranularity) = 0;
    virtual void moveWithoutValidationTo(const Position&, const Position&, bool selectionHasDirection, OptionSet<SetSelectionOption>, const AXTextStateChangeIntent&) = 0;
    virtual bool shouldChangeSelection(const VisibleSelection&) const = 0;
    virtual void revealSelection(const RevealSelectionOptions&) = 0;
    virtual void setNeedsSelectionUpdate(RevealSelectionAfterUpdate) = 0;
    virtual void setCaretRectNeedsUpdate() = 0;
    virtual bool isFocusedAndActive() const = 0;
    virtual bool selectionContains(const LayoutPoint&) const = 0;
    // caret painting (rendering)
    virtual RenderBlock* caretRendererWithoutUpdatingLayout() const = 0;
    virtual void paintCaret(GraphicsContext&, const LayoutPoint&) = 0;
    virtual bool shouldShowBlockCursor() const = 0;
    virtual CaretAnimator& caretAnimator() = 0;
    virtual void serviceCaretAnimation() = 0;
    virtual RenderBlock* dragCaretRenderer() const = 0;
    virtual void paintDragCaret(GraphicsContext&, const LayoutPoint&) const = 0;
    virtual bool dragCaretIsContentEditable() const = 0;
    // editor state read by rendering (Editor)
    virtual EditingBehavior behavior() const = 0;
    virtual bool markedTextMatchesAreHighlighted() const = 0;
    virtual bool shouldDrawVisuallyContiguousBidiSelection() const = 0;
    virtual Text* compositionNode() const = 0;
    virtual unsigned compositionStart() const = 0;
    virtual unsigned compositionEnd() const = 0;
    virtual const Vector<CompositionUnderline>& customCompositionUnderlines() const = 0;
    virtual const Vector<CompositionHighlight>& customCompositionHighlights() const = 0;
    virtual RenderInline* writingSuggestionRenderer() const = 0;
    virtual void setWritingSuggestionRenderer(RenderInline&) = 0;
    virtual WritingSuggestionData* writingSuggestionData() const = 0;
    virtual Node* nodeBeforeWritingSuggestions() const = 0;
    virtual Vector<String> dictationAlternativesForMarker(const DocumentMarker&) = 0;
    virtual void renderLayerDidScroll(const RenderLayer&) = 0;
    // editing lifecycle driven by dom/html (Editor)
    virtual bool shouldBeginEditing(const SimpleRange&) = 0;
    virtual void didBeginEditing() = 0;
    virtual void didEndEditing() = 0;
    virtual void textFieldDidBeginEditing(Element&) = 0;
    virtual void textFieldDidEndEditing(Element&) = 0;
    virtual void textDidChangeInTextField(Element&) = 0;
    virtual void textDidChangeInTextArea(Element&) = 0;
    virtual bool doTextFieldCommandFromEvent(Element&, KeyboardEvent*) = 0;
    virtual void markMisspellingsAndBadGrammar(const VisibleSelection&) = 0;
    virtual void clearMisspellingsAndBadGrammar(const VisibleSelection&) = 0;
    virtual String selectedText() const = 0;
    virtual bool executeCommand(const String& name, bool userInterface, const String& value) = 0; // Document::execCommand
    virtual bool isCommandEnabled(const String& name) = 0;          // queryCommand*
    // text effects (TextEffectController); dead on GTK but compiled
    virtual void removeTextEffects() = 0;
};
```

`Document::editor()` and `Document::selection()` stay declared in `Document.h`. They are defined in `editing/DocumentEditingController.h` as `downcast<DocumentEditingController>(*m_editing).editor()` and `.selection()`. `LocalFrame::editor()`/`selection()` in `LocalFrameInlines.h` keep forwarding through the document.

### 2.7 `dom/AXNotificationSink.h`

Mined: about 60 distinct `AXObjectCache` methods called from lower layers (`valueChanged` 10, `accessibilityEnabled` 7, `childrenChanged` 5, `remove` 5, `postARIANotifyNotification` 4, `onPaint` 4, `onStyleChange` 2, and others). The signatures copy `accessibility/AXObjectCache.h`. `AXObjectCache` adds `override` to each and moves the inline header bodies (`childrenChanged(Node&)`, `willUpdateObjectRegions`) into `AXObjectCache.cpp` or `AXObjectCacheInlines.h`.

```cpp
// dom/AXNotificationSink.h
class Document; class Element; class HTMLDetailsElement; class HTMLElement; class HTMLInputElement; class HTMLSelectElement;
class HTMLSlotElement; class HTMLTextFormControlElement; class Node; class QualifiedName; class RenderBlockFlow;
class RenderElement; class RenderObject; class RenderText; class RenderWidget; class Widget; struct AriaNotifyOptions;
namespace Style { class ComputedStyle; enum class Change : uint8_t; enum class Difference : uint8_t; }

class AXNotificationSink : public CanMakeWeakPtr<AXNotificationSink>, public CanMakeCheckedPtr<AXNotificationSink> {
public:
    virtual ~AXNotificationSink() = default;
    static bool accessibilityEnabled();            // dom-level flag; AXObjectCache::enableAccessibility() sets it
    static void setAccessibilityEnabled(bool);
    static bool isRelationAttribute(const QualifiedName&); // moved from AXObjectCache (pure attribute table)

    // tree and renderer lifecycle
    virtual void childrenChanged(Node&) = 0;
    virtual void childrenChanged(RenderObject&) = 0;
    virtual void remove(Node&) = 0;
    virtual void remove(RenderObject&) = 0;
    virtual void onRendererCreated(Node&) = 0;
    virtual void onDocumentRenderTreeCreation(const Document&) = 0;
    virtual void prepareForDocumentDestruction(const Document&) = 0;
    virtual void onTopDocumentLoaded(RenderObject&) = 0;
    virtual void onNonTopDocumentLoaded(RenderObject&) = 0;
    virtual void onLaidOutInlineContent(const RenderBlockFlow&) = 0;
    virtual void onTextRunsChanged(const RenderObject&) = 0;
    virtual void onWidgetVisibilityChanged(RenderWidget&) = 0;
    virtual void onInertOrVisibilityChange(RenderElement&) = 0;
    virtual void onPaint(const RenderObject&, IntRect&&) const = 0;
    virtual void onPaint(const Widget&, IntRect&&) const = 0;
    virtual void onAccessibilityPaintFinished() = 0;
    virtual void willUpdateObjectRegions() = 0;
    // style changes
    virtual void onStyleChange(Element&, OptionSet<Style::Change>, const Style::ComputedStyle* oldStyle, const Style::ComputedStyle* newStyle) = 0;
    virtual void onStyleChange(RenderText&, Style::Difference, const Style::ComputedStyle* oldStyle, const Style::ComputedStyle& newStyle) = 0;
    virtual bool onTextColorChange(Element&, const Style::ComputedStyle*, const Style::ComputedStyle*) = 0;
    virtual bool onFontChange(Element&, const Style::ComputedStyle*, const Style::ComputedStyle*) = 0;
    // attributes, relations, state
    virtual void deferAttributeChangeIfNeeded(Element&, const QualifiedName&, const AtomString& oldValue, const AtomString& newValue) = 0;
    virtual void updateRelations(Element&, const QualifiedName&) = 0;
    virtual void trackRelationAttributeElement(Element&) = 0;
    virtual void handleReferenceTargetChanged() = 0;
    virtual void appendToIdCache(Element&, const AtomString&) = 0;  // exact signatures of the two cache hooks copied in P0
    virtual void appendToNameCache(Element&, const AtomString&) = 0;
    virtual void valueChanged(Element&) = 0;
    virtual void checkedStateChanged(Element&) = 0;
    virtual void onValidityChange(Element&) = 0;
    virtual void onSelectedOptionChanged(Element&) = 0;
    virtual void onSelectedOptionChanged(HTMLSelectElement&, int optionIndex) = 0;
    virtual void onRadioGroupMembershipChanged(HTMLElement&) = 0;
    virtual void onPopoverToggle(const HTMLElement&) = 0;
    virtual void onDetailsSummarySlotChange(const HTMLDetailsElement&) = 0;
    virtual void onSlottedContentChange(const HTMLSlotElement&) = 0;
    virtual void onTextSecurityChanged(HTMLInputElement&) = 0;
    virtual void autofillTypeChanged(HTMLInputElement&) = 0;
    virtual void setWillPresentDatePopover(bool) = 0;
    virtual void onTitleChange(Document&) = 0;
    virtual void handlePageEditibilityChanged(Document&) = 0;
    virtual void onFocusChange(Element* oldElement, Element* newElement) = 0;
    virtual void onEventListenerAdded(Node&, const AtomString& eventType) = 0;
    virtual void onEventListenerRemoved(Node&, const AtomString& eventType) = 0;
    virtual void onEditableTextValueChanged(Node&) = 0;
    virtual void deferRecomputeIsIgnored(Element*) = 0;
    virtual void deferRecomputeIsIgnoredIfNeeded(Element*) = 0;
    virtual void deferSelectedChildrenChangedIfNeeded(Element&) = 0;
    virtual void deferTextChangedIfNeeded(Node*) = 0;
    virtual void deferTextReplacementNotificationForTextControl(HTMLTextFormControlElement&, const String& previousValue) = 0;
    virtual void postARIANotifyNotification(Node&, const String&, const AriaNotifyOptions&) = 0;
    virtual void postNotification(Node*, AXNotification) = 0;       // AXNotification enum: P0 moves AXNotifications.h to dom/
    virtual void postNotification(RenderObject*, AXNotification) = 0;
    virtual void performDeferredCacheUpdate(ForceLayout) = 0;
    virtual void invalidateCacheForDocument() = 0;                  // exact signature copied in P0
    virtual void didPopulate() = 0;                                 // exact signature copied in P0
};
```

`Document::axSink()` returns `AXNotificationSink*`. It follows today's `existingAXObjectCache()` rule: the top document's sink, null when accessibility is off. `Document::ensureAXSink()` replaces `axObjectCache()`. `Document::existingAXObjectCache()` and `axObjectCache()` stay as page-layer inline accessors in `accessibility/AXObjectCacheDocument.h` (D10).

### 2.8 `dom/WindowServices.h`

Mined from dom, html, css and animation uses of `window()`/`m_domWindow`: `consumeTransientActivation` 4, `ensureCustomElementRegistry` 3, `closeWatcherManager` 3, `printErrorMessage` 2, `performance` 2, `lastActivationTimestamp` 2, `visualViewport` 2, `dispatchEvent` 2 (that one is `EventTarget`, so it is fine), `hasTransientActivation`, `notifyActivated`, `hasHistoryActionActivation`, `consumeHistoryActionUserActivation`, `nowTimestamp`, `frozenNowTimestamp`, `dispatchLoadEvent`, `willDetachDocumentFromFrame`, `didSecureTransitionTo`, `frameDestroyed`, `resetUnlessSuspendedForDocumentSuspension`, `increment/decrementScrollEventListenersCount`, `scrollTo`, `matchMedia`, `getSelection`.

```cpp
// dom/WindowServices.h
class CloseWatcherManager; class CustomElementRegistry; class DOMSelection; class EventTarget; class Performance; class VisualViewport;
class WindowServices : public AbstractRefCountedAndCanMakeWeakPtr<WindowServices> {
public:
    virtual ~WindowServices() = default;
    virtual EventTarget& eventTarget() = 0;                         // the window as an event target (dispatch, listeners)
    virtual void dispatchLoadEvent() = 0;
    virtual void willDetachDocumentFromFrame() = 0;
    virtual void frameDestroyed() = 0;
    virtual void resetUnlessSuspendedForDocumentSuspension() = 0;
    virtual void didSecureTransitionTo(Document&) = 0;
    virtual ReducedResolutionSeconds nowTimestamp() const = 0;
    virtual ReducedResolutionSeconds frozenNowTimestamp() const = 0;
    virtual Performance& performance() const = 0;
    // user activation
    virtual bool hasTransientActivation() const = 0;
    virtual bool consumeTransientActivation() = 0;
    virtual void notifyActivated(MonotonicTime) = 0;
    virtual MonotonicTime lastActivationTimestamp() const = 0;
    virtual bool hasHistoryActionActivation() const = 0;
    virtual bool consumeHistoryActionUserActivation() = 0;
    // misc DOM APIs reached from dom/html
    virtual CloseWatcherManager& closeWatcherManager() = 0;
    virtual CustomElementRegistry& ensureCustomElementRegistry() = 0;
    virtual VisualViewport& visualViewport() = 0;
    virtual DOMSelection* getSelection() = 0;
    virtual void incrementScrollEventListenersCount() = 0;
    virtual void decrementScrollEventListenersCount() = 0;
    virtual void printErrorMessage(const String&) const = 0;
};
```

`Document::windowServices()` returns `WindowServices*`. `Document::window()` (returns `LocalDOMWindow*`) becomes a page-layer inline in `page/LocalDOMWindow.h`: `static_cast<LocalDOMWindow*>(m_window.get())`.

### 2.9 `dom/BrowsingContext.h`

`HTMLFrameOwnerElement` holds `WeakPtr<Frame> m_contentFrame`. `RenderWidget`, `RenderIFrame` and the compositor reach the child frame's view and document through it.

```cpp
// dom/BrowsingContext.h
class Document; class HTMLFrameOwnerElement; class LocalFrameViewBase; class Widget;
class BrowsingContext : public AbstractThreadSafeRefCountedAndCanMakeWeakPtr<BrowsingContext> {
public:
    virtual ~BrowsingContext() = default;
    virtual bool isLocal() const = 0;
    virtual FrameIdentifier browsingContextID() const = 0;
    virtual Document* contentDocument() const = 0;                  // null for remote frames
    virtual LocalFrameViewBase* contentFrameView() const = 0;       // null for remote frames
    virtual Widget* contentWidget() const = 0;                      // Frame::virtualView()
    virtual void disconnectOwnerElement() = 0;
    virtual void ownerElementDidChangeSandboxFlags(SandboxFlags) = 0; // updateSandboxFlags(flags, NotifyUIProcess::Yes)
    virtual void frameDetached() = 0;
};
```

`Frame` already derives from `ThreadSafeRefCounted<Frame, WTF::DestructionThread::Main>`. It adds `BrowsingContext` with `ref()`/`deref()` forwarding. `HTMLFrameOwnerElement::contentFrame()` (returns `Frame*`, used by page code) becomes a page-layer inline in `page/FrameInlines.h`.

### 2.10 `dom/DocumentServicesProvider.h`

```cpp
// dom/DocumentServicesProvider.h
class AXNotificationSink; class Document; class DocumentEditing; class DocumentHost; class ResourceRequester; class WindowServices;
class DocumentServicesProvider {
public:
    virtual ~DocumentServicesProvider() = default;
    virtual std::unique_ptr<DocumentEditing> createEditing(Document&) = 0;
    virtual std::unique_ptr<AXNotificationSink> createAXSink(Document& topDocument) = 0;  // returns null when AX is off
    virtual Ref<ResourceRequester> createResourceRequester(Document&, DocumentHost*) = 0;
    virtual RefPtr<WindowServices> createWindow(Document&) = 0;

    static DocumentServicesProvider& current();          // registered provider, or the null provider
    static void registerProvider(DocumentServicesProvider&); // Page::Page calls this once (std::once_flag)
    static unsigned nonUtilityPageCount();
    static void incrementNonUtilityPageCount();
    static void decrementNonUtilityPageCount();
};
```

`dom/DocumentServicesProvider.cpp` defines the null provider. `NullDocumentEditing` keeps a `VisibleSelection` so that `Range` and `Selection` logic works in the pure-dom crate. There is no AX sink. `NullResourceRequester` returns `ResourceError` for every request (the Phase 1 `ResourceProvider` can later implement `ResourceRequester` directly). `createWindow` returns null. `page/PageRuntimeServicesProvider.{h,cpp}` builds `DocumentEditingController`, `AXObjectCache`, `CachedResourceLoader::create(host ? frame's activeDocumentLoader : nullptr)` and `LocalDOMWindow::create`.

### 2.11 `rendering/FrameViewHost.h` and `rendering/ScrollingNodeRegistry.h`

`FrameViewHost` covers what render objects, the layout context, `FrameView` and `LocalFrameViewBase` need from the page runtime. Mined from rendering and layout: `page().chrome().client()` 20 (`graphicsLayerFactory` 2, `attachRootGraphicsLayer` 2, `ensureScrollbarsController` 3, `didLayout`, `didFlushCompositingLayers`, `didStart/EndOverflowScroll`, `didAddHeader/FooterLayer`, `allowedCompositingTriggers`, `shouldUseTiledBackingForFrameView`, `isUsingUISideCompositing`, `hasStablePageScaleFactor`, `setNeedsFixedContainerEdgesUpdate`, `pageExtendedBackgroundColorDidChange`), `chrome().createSearchPopupMenu` 3, `scrollingCoordinator` 18, `addRelevantUnpaintedObject` 8/`addRelevantRepaintedObject` 4, `shouldBuildEditableRegion` 6, `pageOverlayController` 5 (`overlayCount`, `layerWithDocumentOverlays`, `hasDocumentOverlays`), `focusController().isActive` 5, `wheelEventTestMonitor` 4, `scheduleRenderingUpdate` 4, `applyLinkDecorationFiltering` 4, `displayEDRHeadroom` 3, `deviceScaleFactor` 3, `setIsPainting`/`isPainting` 3, `pagination` 2, `pageScaleFactor` 2, `lastRenderingUpdateTimestamp` 2, `isVisible`/`isInWindow` 4, `imageAnimationEnabled` 2, `hasLocalDataForURL` 2, `compositingPolicyOverride` 2, `zoomedOutPageScaleFactor`, `delegatesScaling`, `underPageBackgroundColorOverride`, `fixedContainerEdges`, `hdrLayersRequireTonemapping`, `inLowQualityImageInterpolationMode`, `preferredFilterRenderingModes` 2, `performanceLoggingClient`, `textAutosizingWidth`; `frame()` 98 (`rootFrame`/`isRootFrame` 16, `isMainFrame` 8, `ownerRenderer` 5, `tree` 4, `ownerElement` 3, `frameID`, `frameScaleFactor` 3, `visiblePositionForPoint`, `rangeForPoint`, `deviceOrPageScaleFactorChanged`); `FrameView.cpp` 39 page lookups; `LocalFrameViewLayoutContext.cpp` 13.

```cpp
// rendering/FrameViewHost.h
class Frame; class GraphicsLayer; class GraphicsLayerFactory; class HTMLFrameOwnerElement; class LocalFrameViewBase;
class PopupMenuClient; class RenderLayer; class RenderObject; class RenderWidget; class ScrollAnimator;
class ScrollableArea; class ScrollingNodeRegistry; class SearchPopupMenu;

class FrameViewHost {
public:
    virtual ~FrameViewHost() = default;
    // frame tree
    virtual bool isMainFrame() const = 0;
    virtual bool isRootFrame() const = 0;
    virtual std::optional<FrameIdentifier> frameID() const = 0;
    virtual LocalFrameViewBase* rootFrameView() const = 0;          // frame().rootFrame().view()
    virtual LocalFrameViewBase* parentFrameView() const = 0;
    virtual LocalFrameViewBase* localMainFrameView() const = 0;
    virtual RenderWidget* ownerRenderer() const = 0;
    virtual HTMLFrameOwnerElement* ownerElement() const = 0;
    virtual void forEachChildFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>&) const = 0; // frame().tree() walks
    // page metrics and state
    virtual float deviceScaleFactor() const = 0;
    virtual float pageScaleFactor() const = 0;
    virtual float zoomedOutPageScaleFactor() const = 0;
    virtual bool delegatesScaling() const = 0;
    virtual bool isPageVisible() const = 0;
    virtual bool isInWindow() const = 0;
    virtual bool isPageActive() const = 0;                          // focusController().isActive()
    virtual int pageHeaderHeight() const = 0;                       // FrameView::headerHeight
    virtual int pageFooterHeight() const = 0;
    virtual FloatBoxExtent obscuredContentInsets(InsetType) const = 0;
    virtual CornerRadii scrollbarAvoidanceCornerRadii() const = 0;
    virtual float visibleContentScaleFactor() const = 0;
    virtual HostWindow* hostWindow() const = 0;                     // Chrome (already an abstract platform class)
    virtual void invalidateContentsAndRootView(const IntRect&) = 0;
    virtual void recommendedScrollbarStyleDidChange(ScrollbarStyle) = 0;
    virtual const Pagination& pagePagination() const = 0;
    virtual bool imageAnimationEnabled() const = 0;
    virtual bool inLowQualityImageInterpolationMode() const = 0;
    virtual OptionSet<FilterRenderingMode> preferredFilterRenderingModes(const GraphicsContext&) const = 0;
    virtual Headroom displayEDRHeadroom() const = 0;
    virtual bool hdrLayersRequireTonemapping() const = 0;
    virtual Color underPageBackgroundColorOverride() const = 0;
    virtual bool shouldBuildInteractionRegions() const = 0;
    virtual bool shouldBuildEditableRegion() const = 0;
    virtual MonotonicTime lastRenderingUpdateTimestamp() const = 0;
    virtual void scheduleRenderingUpdate(OptionSet<RenderingUpdateStep>) = 0;
    virtual void setPageIsPainting(bool) = 0;
    virtual bool pageIsPainting() const = 0;
    virtual bool hasLocalDataForURL(const URL&) const = 0;
    virtual URL applyLinkDecorationFiltering(const URL&, LinkDecorationFilteringTrigger) const = 0;
    // paint milestones and contentful paint (Page)
    virtual void addRelevantRepaintedObject(const RenderObject&, const LayoutRect&) = 0;
    virtual void addRelevantUnpaintedObject(const RenderObject&, const LayoutRect&) = 0;
    virtual void didLayout(bool isScrollRelatedLayout) = 0;          // ChromeClient::didLayout + FrameLoader milestones
    virtual void willPaintContents() = 0;
    virtual void didPaintContents() = 0;
    // compositing (ChromeClient, Page, page overlays)
    virtual GraphicsLayerFactory* graphicsLayerFactory() const = 0;
    virtual void attachRootGraphicsLayer(GraphicsLayer*) = 0;
    virtual void didFlushCompositingLayers() = 0;
    virtual void didAddHeaderLayer(GraphicsLayer&) = 0;
    virtual void didAddFooterLayer(GraphicsLayer&) = 0;
    virtual CompositingTriggerFlags allowedCompositingTriggers() const = 0;
    virtual std::optional<CompositingPolicy> compositingPolicyOverride() const = 0;
    virtual bool shouldUseTiledBacking() const = 0;
    virtual bool isUsingUISideCompositing() const = 0;
    virtual bool hasStablePageScaleFactor() const = 0;
    virtual const FixedContainerEdges& fixedContainerEdges() const = 0;
    virtual void setNeedsFixedContainerEdgesUpdate() = 0;
    virtual void pageExtendedBackgroundColorDidChange() = 0;
    virtual size_t pageOverlayCount() const = 0;
    virtual bool hasDocumentOverlays() const = 0;
    virtual GraphicsLayer* layerWithDocumentOverlays() = 0;
    virtual ScrollingNodeRegistry* scrollingNodeRegistry() const = 0;
    virtual PerformanceLoggingClient* performanceLoggingClient() const = 0;
    // scrolling (ChromeClient, EventHandler, WheelEventTestMonitor)
    virtual void ensureScrollbarsController(ScrollableArea&, bool update) const = 0;
    virtual void didStartOverflowScroll() = 0;
    virtual void didEndOverflowScroll() = 0;
    virtual void attachWheelEventTestMonitorIfNeeded(ScrollAnimator&) const = 0;
    virtual bool isHandlingWheelEvent() const = 0;
    virtual DoublePoint lastKnownMousePosition() const = 0;
    virtual void scheduleCursorUpdate() = 0;
    virtual RefPtr<SearchPopupMenu> createSearchPopupMenu(PopupMenuClient&) const = 0;
    // hit testing helpers that need the frame
    virtual VisiblePosition visiblePositionForPoint(const IntPoint&) const = 0;
    virtual std::optional<SimpleRange> rangeForPoint(const IntPoint&) = 0;
};
```

`ScrollingNodeRegistry` lists the 36 methods that the compositor, backing and scrollable areas call on `ScrollingCoordinator`: `createNode`, `insertNode`, `unparentNode`, `unparentChildrenAndDestroyNode`, `clearAllNodes`, `childrenOfNode`, `uniqueScrollingNodeID`, `setNodeLayers`, `setScrollingNodeScrollableAreaGeometry`, `setFrameScrollingNodeState`, `setViewportConstraintedNodeConstraints`, `setPositionedNodeConstraints`, `setRelatedOverflowScrollingNodes`, `setSynchronousScrollingReasons`, `synchronousScrollingReasons`, `hasSynchronousScrollingReasons`, `setLayerHostingContextIdentifierForFrameHostingNode`, `scrollableAreaScrollbarLayerDidChange`, `frameViewRootLayerDidChange`, `frameViewWillBeDetached`, `frameViewFixedObjectsDidChange`, `frameViewEventTrackingRegionsChanged`, `coordinatesScrollingForFrameView`, `coordinatesScrollingForOverflowLayer`, `hasSubscrollers`, `shouldUpdateScrollLayerPositionSynchronously`, `requestScrollToPosition`, `requestStartKeyboardScrollAnimation`, `requestStopKeyboardScrollAnimation`, `stopAnimatedScroll`, `isUserScrollInProgress`, `isRubberBandInProgress`, `isScrollSnapInProgress`, `handleWheelEventForScrolling`. The signatures are copied from `page/scrolling/ScrollingCoordinator.h`, which already declares 73 of its methods `virtual`. Parameters typed `LocalFrameView&` become `LocalFrameViewBase&`. The interface derives from `AbstractThreadSafeRefCountedAndCanMakeWeakPtr<ScrollingNodeRegistry>`, because the coordinator is `ThreadSafeRefCounted`.

**Data types moved out of page headers in P0** (each into its own small header, so the interfaces include nothing from the page runtime): `RenderingUpdateStep` and `PreferredRenderingUpdateOption` (from `Page.h`), `CompositingPolicy` (from `Page.h`; `RenderLayerCompositor.h` has its own), `LinkDecorationFilteringTrigger`, `LayoutType`, `CompositingTriggerFlags`, `FocusOptions` (from `ChromeClient.h`), `InvalidateContentEventRegionsReason` (from `LocalFrame.h`), `SetSelectionOption`/`RevealSelectionAfterUpdate`/`CursorAlignOnScroll`/`RevealSelectionOptions` (from `FrameSelection.h`, into `SetSelectionOptions.h`), `ScrollRectToVisibleOptions` (from `LocalFrameView.h`), `FrameState` (from `FrameLoaderTypes`/`FrameLoader.h`, into `FrameLoadState.h`), `ImageLoading` and `ResourceErrorOr` (from `CachedResourceLoader.h`), `CachedResource::Type` (into `CachedResourceType.h`, plus a `using` alias kept in `CachedResource`), `MediaProducerMutedStateFlags` (already in `MediaProducer.h`; `Page.h` re-declares it), `AXNotification` (`AXNotifications.h` moves to `dom/`), `ForceLayout`.

## 3. Ownership, lifetime and call-site rewrites

### 3.1 Document

| Today (`dom/Document.h`) | After G1 |
|---|---|
| base class `FrameDestructionObserver` (`WeakPtr<LocalFrame> m_frame`, `observeFrame()`) | no base; members `WeakPtr<LocalFrame> m_frame` (opaque) and `WeakPtr<DocumentHost> m_host` |
| `Document(LocalFrame*, const Settings&, const URL&, ...)` and every `create(LocalFrame*, ...)` in dom, html, svg and xml | `Document(DocumentHost*, ...)`; the loader passes `frame ? &frame->services() : nullptr` |
| `RefPtr<LocalDOMWindow> m_domWindow` | `RefPtr<WindowServices> m_window` (abstract release) |
| `RefPtr<CachedResourceLoader> m_cachedResourceLoader` | `RefPtr<ResourceRequester> m_resourceRequester` |
| `const std::unique_ptr<Editor> m_editor`, `const UniqueRef<FrameSelection> m_selection` | `const std::unique_ptr<DocumentEditing> m_editing` (built in the constructor by the provider; never null) |
| `std::unique_ptr<AXObjectCache> m_axObjectCache`, `WeakPtr<AXObjectCache> m_topAXObjectCache` | `std::unique_ptr<AXNotificationSink> m_axSink`, `WeakPtr<AXNotificationSink> m_topAXSink` |
| `std::unique_ptr<Quirks> m_quirks` | unchanged (Quirks reclassified to dom, D5) |
| `Ref<const Settings> m_settings` | unchanged (support data, D4) |

The host is attached and detached by the frame, not by an observer list:

- `LocalFrame::setDocument(RefPtr<Document>&&)` calls `newDocument->attachToHost(m_services.get(), *this)`. That sets `m_host`/`m_frame`, and the result is what `didBecomeCurrentDocumentInFrame()` sees.
- `Document::detachFromFrame()` (today `observeFrame(nullptr)`) clears both pointers.
- `LocalFrame::willDetachPage()` and `LocalFrame::~LocalFrame()` already walk `m_destructionObservers`. They add explicit `if (RefPtr document = m_doc) document->hostWillDetachPage()` / `hostDestroyed()` calls. These are the old `Document::willDetachPage()`/`frameDestroyed()` overrides, renamed.
- Lifetime rule: `DocumentHost` lives exactly as long as its `LocalFrame` (it is a `UniqueRef` member). Lower code that needs to keep the frame alive across a call that may run script or loader callbacks holds `RefPtr<DocumentHost>`. That protects the frame, which is what `Ref frame = *document.frame()` did. Interfaces reached through the host (`styleEnvironment()`, `uiClient()`, `interaction()`) must not be stored. Lower code never holds `RefPtr<Page>` again. Where it protected the page today (`RefPtr page = document().page()`, about 220 sites), the host implementation protects the page inside the call.

New lower-layer accessors on `Document`, all inline in `Document.h` and all branch-free loads:

```cpp
DocumentHost* host() const { return m_host.get(); }
bool hasHost() const { return !!m_host; }                       // replaces `if (!document.frame())` (about 300 sites)
const StyleEnvironment* styleEnvironment() const { return m_host ? &m_host->styleEnvironment() : nullptr; }
DocumentUIClient* uiClient() const { return m_host ? &m_host->uiClient() : nullptr; }
DocumentInteraction* interaction() const { return m_host ? &m_host->interaction() : nullptr; }
LocalFrameViewBase* frameView() const { return m_host ? m_host->frameView() : nullptr; }   // replaces document.view()
DocumentEditing& editing() const { return *m_editing; }
AXNotificationSink* axSink() const;                           // inline in dom/DocumentAXSink.h (top-document rule)
ResourceRequester& resourceRequester();                       // inline in dom/DocumentResourceRequester.h (lazy, via provider)
WindowServices* windowServices() const { return m_window.get(); }
EventTarget* windowEventTarget() const { return m_window ? &m_window->eventTarget() : nullptr; }
```

Page-layer accessors (D10). They are declared `inline` in `Document.h`, and a lower TU cannot call them:

| Accessor | Defined in (moved by P0) |
|---|---|
| `LocalFrame* frame() const` | `page/FrameDestructionObserverInlines.h` (already its home; it now defines `Document::frame` as `m_frame.get()`) |
| `Page* page() const` | `page/DocumentPage.h` (moved from `dom/`) |
| `LocalFrameView* view() const` | `page/DocumentView.h` (moved from `dom/`) |
| `LocalDOMWindow* window() const` | `page/DocumentWindow.h` (moved from `dom/`) |
| `CachedResourceLoader& cachedResourceLoader()` | `loader/cache/DocumentResourceLoader.h` (moved from `dom/`) |
| `DocumentLoader* loader() const` | `loader/DocumentLoaderInlines.h` (now inline: `m_frame ? m_frame->loader().documentLoader() : nullptr`) |
| `Editor& editor()`, `FrameSelection& selection()` | `editing/DocumentEditingController.h` |
| `AXObjectCache* axObjectCache() const`, `existingAXObjectCache()` | `accessibility/AXObjectCacheDocument.h` |
| `RefPtr<LocalFrame> localMainFrame() const` | `page/DocumentPage.h` (inline) |

The `Document.cpp` functions that are page behaviour rather than DOM behaviour move out of `dom/` into `page/DocumentPageRuntime.cpp`. They stay `Document` member functions: the C++ class is the same and only the TU moves, so page-layer callers do not change. Example candidates are `Document::createNonRenderedPlaceholder(LocalFrame&, ...)`, `canNavigate(Frame*, ...)`, `isNavigationBlockedByThirdPartyIFrameRedirectBlocking`, `processCaptureStateDidChange(... const Page& ...)`, `updateResizeObservations(Page&)`, `didBecomeCurrentDocumentInFrame` and `willBeRemovedFromFrame`. The seam tool's roots are `Document::create`, the parser, style update and layout, so a page-only member that is not reachable from those roots costs nothing even if it stays a member. Whether it compiles in a dom TU is what decides the build criterion. P1 lists each function it moves.

### 3.2 Render objects

- `RenderObject::frame()` (in `RenderObjectDocument.h`) and `RenderObject::page()`/`RenderLayer::page()` (in `RenderObjectInlines.h`/`RenderLayerInlines.h`) are replaced by:
  - `FrameViewHost& RenderObject::viewHost() const { return view().frameView().host(); }`
  - `DocumentEditing& RenderObject::editing() const { return document().editing(); }`
  - `const StyleEnvironment& RenderObject::styleEnvironment() const` (always present while renderers exist, because a render tree exists only in a hosted document; asserted)
  - `DocumentInteraction& RenderObject::interaction() const` (same)
  - `AXNotificationSink* RenderObject::axSink() const { return document().axSink(); }`
  - `const Settings& RenderObject::settings() const` stays as it is.
- `RenderView`: `const CheckedRef<LocalFrameViewBase> m_frameView` is set from `*document.frameView()`. `LocalFrameViewBase& frameView() const` replaces `LocalFrameView& frameView()`.
- `RenderLayoutState`, `SubtreeScrollbarChangesState`: `CheckedRef<LocalFrameViewLayoutContext>`. The class keeps its name and moves to `rendering/`.
- `RenderScrollbar`: `WeakPtr<LocalFrame> m_owningFrame` becomes `WeakPtr<LocalFrameViewBase> m_owningView`. The frame was used only to reach its view, and through it the document's scrollbar style.

### 3.3 Rewrite patterns (all packages)

| Old (lower layers) | New |
|---|---|
| `document().frame()` as a bool | `document().hasHost()` |
| `document().frame()->isMainFrame()`, `->ownerElement()`, `->loader().X()`, `->tree().parent()` | `document().host()->isMainFrame()`, `->ownerElement()`, `->X()` per 2.3, `->parentDocument()` |
| `document().page()->chrome().X()` / `.client().X()` (dom, html) | `if (auto* ui = document().uiClient()) ui->X()` |
| `document().page()->focusController().isActive()` | `document().interaction()->isPageActive()` (null-checked) |
| `document().frame()->eventHandler().X()` | `document().interaction()->X()` |
| `document().frame()->selection().X()`, `document().selection().X()` | `document().editing().X()` |
| `document().editor().X()`, `frame().editor().X()` | `document().editing().X()` |
| `document().existingAXObjectCache()` / `axObjectCache()` | `document().axSink()` / `ensureAXSink()` |
| `AXObjectCache::accessibilityEnabled()` | `AXNotificationSink::accessibilityEnabled()` |
| `document().cachedResourceLoader().requestImage(...)` | `document().resourceRequester().requestImage(...)` |
| `CachedResourceLoader&` parameters (`StyleImage::load`, `CSSImageValue::loadImage`, `StyleFilterReference::load`, `StylePendingResources`) | `ResourceRequester&` |
| `CachedResourceLoader::defaultCachedResourceOptions()` | `ResourceRequester::defaultOptions()` |
| `document().frame()->pageZoomFactor()`, `page()->deviceScaleFactor()`, `useDarkAppearance()` (css, style, animation) | `document().styleEnvironment()->pageZoomFactor()` etc. |
| `document().view()->X()` (dom, style) | `document().frameView()->X()` if X stays in `LocalFrameViewBase` (3.4), else `styleEnvironment()`/`interaction()` |
| `page()->settings().X()`, `frame()->settings().X()` | `document().settings().X()` |
| `renderer.page().X()`, `renderer.frame().X()`, `m_renderView.frameView().frame().X()` | `renderer.viewHost().X()` / `renderer.editing().X()` / `renderer.styleEnvironment().X()` per 2.11 |
| `page().scrollingCoordinator()` (rendering) | `viewHost().scrollingNodeRegistry()` (raw pointer, lifetime = page; never `RefPtr` below page) |
| `LocalFrameView::scrollRectToVisible(rect, renderer, fixed, opts)` | `renderer.interaction().scrollRectToVisible(rect, renderer, fixed, opts)` |
| `RefPtr page = ...; RefPtr frame = ...; Ref frame = ...` | `RefPtr host = document().host()` or nothing |
| `#include "LocalFrame.h"`, `"Page.h"`, `"Chrome.h"`, ..., `"FrameDestructionObserverInlines.h"`, `"DocumentPage.h"`, `"DocumentView.h"`, `"LocalFrameInlines.h"` | delete; include the interface header |
| `Page::nonUtilityPageCount()` | `DocumentServicesProvider::nonUtilityPageCount()` |
| `Page::maxNumberOfFrames` | `maxNumberOfFrames` (`dom/FrameLimits.h`) |

## 4. LocalFrameView, FrameView and RenderView split

New hierarchy (the class names that page code uses do not change):

```
platform/ScrollView                (unchanged; already uses the abstract HostWindow, which Chrome implements)
 └ rendering/FrameView              (moved from page/; its 39 page lookups go through FrameViewHost& host())
    ├ page/RemoteFrameView          (unchanged)
    └ rendering/LocalFrameViewBase  (new, concrete except for host(); everything render code calls)
       └ page/LocalFrameView final  (page runtime + implements FrameViewHost)
```

`FrameView` gains `virtual FrameViewHost& host() const = 0`. `LocalFrameView` returns `*this`. `RemoteFrameView` returns a small `RemoteFrameViewHost` that forwards to its `Page`. `virtual Frame& frame() const = 0` stays: it is a pure virtual that returns an incomplete type, so it costs nothing. Its 27 render-side call sites are rewritten.

The split rule follows from section 0. A virtual that `LocalFrameView` already overrides from `ScrollView`/`ScrollableArea`/`Widget` can stay in `LocalFrameView`, because callers reach it through the base vtable. That covers `lastKnownMousePositionInView`, `isHandlingWheelEvent`, `scrollingNodeID`, `usesAsyncScrolling`, `requestScrollToPosition`, `updateLayerPositionsAfterScrolling`, `isScrollSnapInProgress`, `shouldSuspendScrollAnimations`, `scrollbar*Style` and about 60 more. Only the non-virtual methods that lower code calls have to move down.

**Moves down to `LocalFrameViewBase`** (data and behaviour that render, layout, style geometry and dom geometry use; mined counts from `frameView().X` / `view()->X`):

| Group | Members |
|---|---|
| layout driving | `m_layoutContext` + `layoutContext()` (123 uses); `needsLayout`, `didFirstLayout`, `setNeedsLayoutAfterViewConfigurationChange`, `setViewportConstrainedObjectsNeedLayout`, `flushAnyPendingPostLayoutTasks` (body calls host hooks), `layoutViewportRect`/`updateLayoutViewportRect`/`visualViewportRect`/`baseLayoutViewport*`/`layoutViewportOverrideRect`/`visualViewportOverrideRect`/`minStable…`/`maxStable…`, `layoutSize`/`fixedLayoutSize`/`useFixedLayout` (ScrollView), `rectForFixedPositionLayout`, `customFixedPositionLayoutRect`/`useCustomFixedPositionLayoutRect`, `fixedElementsLayoutRelativeToFrame`, `scrollPositionForFixedPosition` (both), `scrollPositionRespectingCustomFixedPosition`, `fixedScrollableAreaBoundsInflatedForScrolling`, `viewportConstrainedVisibleContentRect`, the static geometry helpers (`computeUpdatedLayoutViewportRect`, `computeLayoutViewportOrigin`, `insetClipLayerRect`, `positionForRootContentLayer` (both), `yPositionForHeaderLayer`/`FooterLayer`, `rectForViewportConstrainedObjects`, `expandedLayoutViewportSize`, `visibleDocumentRect`) |
| viewport units | `sizeForCSS{Small,Large,Dynamic,Default}ViewportUnits` + overrides + setters, `shouldUseDynamicViewportUnitsAsDefault` |
| repaint and paint state | `m_slowRepaintObjects` + `add/removeSlowRepaintObject`, `hasSlowRepaintObject(s)`, `m_viewportConstrainedObjects` + add/remove/has/`hasAnchorPositioned…`/`clearCached…`, `setPaintBehavior`/`paintBehavior`, `isPainting`, `hasEverPainted`/`setLastPaintTime`, `currentPaintTimeStamp`, `paintContents`/`willPaintContents`/`didPaintContents` (bodies call `host().willPaintContents()`/`didPaintContents()`), `setCannotBlitToWindow`, `setIsOverlapped`, `setContentIsOpaque`, `repaintContentRectangle` (it is a virtual override; it moves with the paint group), `addTrackedRepaintRect`/`isTrackingRepaints`/`trackedRepaintRects`/`setTracksRepaints`/`resetTrackedRepaints`/`trackedRepaintRectsAsText`, `setNeedsOneShotDrawingSynchronization`, `m_layerAccessPrevented` + `AutoPreventLayerAccess`, `incrementVisuallyNonEmptyCharacterCount`/`PixelCount` (counters only; milestone firing stays up), `isVisuallyNonEmpty` |
| background | `baseBackgroundColor`/`setBaseBackgroundColor`/`isTransparent`/`setTransparent`/`hasOpaqueBackground`/`documentBackgroundColor`/`updateBaseBackgroundColorIfNecessary`/`hasExtendedBackgroundRectForPainting`/`extendedBackgroundRectForPainting`/`updateExtendBackgroundIfNecessary` (tiling-mode decision via host) |
| media and pagination | `mediaType`/`setMediaType`/`adjustMediaTypeForPrinting`, `pagination`/`setPagination` (the default reads `host().pagePagination()`) |
| scrollable areas | `m_scrollableAreas`/`m_scrollableAreasForAnimatedScroll`/scroll-anchoring sets and their add/remove/contains, `scrollAnchoringController` (`ScrollAnchoringController` moves to `rendering/`), `scrollableAreaForNode`, `invalidateScrollbarsForAllScrollableAreas`, `isScrollable`, `scrollbarGutterWidth`, `m_scrollCorner` + `isFrameViewScrollCorner`, `updateLayerPositionsAfterOverflowScroll`, `didChangeScrollOffset`, `viewportContentsChanged` (the body iterates child views via `host().forEachChildFrameView`) |
| widgets | `m_widgetsInRenderTree` + `didAddWidgetToRenderTree`/`willRemoveWidgetFromRenderTree`, `updateWidgetPositions`, `scheduleUpdateWidgetPositions` |
| coordinates | `documentToAbsoluteScaleFactor`/`absoluteToDocument*`/`absoluteToClientRect`/`documentToClient*`/`clientToDocument*`/`clientToLayoutViewport*`, `frameScaleFactor`, `mapFromLayoutToCSSUnits`/`mapFromCSSToLayoutUnits`, `renderView()` |
| misc | `hasFlippedBlockRenderers`/`setHasFlippedBlockRenderers`, `topContentDirectionDidChange`, `embeddedSVGRoot`, `styleColorOptions`, `useDarkAppearance` (virtual; it reads `document().styleEnvironment()`), `willDestroyRenderTree`/`didDestroyRenderTree`, `styleAndRenderTreeDidChange`, `willRecalcStyle`, `scrollbarWidthChanged`, `scrollbarStyleDidChange`, `recalculateScrollbarOverlayStyle` |

**Stays in `LocalFrameView`** (page runtime): construction and frame binding (`create`, `init`, `reset`, `prepareForDetach`, `frame()`); everything that walks the frame tree (`updateLayoutAndStyleIfNeededRecursive`, `flushCompositingStateIncludingSubframes`, `notifyAllFramesThatContentAreaWillPaint`, `applyRecursivelyWithVisibleRect`, `resumeVisibleImageAnimationsIncludingSubframes`, `updatePlayStateForAllAnimationsIncludingSubframes`, `updateBackgroundRecursively`); milestones and contentful paint (`fireLayoutRelatedMilestonesIfNeeded`, `firePaintRelatedMilestonesIfNeeded`, `addPaintPendingMilestones`, `checkAndDispatchDidReachVisuallyNonEmptyState`, `resetLayoutMilestones`); autosize; fragment and focus scrolling (`scrollToFragment`, `maintainScrollPositionAtAnchor`, text fragments, `scheduleScrollToFocusedElement`, `scrollElementToRect`, `revealRangeWithTemporarySelection`); resize events, live resize and obscured insets; compositing entry (`enterCompositingMode`, tiled backing, header/footer/overhang layers, `graphicsLayerFor*`); scrolling coordinator (`scrollingCoordinator()`, `scrollableAreaForScrollingNodeID`, plugin scrolling nodes); `paintContentsForSnapshot`, `paintOverhangAreas`; `setIsInWindow`, `show`/`hide`, `didRestoreFromBackForwardCache`; accessibility (`updateAccessibilityObjectRegions`, `axObjectCache()`); the static `scrollRectToVisible` (now the body behind `DocumentInteraction::scrollRectToVisible`); `forceLayoutForPagination`/`adjustPageHeightDeprecated` (printing driver); `FrameViewHost` overrides.

What decides each borderline member: if a move would force `LocalFrameViewBase` to call a non-virtual page function, the member stays up and a host hook is added. This can only reduce the base. P6 records each such case in `docs/DECISIONS.md`.

`LocalFrameViewLayoutContext` moves to `rendering/` with three changes. `frame()` is deleted. `view()` returns `LocalFrameViewBase&`. `view->page().deviceScaleFactor()`, `page().scheduleRenderingUpdate` and `textAutosizingWidth` (disabled) become `view().host().X()`.

**RenderView**: besides retyping `m_frameView`, 54 lines change. `frame().ownerElement()/parent()/isMainFrame()` become `frameView().host().ownerElement()/parentFrameView()/isMainFrame()`. `page().pagination()` becomes `host().pagePagination()`. `page().imageAnimationEnabled()` becomes `host().imageAnimationEnabled()`. `settings()` is unchanged. `RenderLayerCompositor` (177 lines) and `RenderLayerBacking` (53) are the densest users of `FrameViewHost`'s compositing section, and `RenderLayerScrollableArea` (58) of its scrolling section. `RenderLayerCompositor::page()` (declared `Page& page() const`) is deleted.

## 5. Work packages

Order: **P0** (serial; merged first) → **P1–P8** (parallel; disjoint files) → **Z** (serial closing step). After P0 merges, P0's files are frozen. A package that needs a new interface method sends a request to the lead, who batches them as **P0b** (interface plus forwarding implementation) and merges it before the packages rebase. All file moves and every `Sources.txt`/`Headers.cmake`/`CMakeLists.txt` edit happen in P0 or Z, never in P1–P8. Unified-source bundling changes with moves. Commit `ff44cff8` already hit duplicate static constructors from re-bundling, so P0 runs a fresh configure after the moves and marks clashing files no-unify.

During P1–P8 the tree must build and pass the quick tier after every package commit. That works because P0 keeps every old accessor working. The new accessors coexist with the old ones until Z.

Builds: P0 and each package use census builds in their own build directory (`BUILD_DIR=build/g1-pN`, `JOBS` set by the lead). `build/cut` is reserved for the gate measurements.

### P0: interfaces, implementations, plumbing (serial; hard; one agent plus the lead)

New files: everything in the section 2 table. Plus `page/LocalFrameServices.{h,cpp}`, `page/PageRuntimeServicesProvider.{h,cpp}`, `editing/DocumentEditingController.{h,cpp}`, `dom/FrameLimits.h`, `page/DocumentPageRuntime.cpp` (empty for now), the small data-type headers listed in 2.11, `accessibility/AXObjectCacheDocument.h` and `loader/DocumentLoaderInlines.h`. Tooling: `scripts/g1-gate.sh` (6.1), `scripts/check-layer-includes.py` (6.2), and `BUILD_DIR` support in `scripts/run-features.sh` and `scripts/run-reftests.py`, which hard-code `build/htmlcss` today.

Moves (`git mv` plus CMake lists): `page/FrameView.*` → `rendering/`, `page/LocalFrameViewLayoutContext.*` → `rendering/`, `page/scrolling/ScrollAnchoringController.*` → `rendering/`, `dom/DocumentPage.h`/`DocumentView.h`/`DocumentWindow.h` → `page/`, `dom/DocumentResourceLoader.h` → `loader/cache/`, `accessibility/AXNotifications.h` → `dom/`, `svg/graphics/SVGImage.{h,cpp}`/`SVGImageClients.h`/`SVGImageForContainer.*` → `page/svgimage/`, `page/Quirks.*`/`QuirksData.h`, `page/IntersectionObserver*`, `page/ResizeObserv*` → `dom/` (D5).

Edits to existing files. These are the only P0 edits outside new files, and they are mechanical:
- `Document.h`: add the new members next to the old ones (`m_host`, the `m_editing` construction path, the sink, requester and window slots) and the new accessors. Old members and accessors stay until P1 and Z.
- `LocalFrame.{h,cpp}`: `m_services`, `services()`, and attach/detach calls in `setDocument`, `willDetachPage` and the destructor.
- `LocalFrameView.h`: derive from `FrameViewHost`, implement every hook by forwarding to the existing code, add `host()`. `LocalFrameViewBase` exists as an empty class between `FrameView` and `LocalFrameView`, so `frameView()` can be retyped later without call-site churn.
- `RenderObject.h`, `RenderObjectDocument.h`, `RenderObjectInlines.h`, `RenderLayerInlines.h`: add `viewHost()`, `editing()`, `styleEnvironment()`, `interaction()`, `axSink()`.
- `CachedResourceLoader.h`: `: public ResourceRequester` with `final` overrides.
- `AXObjectCache.h`: `: public AXNotificationSink`, `override`s, inline bodies moved to `.cpp`.
- `ScrollingCoordinator.h`: `: public ScrollingNodeRegistry`.
- `Frame.h`: `: public BrowsingContext`.
- `LocalDOMWindow.h`: `: public WindowServices`.
- `Page.cpp`: provider registration and page counter.
- Global `-Werror=undefined-inline` (`webkit/Source/cmake/WebKitCompilerFlags.cmake`, Margen block).

Risks: diamond `ref()`/`deref()` ambiguity when an implementer already has `RefCounted::ref` (resolve with `using` plus `final` overrides; `FrameDestructionObserver` already does this). `AbstractRefCountedAndCanMakeWeakPtr` plus an existing `CanMakeWeakPtr<Frame>` gives two `WeakPtrFactory` bases on `Frame`, so `BrowsingContext` uses `AbstractThreadSafeRefCountedAndCanMakeWeakPtr`'s separate factory and `WeakPtr<BrowsingContext>` is used only by `HTMLFrameOwnerElement`. `-Werror=undefined-inline` may surface existing upstream sloppiness; fix it or disable per file with a recorded decision.

### P1: Document (one agent; hard)

Files: `dom/Document.{h,cpp}`, `dom/DocumentInlines.h`, `dom/DocumentEnums.h`, `dom/DocumentParser.h`, `dom/DocumentFullscreen.{h,cpp}`, `dom/DocumentImmersive.cpp`, `dom/DocumentTouch.cpp`, `dom/DocumentFontLoader.cpp`, `dom/DocumentMarkerController.cpp`, `dom/DocumentFragment.cpp`, `dom/DocumentOrShadowRootFullscreen.cpp`, `page/DocumentPageRuntime.cpp` (receives the moved member functions), `page/FrameDestructionObserverInlines.h` (adds the `Document::frame` definition). About 480 lines; `Document.cpp` alone has 341.

Patterns: everything in 3.3. Ownership switch (3.1): remove `FrameDestructionObserver` as a base, the `Editor`/`FrameSelection`/`AXObjectCache`/`CachedResourceLoader`/`LocalDOMWindow` members, and `createDOMWindow` → provider. Node-removal hooks (`Document.cpp:6266-6313`) become `editing().nodeWillBeRemoved(n)` + `interaction()->nodeWillBeRemoved(n)`. Focus (`:5965-6092`) goes through `interaction()`/`uiClient()`/`editing()`. Load lifecycle (`implicitClose`, `finishedParsing`, `checkCompleted` paths) goes through `host()`. Media and visibility state goes through `host()`. `pageSizeAndMarginsInPixels`, `viewportArguments`, `updateResizeObservations` and the remaining sites move to `DocumentPageRuntime.cpp` when they are page behaviour.

Risks: (1) teardown order. `~Document` and `removedLastRef` previously destroyed `FrameSelection` before the AX cache. Keep the same member declaration order for `m_editing`/`m_axSink` so that destruction order is the same. (2) Documents without a frame (DOMParser, `implementation.createHTMLDocument`, templates) previously got a real `FrameSelection` and `Editor` and now get `DocumentEditingController` from the registered provider (same behaviour), or the null editing when no provider is registered (crate use only). (3) `didBecomeCurrentDocumentInFrame` ordering with `attachToHost`. Feature tests F01–F28 cover selection and editing. Run them after every step.

### P2: rest of dom and xml (one agent; medium)

Files: every file in `dom/` not in P1 with a hit (60 files, about 330 lines): `Element.cpp` (63), `Node.cpp` (28), `TreeScope.cpp`, `DataTransfer.cpp`, `DeviceOrientationAndMotionAccessController.{h,cpp}` (`WeakPtr<Page> m_page` becomes `WeakPtr<DocumentHost>`; mostly `#if`-dead), `UserGestureIndicator.cpp`, `ProcessingInstruction.cpp`, `ViewTransition.cpp`, `ImageOverlay.cpp`, `KeyboardEvent.cpp`, `MouseRelatedEvent.{h,cpp}`, `CharacterData.cpp`, `ContainerNode.cpp`, `EventDispatcher.cpp`, `ShadowRoot.cpp`, `ContentVisibilityDocumentState.cpp`, `VisitedLinkState.cpp`, `Range.{h,cpp}`, `Touch.{h,cpp}`, `CustomElementRegistry.{h,cpp}`, `DOMImplementation.{h,cpp}` (`createDocument(type, LocalFrame*, ...)` → `DocumentHost*`), `XMLDocument.{h,cpp}`, `ExtensionStyleSheets.cpp`, `RadioButtonGroups.cpp`, `SimulatedClick.cpp`, `UserTypingGestureIndicator.{h,cpp}`, `ViewportArguments.cpp`, `WindowEventLoop.{h,cpp}`, `EventSender.h`, `NodeRareData.cpp`, `PseudoElement.cpp`, `ConstantPropertyMap.cpp`, `FragmentDirectiveRangeFinder.cpp`, `EventContext.cpp`, `EventPath.cpp`, `Event.cpp`, `MouseEvent.cpp`, `TextEvent.cpp`, `SecurityContext.h`, `SimpleRange.cpp`. Also all of `xml/` (6 files; `XMLDocumentParserScope` holds `WeakPtr<ResourceRequester>`).

Patterns: 3.3. `Element::scrollIntoView` family (`Element.cpp:1269-1342`) → `interaction()->scrollRectToVisible`. `Node::defaultEventHandler` → `interaction()->default*EventHandler`. Pointer capture → `interaction()`. `UserGestureIndicator` reads `host()` and `windowServices()`.

Risks: `Element.cpp` focus and blur paths are subtle (`elementDidFocus`/`Blur`/`Refocus` notifications plus AX `onFocusChange`). Keep the order of calls exactly.

### P3: html (one agent; medium)

Files: every file in `html/`, `html/shadow/`, `html/parser/` and `html/closewatcher/` with a hit (52 files, about 350 lines): `HTMLTextFormControlElement.{h,cpp}` (34), `HTMLInputElement.cpp`, `TextFieldInputType.cpp`, `HTMLAnchorElement.cpp` (navigation → `host()->changeLocation`), `HTMLSelectElement.cpp` (popups → `uiClient()`), `ImageDocument.{h,cpp}` (→ `host()->mainResourceData/isLoadingMultipartContent`, `uiClient()->imageOrMediaDocumentSizeChanged`), `HTMLElement.cpp`, `HTMLLinkElement.{h,cpp}`, `SpinButtonElement.cpp`, `HTMLTextAreaElement.cpp`, `HTMLFormElement.cpp` (`submitForm` → host), `CheckboxInputType.cpp`, `BaseDateAndTimeInputType.cpp`, `SliderThumbElement.cpp`, `ValidatedFormListedElement.cpp` (validation → `uiClient()`), `HTMLImageElement.cpp`, `HTMLDocument.{h,cpp}`, `HTMLFrameOwnerElement.{h,cpp}` (`WeakPtr<BrowsingContext>`), `HTMLMetaElement.cpp` (refresh → host), `HTMLFormControlElement.cpp`, `FileInputType.cpp`, `ColorInputType.cpp`, `InputType.{h,cpp}`, `FallbackPopupMenu.{h,cpp}`, `HTMLHtmlElement.cpp`, `HTMLDetailsElement.cpp`, `HTMLStyleElement.{h,cpp}`, `TextDocument.{h,cpp}`, `SpatialImageControls.cpp`, `HTMLDocumentParser.cpp`, `HTMLParserScheduler.cpp` (`customHTMLTokenizerTimeDelay` → host), `HTMLConstructionSite.cpp`, and the rest of the hit list.

Patterns: 3.3. Text controls use `document().editing()` for selection and `Editor` hooks.

Risks: the `setSelectionRange`/`setSelection` and focus interplay in text controls. Reftests and F-tests on forms (inputs, select, textarea) must stay green. Keep `FrameSelection::SetSelectionOption` values identical (they are moved, not changed).

### P4: css, style, animation (one agent; medium-low)

Files: the 29 `css/` files, 53 `style/` files and 8 `animation/` files with hits (about 210 lines): `css/query/MediaQueryFeatures.cpp` (37) → `StyleEnvironment`; `MediaQueryMatcher.cpp`, `CSSToLengthConversionData.cpp`; `SelectorCheckerTestFunctions.h` (`:focus`/`:window-inactive` → `interaction()->isPageActive()`, `editing().isFocusedAndActive()`); `StyleSheetContents.{h,cpp}`, `StyleRuleImport.cpp`, `CSSFontSelector.cpp`, `CSSFontFaceSrcValue.cpp`, `FontFaceSet.cpp`, `CSSImageValue.{h,cpp}` → `ResourceRequester`; all `style/values/images/kinds/Style*Image.{h,cpp}` and `StyleFilterReference.{h,cpp}`, `StylePendingResources.cpp` (`load(ResourceRequester&, ...)`); `StyleResolveForDocument.cpp`, `StyleDocumentScope.cpp`, `StyleBuilderState.cpp`, `StyleFontSizeFunctions.cpp`, `StyleAdjuster.cpp`, `StyleBuilderCustom.h`, `StyleExtractorCustom.h`, `StyleImageSet.cpp` → `styleEnvironment()`; `AnchorPositionEvaluator.cpp` (layout context through `document().frameView()->layoutContext()`; this is style→render, which G4 cuts; allowed in G1); `StyleScopeRuleSets.cpp` (`loader().client()` user style sheets → host or provider), `UserAgentStyle.cpp`, `StyleTreeResolver.{h,cpp}`, `StyleResolver.cpp`, `RuleSetBuilder.cpp`, `Styleable.cpp`; `animation/*` (`DocumentTimeline`, `AnimationTimelinesController` → `styleEnvironment()`/`host()->scheduleRenderingUpdate`, `WebAnimation` chrome client → `uiClient()` or `host()`).

Risks: `StyleEnvironment` defaults when there is no host. Today some paths return early and others use 1.0. Map each one exactly (keep `if (!env) return <old fallback>`). The reftest golden is the oracle for media queries and zoom.

### P5: rendering core and layout (one agent, or two split by `rendering/` vs `rendering/svg|updating|adwaita|style|shapes` plus `layout/`; medium, large volume)

Files: every hit in `rendering/` except the P6 set, plus `layout/` (about 100 files, about 560 lines): `RenderBlockFlow.cpp`, `RenderBlock.cpp`, `RenderBox.{h,cpp}`, `RenderElement.cpp`, `RenderLayer.{h,cpp}`, `RenderListBox.cpp`, `RenderObject.cpp`, `RenderWidget.{h,cpp}`, `RenderWidgetInlines.h`, `HitTestResult.{h,cpp}`, `AccessibilityRegionContext.cpp`, `RenderImage.cpp`, `TextBoxPainter.cpp`, `RenderText.cpp`, `RenderSearchField.cpp`, `TextPaintStyle.{h,cpp}`, `RenderLayerModelObject.cpp`, `RenderTheme.{h,cpp}`, `RenderTreeAsText.{h,cpp}`, `ImageQualityController.cpp`, `RenderInline.cpp`, `RenderScrollbar.{h,cpp}`, `RenderSelection.cpp`, `ContentfulPaintChecker.{h,cpp}`, `LayerAncestorClippingStack.{h,cpp}`, `BackgroundPainter.cpp`, `TextBoxTrimmer.cpp`, `LegacyInlineTextBox.cpp`, `LegacyLineLayout.cpp`, `LineClampUpdater.h`, `MarkedText.cpp`, `RenderTableSection.cpp`, `RenderDeprecatedFlexibleBox.cpp`, `RenderReplaced.cpp`, `RenderTextControlSingleLine.cpp`, `rendering/svg/**` hits, `rendering/updating/RenderTreeBuilder.cpp`/`RenderTreeUpdater.cpp`/`RenderTreeUpdaterGeneratedContent.cpp`, `adwaita/RenderThemeAdwaita.cpp`, `style/RenderStyleConstants.*` (false positive; check), `layout/integration/**`, `layout/layouttree/LayoutTreeBuilder.cpp`.

Patterns: `page()`/`frame()` per 3.3; `frameView().frame()` → `host()`; AX → `axSink()`; editor/selection painting → `editing()`; autoscroll and cursor → `interaction()`; wheel test monitor → `viewHost().attachWheelEventTestMonitorIfNeeded(animator)`.

Risks: HitTestResult is used by page code too (context menus, events). Keep its page-facing methods but move their bodies to a page TU if they need the frame (`HitTestResult::innerNodeFrame` etc.); list each one. Composition and marked-text painting must stay pixel-identical (golden).

### P6: view split and compositing (one agent; hardest)

Files: `rendering/FrameView.{h,cpp}`, `rendering/LocalFrameViewBase.{h,cpp}`, `rendering/LocalFrameViewLayoutContext.{h,cpp}`, `rendering/ScrollAnchoringController.{h,cpp}` (after P0's moves), `page/LocalFrameView.{h,cpp}`, `page/LocalFrameViewInlines.h`, `page/RemoteFrameView.{h,cpp}`, `rendering/RenderView.{h,cpp}`, `rendering/RenderLayerCompositor.{h,cpp}`, `rendering/RenderLayerBacking.{h,cpp}`, `rendering/RenderLayerScrollableArea.cpp`, `rendering/RenderLayoutState.{h,cpp}`, `rendering/SubtreeScrollbarChangesState.h`, `page/scrolling/ScrollingCoordinator.{h,cpp}` and `AsyncScrollingCoordinator.{h,cpp}` (`LocalFrameView&` → `LocalFrameViewBase&` in the registry methods).

Steps: (1) Move the section-4 members from `LocalFrameView` into `LocalFrameViewBase`, one group per commit. The quick tier must pass after each. (2) Retype `RenderView::frameView()` to `LocalFrameViewBase&`. The compiler then lists every remaining render-side use of a page method; fix each through `host()`. (3) `FrameView.cpp` page lookups → `host()`. (4) Compositor, backing and scrollable area → `FrameViewHost`/`ScrollingNodeRegistry`.

Risks: the hardest package. (1) Teardown and lifetime: `LocalFrameViewBase` data must be destroyed after the render tree, and it is, since it is a base subobject of the same object, but check every `willBeDestroyed`/`prepareForDetach` path. (2) Hidden virtual overrides in `LocalFrameView` that callers relied on non-virtually. (3) Scrolling-coordinator node ownership. (4) The size of `LocalFrameView.cpp` (7,227 lines): merge conflicts with `main` are likely, so merge `main` into the branch just before P6 starts. Expect several P0b requests from this package.

### P7: svg (one agent; low)

Files: the 18 `svg/` files with hits (about 80 lines): `SMILTimeContainer.cpp` (`nonUtilityPageCount`), `SVGSVGElement.{h,cpp}`, `SVGAElement.cpp` (navigation → host), `SVGDocumentExtensions.cpp`, `SVGElement.cpp`, `IsolatedSVGDocumentContext.cpp`, `SVGTextContentElement.cpp` (selection → `editing()`), `SVGFEImageElement.cpp`, `SVGFontFaceUriElement.cpp`, `SVGUseElement.cpp` (`ResourceRequester`), `SVGDocument.{h,cpp}`, `SVGLengthContext.cpp`, `SVGSMILElement.cpp`, `svg/graphics/SVGImageCache.cpp`. Also the content of the moved `page/svgimage/SVGImage*` (keep it compiling; it is page layer now).

Risks: low. SVG-as-image keeps working because only its directory changes.

### P8: DOM-level classes living in page, loader and editing (one agent; medium)

Files: (D5 reclassification) `dom/Quirks.{h,cpp}` (moved by P0), `dom/IntersectionObserver.cpp`, `page/VisualViewport.cpp`, `page/Screen.cpp`, `loader/ImageLoader.{h,cpp}`, `loader/LinkLoader.{h,cpp}`, `editing/Editing.cpp`, `editing/markup.cpp`, `editing/VisibleUnits.cpp`/`TextIterator.cpp`/`VisiblePosition.cpp` (0 hits today; verify by build), `page/SecurityOrigin*`, `page/UserStyleSheet*`; then `docs/layers.txt` (`dom:` gains `WebCore/editing/{model files}`, `WebCore/loader/ImageLoader`, `WebCore/loader/LinkLoader`; `render:` gains the moved files; `page:` gains `WebCore/page/svgimage`). Today `layers.txt` maps whole directories; P0 extends `dir-deps.py` to accept file prefixes.

Risks: `Quirks` reads `topDocumentURL()` through `m_document->page()`. Its 10 page lookups map to `host()->mainFrameURL()`/`mainFrameDocument()`, and the `DocumentLoader` checks map to `host()->responseURL()`/`responseMIMEType()`.

### Z: closing (serial; small; the lead)

Delete the transitional members and accessors: `RenderObject::frame()`/`page()`, `RenderLayer::page()`, `RenderLayerCompositor::page()`, the old `Document` members that P1 did not already remove, and `LocalFrameView`'s forwarders that are now dead. Turn on `scripts/check-layer-includes.py` in `scripts/check-quick.sh`. Run the gate (6.1–6.3). Record before and after numbers in `docs/CUT-PLAN.md`.

## 6. Verification gate

### 6.1 Link level: seams

Rebuild the graph cache from the finished `build/cut` (it holds the Desk-build results until then): `rm -f build/closure/graph.pkl`; then the first `seams.sh` run with `BUILD_DIR=build/cut` rebuilds it. Measure before P0 (baseline, recorded in `CUT-PLAN.md`) and after Z.

Forbidden set = PAGE ∪ STOP. PAGE is the page runtime. Edges landing on it must be zero. STOP holds the boundaries of later gates. Edges landing on it are allowed in G1 and are listed. STOP must be part of the forbidden regex: `--seams` cuts the last edge before any forbidden node, so a path through `CachedImage` to `Page` is cut at `CachedImage` instead of being counted against G1.

```bash
PAGE='WebCore::(Page|LocalFrame|RemoteFrame|Frame|LocalFrameView|RemoteFrameView|Chrome|ChromeClient|EmptyChromeClient|FrameLoader|DocumentLoader|LocalFrameLoaderClient|FrameLoaderClient|PolicyChecker|NavigationScheduler|CachedResourceLoader|Editor|EventHandler|FrameSelection|DragCaretController|FocusController|PointerCaptureController|AXObjectCache|Accessibility[A-Za-z]*|AX[A-Z][A-Za-z]*|ScrollingCoordinator|AsyncScrollingCoordinator|ThreadedScrollingCoordinator|PageOverlayController|PageOverlay|LocalDOMWindow|DOMWindow|SVGImage|SVGImageForContainer|LocalFrameServices|PageRuntimeServicesProvider|DocumentEditingController|[A-Za-z]*EditCommand|TypingCommand)::'
STOP='WebCore::(CachedResource|CachedImage|CachedCSSStyleSheet|CachedFont|CachedSVGDocument|CachedXSLStyleSheet|CachedRawResource|CachedResourceHandleBase|MemoryCache|SubresourceLoader|ResourceLoader|LoaderStrategy|PlatformStrategies)::'
```

Exceptions in PAGE: `AXNotificationSink`, `AXNotifications` and `LocalFrameViewBase` must not match. `AX[A-Z]` does not match `AXNotificationSink`, because the regex needs `::` straight after the class name, but check the demangled names in the baseline run. `scripts/g1-gate.sh` runs:

```bash
BUILD_DIR=build/cut scripts/seams.sh g1-dom    '^WebCore::Document::create|^WebCore::HTMLDocumentParser::create|^WebCore::XMLDocumentParser::create|^WebCore::ContainerNode::appendChild|^WebCore::Element::setAttribute\(' "($PAGE)|($STOP)"
BUILD_DIR=build/cut scripts/seams.sh g1-style  '^WebCore::Document::updateStyleIfNeeded|^WebCore::Style::Resolver::styleForElement|^WebCore::Style::TreeResolver::resolve|^WebCore::MediaQueryEvaluator::evaluate' "($PAGE)|($STOP)"
BUILD_DIR=build/cut scripts/seams.sh g1-render '^WebCore::LocalFrameViewLayoutContext::layout\(|^WebCore::RenderView::layout\(|^WebCore::RenderLayer::paint\(|^WebCore::RenderLayerCompositor::updateCompositingLayers|^WebCore::RenderTreeUpdater::commit' "($PAGE)|($STOP)"
BUILD_DIR=build/cut scripts/seams.sh g1-css    '^WebCore::CSSParser::parseStyleSheet\(|^WebCore::CSSParser::parseValue\(' "($PAGE)|($STOP)"
```

It then filters each `build/closure/seams-g1-*.txt` list of cuts (`component symbol -> foreign symbol`) by target ∈ PAGE.

**Pass:** zero PAGE-target cuts for `g1-dom`, `g1-style` and `g1-render`, which is the G1 bound in `CUT-PLAN.md`. `g1-css` is informational (G2), but it must not grow. STOP-target cuts are reported with counts per class. They form G2's work list and are expected to be under about 150 (cached resource handles in image and font values, `StyleRuleImport`, `ImageLoader`).

**Expected residue that must be fixed rather than waived:** `vtable for` and `typeinfo for` symbols of page classes reached from a lower-layer constructor (would mean a missed provider path); `WTF::RefCounted<WebCore::Page>::deref` or `WTF::Ref<WebCore::LocalFrame,...>::~Ref` instantiations (a missed `RefPtr` rewrite); `SettingsBase::*Changed` (a setter called from below, D4).

### 6.2 Build level: include closure

`scripts/check-layer-includes.py --build build/cut` takes the compile commands from `ninja -C build/cut -t deps` for every object whose source (or unified bundle) is in `dom/ xml/ html/ css/ style/ animation/ rendering/ layout/ svg/`, minus `page/svgimage/`, plus the reclassified files of D5. Unified bundles are per directory; the script maps `UnifiedSource-*.cpp` back through `build/cut/WebCore/DerivedSources/unified-sources/`. It fails if any dependency is a header in `page/`, `loader/` (except `ImageLoader.h`, `LinkLoader*.h`, `ResourceLoaderOptions.h`, `FetchOptions*.h`, `CachedResourceRequest*.h`, `CachedResourceHandle.h`, `cache/Cached{Image,Font,CSSStyleSheet,SVGDocument,XSLStyleSheet,Resource}*.h`: these form the G2 STOP set), `editing/` (except the D5 model files), `accessibility/` (except `AXNotifications.h`, which moves to `dom/`), or `page/scrolling/` (except `ScrollingNodeID.h`, `ScrollingConstraints.h`, `ScrollSnapOffsetsInfo.h`, `ScrollingCoordinatorTypes.h`, which are data). An allowlist file `scripts/layer-includes-allow.txt` names the data headers that stay in `page/`: `Settings.h`, `SettingsBase.h`, `DeprecatedGlobalSettings.h`, `SecurityOrigin*.h`, `LayoutMilestone.h`, `FocusDirection.h`, `PointerCharacteristics.h`, `ScrollBehavior.h`, `ScrollIntoViewOptions.h`, `ScrollToOptions.h`, `FrameIdentifier.h`, `ActivityState.h`, and the P0 data-type headers. **Pass:** zero violations.

### 6.3 Tests that must stay green (after every package commit and at Z)

- `BUILD_DIR=build/g1-pN JOBS=… scripts/check-quick.sh`: build, quick reftest sample against `tests/golden/reftest-pass.txt` (ratchet: no golden test may drop), and the feature tests against `tests/golden/features-pass.txt` (F01–F28, 28 entries).
- At Z, and at least once after P1 and P6: `scripts/check-full.sh` (all 14,747 golden reftests, then the features).
- `scripts/check-viewer.sh` and `scripts/check-phase1.sh` at Z: the integrated engine (`webkit/Source/Margen`, the viewer) is the parity oracle. Editing, selection, focus, popups and scrolling go through the new interfaces only in the integrated engine.
- `scripts/check-isolation.sh cssparse …` and `htmlparse …` must still pass (they do not depend on this work, but they guard the shared build helpers).

## Appendix: how the usage was mined

```bash
cd webkit/Source/WebCore; D="dom html css style rendering layout svg animation xml"
# accessor chains:     grep -ohE '(page|protectedPage)\(\)(->|\.)[a-zA-Z_]+' $(find $D -name '*.cpp' -o -name '*.h') | sed -E 's/.*(->|\.)//' | sort | uniq -c | sort -rn
# local variables too: grep -ohE '\b(page|frame|frameView|view|editor|eventHandler|focusController|cache|scrollingCoordinator)(\(\))?(->|\.)[a-zA-Z_]+' ...
# per file:            grep -cE '<page-runtime accessor or class regex>' per file (lists in section 5)
# includes:            for h in $(ls page/*.h loader/*.h editing/*.h accessibility/*.h); do grep -rlE "#include [\"<](WebCore/)?$(basename $h)" $D | wc -l; done
# signatures:          grep -hE "^\s+(WEBCORE_EXPORT |virtual |static )*[^()=]*\bNAME\(" page/Page.h page/ChromeClient.h ...
```

Key measured totals: `page()->X` / `frame()->X` / `frameView().X` calls as listed under each interface; page-runtime-touching lines per directory: dom 749 (Document.cpp 341), html 349, css 87, style 92, animation 30, rendering 968 (RenderLayerCompositor 177), layout 10, svg 81, xml 31. Most-included page-layer headers from lower layers: `LocalFrame.h` 105, `LocalFrameView.h` 64, `Page.h` 61, `FrameDestructionObserverInlines.h` 52, `LocalDOMWindow.h` 37, `AXObjectCache.h` 35, `CachedImage.h` 33, `Chrome.h` 32, `FrameSelection.h` 32, `FrameLoader.h` 27, `SecurityOrigin.h` 25, `Editor.h` 22, `ChromeClient.h` 22, `EventHandler.h` 19.

## P0 deviations

P0 installs the interfaces, adapters, attachment plumbing, data headers, relocations and tooling while retaining the old call sites. It is the starting point for P1–P8, **not** a claim that G1's link/include gates are already green. `docs/cut/G1-packages.md` is the ownership and rewrite handoff.

- **View host adapter instead of multiple inheritance.** Both `LocalFrameView` and `RemoteFrameView` own `page/FrameViewServices`, which implements `FrameViewHost`; their `host()` returns that adapter. `ScrollView`/`FrameView` already have final overrides and same-named methods with incompatible const signatures (including `pageScaleFactor`/`hostWindow`/insets), so making LocalFrameView implement the host directly would collide with existing APIs. This keeps every existing view call valid. FrameView befriends only the adapter for platform insets. Host geometry reads page/chrome directly, preserving main-frame guards and avoiding recursion when P6 redirects FrameView methods through host(). `LocalFrameViewBase` is intentionally empty at P0, as specified in the P0 package; section 4's extraction remains P6.
- **One owner during the Document transition.** P0 transfers Editor/FrameSelection into `DocumentEditingController` and constructs it through the provider. It retains the existing concrete resource-loader, window and AX owning slots, with the new interface accessors returning those same objects. It does not introduce duplicate owning slots for them. P1 replaces those stores with the abstract types and switches their lazy construction to the already implemented provider factories. The controller retains Editor-before-FrameSelection declaration order, so selection is destroyed before editor as before.
- **Observer removal stays in P1.** Document still derives from FrameDestructionObserver at this stage. Its new weak host is attached at construction, LocalFrame::setDocument and cached-frame restoration, and cleared on detachFromFrame/willDetachPage. Existing observer notifications continue to handle destruction; replacing that base with explicit hostDestroyed/hostWillDetachPage delivery is P1's lifecycle migration. No second destruction callback is added while the observer remains.
- **Compatibility accessors remain callable during migration.** The relocated DocumentPage/View/Window/ResourceLoader helpers preserve their old definitions. New DocumentAXSink/DocumentResourceRequester and page DocumentLoaderInlines/AXObjectCacheDocument headers establish the intended homes; their final ownership/inline migration belongs to P1. Existing out-of-line editor/selection/AX/loader accessors remain callable so P1–P8 can build independently. `-Werror=undefined-inline` is enabled globally for Margen C++; Z enforces the completed include boundary after the callers migrate.
- **Use the WTF interfaces this revision provides.** `AbstractThreadSafeRefCountedAndCanMakeWeakPtr` and `AbstractCanMakeCheckedPtr` are non-template bases here. ScrollingNodeRegistry uses the former plus the existing implementation macro; DocumentEditing and AXNotificationSink use the latter. WindowServices uses `AbstractRefCounted`, because LocalDOMWindow already has EventTarget's weak-pointer machinery. Frame/BrowsingContext and CachedResourceLoader/ResourceRequester use a single inherited weak factory with explicit ref/deref forwarding. These retain virtual destruction/refcount dispatch without adding a second ambiguous factory.
- **Forwarding follows the actual WebKit APIs.** Title/icon/manifest work belongs to DocumentLoader, user-interaction history to LocalFrame, dark-owner appearance is the existing ancestor walk, pointer characteristics have their longer ChromeClient names, and focused-element/form notifications also take the frame. The adapter supplies those arguments. `DocumentHost::customHTMLTokenizerTimeDelay()` returns optional Seconds converted from Page's double. Pointer-capture forwarding passes Element pointers. Non-GTK/platform/disabled-feature hooks have guarded no-op or false/None fallbacks matching the excluded original paths; they are not replacements for active engine behavior.
- **Paint host hooks carry the runtime facts.** `FrameViewHost::willPaintContents(bool flattened)` sends flattened-paint widget notifications. `didPaintContents(bool flattened, bool paintingDisabled)` sends the closing notification and conditionally fires page paint milestones. Paint timestamps, PaintingState, paint flags and restoration belong in the extracted view base. A parameterless forwarding call cannot invoke LocalFrameView's existing GraphicsContext/PaintingState methods. `didLayout(bool)` covers the platform Chrome notification; existing loader milestones remain separate DocumentHost operations.
- **Transitional scrolling overloads.** ScrollingCoordinator implements base-view registry methods through `page/scrolling/ScrollingNodeRegistryAdapter.cpp`, which dispatches to the existing LocalFrameView overloads and preserves AsyncScrollingCoordinator virtual dispatch. P6 removes those bridges as it retypes the implementation methods. Registry clients must only pass the LocalFrameView-derived base objects that exist in P0.
- **Header and gate corrections.** FocusOptions already lives in dom, so no move was needed. ResourceRequester forward-declares CachedResourceHandle and DocumentEditing forward-declares AXTextStateChangeIntent instead of pulling loader/AX implementations into every consumer. `TrustedFonts.h` is an explicit allowed font-policy value header required by platform Font.h at the G2 resource boundary. The PAGE regex explicitly excludes AXNotificationSink/AXNotifications (the design's generic AX pattern actually matches them), includes adapter classes and page-class vtables/typeinfo, and catches SettingsBase change handlers. Include checking ignores obsolete Ninja objects after rebundling and caches resolved header paths. It remains opt-in until Z.
- **Rebundling repair.** Relocation changed unified-source include order and exposed RenderElement's undeclared `zippedRange`; it now explicitly includes `wtf/ZippedRange.h`. Frame's pure frameDetached override is marked override to satisfy the integrated targets' warning policy. No behavior was changed to work around these diagnostics.

- **Additional P0 validation:** `margen_g1_plumbing` is an internal, optional executable excluded from the default build. It compares live new/legacy service identity and results, view geometry, AX state, scrolling dispatch, page counting, document replacement and abstract host/context refcount/weak-pointer lifetime. It leaves F01–F28 as public-API-only tests.

### P0 verification (2026-11-21)

- Fresh configure and capped `build/cut` build passed for `margen_render`, `margen_reftest`, `margen_features`, `margen_snapshot`, `margen_drive`, `margen_smoke` and optional `margen_g1_plumbing` (`BUILD_DIR=$PWD/build/cut JOBS=5 MEM_HIGH=10G MEM_MAX=12G scripts/build.sh ...`). The final build completed all 276 steps; log: `build/p0-build3.log`. The later plumbing-test-only correction rebuilt and linked its target successfully (`build/p0-plumbing-build.log`).
- `BUILD_DIR=$PWD/build/cut JOBS=5 MEM_HIGH=10G MEM_MAX=12G scripts/check-quick.sh` passed. Quick ratchet: 473 golden, 479 current, zero lost, 6 newly passing; GREEN. F01–F28: 28 passing, zero failing; GREEN. Both golden lists are unchanged. Log: `build/p0-quick.log` (its trailing first-run plumbing lookup failure is superseded by the separate successful run below).
- `build/cut/bin/margen_g1_plumbing` passed service identity/results, view geometry, AX, scrolling-registry dispatch, document replacement and strong/weak host/context lifetime checks. Log: `build/p0-plumbing.log`. The harness selects documents by URL because MargenChromeClient inherits EmptyChromeClient and its pages count as utility pages.
- All 13 service/base headers passed independent syntax checks (`build/p0-headers.log`). LocalFrameServices, FrameViewServices and the plumbing test also passed targeted syntax checks during implementation.
- Serial `scripts/check-isolation.sh` runs passed for cssparse (six tests) and htmlparse (eight tests), each with only margen-wtf/margen-build dependencies, no WebKit tree and zero forbidden linked symbols. Log: `build/p0-isolation.log`.
- `BUILD_DIR=$PWD/build/cut scripts/g1-gate.sh --report-only` completed successfully as a measurement: dom: 850 PAGE / 376 STOP; style: 826 PAGE / 373 STOP; render: 828 PAGE / 373 STOP; css: 826 PAGE / 373 STOP. Include report: 207 lower-layer objects, 9154 remaining object/header violations. These link/include gates remain RED until P1–P8 and Z perform their rewrites; P0 grants no exemption. Artifacts: `build/p0-gate.log`, `build/closure/g1-counts.json`, and `build/closure/seams-g1-*.txt`.

## Z reconciliation

Closing step Z8 (package Z-B, 2026-12-01; base `rust-workspace` 6859cff2 with P0–P8, Z1 and Z2 merged). It audits every operation of the P0 interfaces and of the P0b additions from P1–P8, against D11.

**Method.** `~/zb/audit.py` on the build container lists every `virtual`/`static` declaration of the twelve interface headers below. For each one it counts the lower-layer files that call that name. Lower layer means `dom`, `xml`, `html`, `css`, `style`, `animation`, `rendering`, `layout`, `svg`, the D5 editing models, `ImageLoader`/`LinkLoader`, `VisualViewport`/`Screen`/`UserStyleSheet`, the resload `Cached*` files and `platform`. The count is name-level. A count of 0 is therefore proof of no lower caller. A positive count can include same-named calls on other types, which can only make the audit keep an operation, never delete one by mistake. "Origin" is the `git blame` commit of the declaration line and the package whose merge introduced it. The table lists the operations present at 6859cff2 plus the ones Z-B adds, one row each. **No row is open.**

**Null result.** The null implementations in `dom/DocumentServicesProvider.cpp` (editing, resource requester, style environment, provider) run only when no page runtime has registered a provider (D3). The integrated engine registers `PageRuntimeServicesProvider` in `Page::Page` before it creates any hosted document, so their results replace no previous code path. They are the neutral no-frame answers listed in the column. The other interfaces have no null object: a document without a frame has a null `host()`/`boundHost()`/`pageHost()`/`axSink()`/`windowServices()`, and every caller keeps the pre-G1 no-frame branch at the guard.

**D11 checks.**
- Pure virtual, no data: every operation is pure virtual. The only out-of-line non-virtual members are the dom-defined statics of `DocumentServicesProvider` and `AXNotificationSink` (registry, page counter, accessibility flag). They are defined in dom TUs and reach nothing above dom.
- Default arguments: the same in every interface and its implementers (`childrenChanged`, `postNotification`, `requestImage`, `preconnect`, `updateLayoutAndStyleIfNeededRecursive`, `insertNode`).
- Concrete page types in signatures: `hostForFrame(LocalFrame*)` and `servicesForWindow(LocalDOMWindow&)` are removed. Four opaque, forward-declared handles are kept because no lower code dereferences them: `DocumentHost::localFrame()`, `isAssociatedWithPage(const Page*)`, `WindowServices::localDOMWindow()`/`EventView::domWindow()`, and `DocumentWriter&` in `decodeDocumentBytes`/`flushDocumentBytes`, which the WebKit `DocumentParser::appendBytes` API passes through.

**Known items.**
- `showPopupMenu`: a single declaration remains, `FrameViewHost::showPopupMenu(PopupMenu&, const IntRect&, int)`. The `FrameViewServices` body is P6's (4b5d22b0, lead decision PR #4). `git blame` names P5's 61e13ac5 only because P5 re-added the identical line.
- `isAssociatedWithPage`: P2's `DocumentHost` operation is the only one. P8's `belongsToPage` does not exist in the tree (`git grep belongsToPage` is empty). The `EventSender` caller uses `pageHost()`.
- `Image.h` SVG operations: P5 (a32f73ff) added `isDimensionless`, `embeddedSVGRoot` and `scheduleStartAnimation`; P7 (fbeec834) added `svgDocument` and `createForContainer`. 61e13ac5 touched only `FrameViewHost`. The two sets do not overlap: each operation answers a different question. Each has a lower caller (`RenderImage` ×2, `RenderElement`, `IsolatedSVGDocumentContext`, `SVGImageCache`), and all five stay for Z-C. They are virtuals with base defaults on a platform class (`Image`), not page operations.
- P1's 25 local-document `FrameViewHost` hooks asserted a local view and forwarded to it. 22 of them are `LocalFrameViewBase` members (P6) that `LocalFrameView` does not hide. Their callers (`Document`, `DocumentMarkerController`, `MouseRelatedEvent`, `HTMLFormElement`) now call the base, and the hooks are deleted (f4600419, 57824bdf). `fireLayoutRelatedMilestonesIfNeeded`, `setIsInWindow` and `updateLayoutAndStyleIfNeededRecursive` stay: they are page operations that the base lacks or forwards.
- `LocalFrameView` has no member that only forwards to `LocalFrameViewBase` (P6 removed them). `FrameViewServices` hooks without a caller are deleted (rows marked 74789ad4).
- `DocumentHost::localFrame()` stays. `git grep -n "localFrame()" -- dom html svg xml css style rendering layout animation` finds only its declaration. The one call is page-layer: `page/FrameDestructionObserverInlines.h:44`, which defines `Document::frame()`.
- Kept without a lower caller, with a reason: the two type tags behind checked page downcasts (`DocumentEditing::isDocumentEditingController`, `ResourceRequester::isCachedResourceLoader`). Also four operations that the lead-owned `margen_g1_plumbing` test calls through the interfaces (`ResourceRequester::imagesEnabled`, `WindowServices::hasTransientActivation`, `BrowsingContext::browsingContextID`, `BrowsingContext::contentFrameView`). **Lead:** these four can be deleted once that test reads them from the concrete classes.

**U4 (editable roots).** Split after the PR #16 review (lead decision). The ancestor walk of the former `AXNotificationSink::rootAXEditableElement` is not an ARIA-attribute walk: for every ancestor it asks `AXObjectCache::elementIsTextControl()`, which calls `getOrCreate(element)` (it creates AX objects) and `AccessibilityObject::isTextControl()` (computed AX role). The walk now lives in the DOM, `dom/EditableRootWalk.h` `rootEditableElementIncludingTextControls(const Node&, TextControlClassifier&)`: it starts at `rootEditableElement()`, visits the node (or its parent element) and every ancestor element, innermost first, asking the injected classifier about each, and returns the outermost match or the root editable element. The text-control test is injected through the pure `TextControlClassifier` interface (D11). Accessibility supplies the adapter: `AXObjectCache` implements `TextControlClassifier::isEditableRootTextControl` as `elementIsTextControl` (role resolution and AX-object creation unchanged) and hands itself out through `AXNotificationSink::editableRootTextControlClassifier()`, so a classifier exists only while the document's AX cache exists. `editing/Editing.cpp` calls the DOM helper with that classifier and keeps both no-cache fallbacks unchanged (`isEditableToAccessibility` returns false; `editableRootForPosition(HasEditableAXRole)` falls through to `rootEditableElement()`), exactly as with `existingAXObjectCache()` before G1. `AXObjectCache::rootAXEditableElement` remains as an AX-internal member (one AX caller) that calls the same helper with itself. The DOM side reaches no AX code; `rootAXEditableElement` is removed from `AXNotificationSink`.

**Z3 load facts.** `DocumentHost::committedLoadFacts(const Document&)` returns `dom/DocumentLoadFacts.h`. The struct does not apply the `currentDocumentResponse` guard to every field, because `initSecurityContext()` runs in the `Document` constructor, before the document is the frame's current one. Applying that guard there would drop tainting, HTTP status, HTTP/0.9 and attachment sandboxing for every new document. Each field keeps the loader its member originally read: the committed `documentLoader()` (tainting, status), `activeDocumentLoader()` (HTTP/0.9, Content-Disposition, main resource identifier), or `Document::loader()` with the current-document guard (`shouldOpenExternalURLsPolicy`). `responseURL` is not carried: its only reader was an unused local in `processMetaHttpEquiv`.

**Z3 moved members.** First batch (rewritten in 27fac510, moved in ced8395c): `initSecurityContext`, `processMetaHttpEquiv`, `referrer`, `updateCachedCookiesEnabled`, `shouldMaskURLForBindingsInternal`, `didLoadResourceSynchronously`, `shouldOpenExternalURLsPolicyToPropagate`, `shouldEnforceHTTP09Sandbox`, `shouldEnforceContentDispositionAttachmentSandbox`, `crossOriginOpenerPolicy`, `noiseInjectionHashSalt`, `topOrigin` (`setCookieURL` was already in `Document.cpp`). The step-10 proof then found ten more members of `page/DocumentPageRuntime.cpp` that the lower roots reach without crossing PAGE, mostly through `Document`'s ScriptExecutionContext/SecurityContext vtable. The second batch (bc768e73, 3afceb34) moved nine of them: `agentClusterID`, `allowsContentJavaScript`, `contentType`, `enforceSandboxFlags`, `graphicsClient`, `isFullyActive`, `isSecureContext`, `sameOriginTopLevelTraversable` and `advancedPrivacyProtections`. Moving `contentType` made `suggestedMIMEType` reachable, so it followed (8a3055d0, 79ed68af). The tenth member, `Document::loader()`, stays page-layer because it returns `DocumentLoader*`. Its one remaining lower-root caller is `createPotentialAccessControlRequest` (`loader/CrossOriginAccessControl.cpp:164`), which is the CORS function Z-C inverts (U3) together with that function's two PAGE cuts. **Z-C:** replace `document.loader()` there with `DocumentHost` facts; after that no lower root reaches `loader()`. The proof is a `symbol-closure.py --seams` run from the dom, style and render gate roots, with PAGE ∪ STOP ∪ {every `Document::` member still defined in `DocumentPageRuntime.cpp`} forbidden. It reports the cuts into those members, which must be none (PR evidence).

| Interface | Operation | Origin | Lower callers (files) | Null result | Verdict |
|---|---|---|---|---|---|
| DocumentHost | `bool useImageDocumentForSubframePDF() const` | 89d37c58 (P2) | 1: dom/DOMImplementation.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool locationChangePending() const` | f496276a (P3) | 1: html/parser/HTMLDocumentParser.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `Document* topDocument() const` | f496276a (P3) | 2: html/HTMLInputElement.cpp, html/HTMLSelectElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool isProhibitedSelfReference(const URL&) const` | f496276a (P3) | 2: html/HTMLFrameOwnerElement.cpp, html/HTMLFrameOwnerElement.h | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void sendPing(URL&&, const URL&)` | f496276a (P3) | 1: html/HTMLAnchorElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void changeLocationForAnchor(const URL&, const AtomString&, Event*, const ReferrerPolicy&, ShouldOpenExternalURLsPolicy, NewFrameOpenerPolicy, const AtomString&, std::optional<PrivateClickMeasurement>&&, Element&)` | f496276a (P3) | 1: html/HTMLAnchorElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void dispatchWillSendSubmitEvent(HTMLFormElement&, const AtomString&, Vector<std::pair<String, String>>&&)` | f496276a (P3) | 1: html/HTMLFormElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void cancelFormSubmission(WeakPtr<FormSubmission>&)` | 6fc9b766 (P3) | 1: html/HTMLFormElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool prepareAndSubmitForm(HTMLFormElement&, HTMLFormControlElement*, const FormSubmissionAttributes&, Event*, bool processingUserGesture, FormSubmissionTrigger, WeakPtr<FormSubmission>&)` | f496276a (P3) | 1: html/HTMLFormElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `RefPtr<StyleSheetContents> restoreParsedStyleSheet(CachedCSSStyleSheet&, const CSSParserContext&, CachePolicy)` | f496276a (P3) | 2: html/HTMLLinkElement.cpp, loader/cache/CachedCSSStyleSheet.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `Ref<Document> createDocumentForMIMEType(DocumentKind, const String&, const Settings&, const URL&, std::optional<ScriptExecutionContextIdentifier>)` | dd195bea (P2) | 1: dom/DOMImplementation.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void cancelScheduledScrolls()` | bdcab6d2 (P2) | 1: dom/Element.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void scheduleScrollToFocusedElement(SelectionRevealMode)` | bdcab6d2 (P2) | 1: dom/Element.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `String filterLinkDecoration(const String& value, LinkDecorationFilteringTrigger trigger) const` | bdcab6d2 (P2) | 1: dom/DataTransfer.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `String readPasteboardMarkup(Pasteboard& pasteboard, WebContentReadingPolicy policy)` | bdcab6d2 (P2) | 1: dom/DataTransfer.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `DragImageRef createDragImageForElement(Ref<Element>&& element)` | bdcab6d2 (P2) | 1: dom/DataTransfer.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool isAssociatedWithPage(const Page*) const` | bdcab6d2 (P2) | 1: dom/EventSender.h | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep: P2's operation, the only one (P8 belongsToPage is gone); EventSender passes an opaque Page* it never dereferences |
| DocumentHost | `RefPtr<ImageBuffer> snapshotElementForViewTransition(RenderLayerModelObject&, const LayoutRect&, const LayoutSize&)` | bdcab6d2 (P2) | 1: dom/ViewTransition.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `const StyleEnvironment& styleEnvironment() const` | eee8bb36 (P0) | 32: animation/AnimationTimelinesController.cpp, animation/DocumentTimeline.cpp, css/MediaQueryMatcher.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `DocumentUIClient& uiClient()` | eee8bb36 (P0) | 21: animation/WebAnimation.cpp, dom/Document.cpp, dom/Document.h ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `DocumentInteraction& interaction()` | eee8bb36 (P0) | 25: css/SelectorCheckerTestFunctions.h, dom/Document.cpp, dom/Document.h ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `LocalFrameViewBase* frameView() const // replaces document.view() below page` | eee8bb36 (P0) | 94: animation/KeyframeEffect.cpp, animation/ScrollTimeline.cpp, css/CSSToLengthConversionData.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `Document* document() const // the frame's current document` | 9f52ab3d (P1) | 407: animation/AcceleratedEffectStackUpdater.cpp, animation/AnimationTimelinesController.cpp, animation/AnimationTimelinesController.h ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `LocalFrame* localFrame() const // opaque back pointer for Document::frame(); never dereferenced below page` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep: opaque back pointer behind the page-layer Document::frame() (D10); 0 lower uses (brief step 4) |
| DocumentHost | `bool canDisplayURL(const Document&, const URL&) const` | 78b9ee5e (P5) | 1: rendering/HitTestResult.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void bindDocument(Document&)` | 21318d26 (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void unbindDocument(Document&)` | 21318d26 (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool isMainFrame() const` | eee8bb36 (P0) | 17: dom/DOMImplementation.cpp, dom/Document.cpp, dom/DocumentMarkerController.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool isRootFrame() const` | eee8bb36 (P0) | 3: rendering/RenderLayerBacking.cpp, rendering/RenderLayerCompositor.cpp, rendering/RenderObject.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `std::optional<FrameIdentifier> frameID() const` | eee8bb36 (P0) | 5: dom/Document.cpp, dom/Document.h, loader/cache/CachedResource.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool hasPage() const` | aac4c1b3 (P1) | 2: dom/Document.h, html/HTMLAnchorElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `std::optional<PageIdentifier> pageID() const` | eee8bb36 (P0) | 6: dom/DataTransfer.cpp, dom/Document.cpp, dom/Document.h ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `HTMLFrameOwnerElement* ownerElement() const` | eee8bb36 (P0) | 22: css/MediaQueryList.cpp, dom/Attr.h, dom/Document.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `Document* parentDocument() const // frame().tree().parent()->document()` | eee8bb36 (P0) | 3: dom/Document.cpp, dom/Document.h, dom/Element.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `Document* mainFrameDocument() const // null when the main frame is remote` | eee8bb36 (P0) | 6: dom/Document.cpp, dom/Document.h, dom/DocumentFullscreen.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `BrowsingContext* findFrameForNavigation(const AtomString& name, Document* activeDocument)` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `unsigned connectedSubframeCount() const` | eee8bb36 (P0) | 5: dom/ContainerNode.cpp, dom/ContainerNodeAlgorithms.cpp, dom/ContainerNodeAlgorithms.h ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `SandboxFlags effectiveSandboxFlags() const` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `bool documentIsBeingReplaced() const` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `void didFinishParsing() // loader().finishedParsing()` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void checkCompleted()` | eee8bb36 (P0) | 3: dom/Document.cpp, dom/Document.h, dom/ScriptableDocumentParser.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void checkLoadComplete()` | eee8bb36 (P0) | 2: dom/Document.cpp, dom/DocumentFontLoader.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void checkCallImplicitClose()` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `void dispatchOnloadEvents()` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `void completePageTransitionIfNeeded()` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void didReachLayoutMilestone(OptionSet<LayoutMilestone>)` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `OptionSet<LayoutMilestone> requestedLayoutMilestones() const` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void setDocumentVisualUpdatesAllowed(bool)` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void stopAllLoaders()` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `FrameLoadState loadState() const // P0: FrameState enum moved to FrameLoadState.h` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `bool isLoadingMultipartContent(const Document&) const` | 29c4ce0b (P3) | 1: html/ImageDocument.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `RefPtr<FragmentedSharedBuffer> mainResourceData(const Document&) const` | 29c4ce0b (P3) | 1: html/ImageDocument.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void didExplicitOpen()` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `void advanceStatePastInitialEmptyDocument()` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `bool isInitialAboutBlank() const` | eee8bb36 (P0) | 1: rendering/RenderView.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `String referrer() const` | eee8bb36 (P0) | 3: dom/Document.cpp, dom/Document.h, dom/SecurityPolicyViolationEvent.h | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `String userAgent(const URL&) const` | eee8bb36 (P0) | 3: dom/Document.cpp, dom/Quirks.cpp, platform/glib/UserAgentGLib.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `const ResourceResponse* currentDocumentResponse(const Document&) const` | 713dcd7c (P3) | 2: html/ImageDocument.cpp, html/parser/HTMLDocumentParser.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `const ResourceResponse* frameDocumentLoaderResponse() const` | 50008781 (P3) | 1: dom/Quirks.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `BrowsingContext& mainFrameContext() const` | e643dc01 (P8) | 2: dom/IntersectionObserver.cpp, html/HTMLInputElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool usesPerDocumentAutoplayBehavior() const` | 01fb99cb (P8) | 1: dom/Quirks.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `const ResourceResponse* mainResourceResponse() const // activeDocumentLoader()->response()` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `String responseMIMEType() const` | eee8bb36 (P0) | 2: loader/cache/CachedCSSStyleSheet.cpp, xml/parser/XMLDocumentParserLibxml2.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `URL responseURL() const` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `CachePolicy subresourceCachePolicy(const URL&) const` | eee8bb36 (P0) | 1: html/HTMLLinkElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool shouldTreatURLAsSrcdocDocument(const URL&) const` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep: Z3 caller Document::initSecurityContext |
| DocumentHost | `bool mainFrameShouldSuppressTextInputFromEditing() const` | 86edb61b (P2) | 1: dom/EventDispatcher.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool shouldSuppressTextInputFromEditing() const` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `void setOutgoingReferrer(const URL&)` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `void setTitle(const StringWithDirection&) // DocumentLoader::setTitle via loader client` | eee8bb36 (P0) | 9: css/CSSStyleSheet.h, dom/Document.cpp, dom/Document.h ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void startIconLoading()` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `void loadApplicationManifest()` | eee8bb36 (P0) | 1: html/HTMLLinkElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `OptionSet<AdvancedPrivacyProtections> advancedPrivacyProtections() const` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `AutoplayPolicy autoplayPolicy() const` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `void changeLocation(const URL&, const AtomString& target, Event*, const ReferrerPolicy&, ShouldOpenExternalURLsPolicy, std::optional<NewFrameOpenerPolicy>, const AtomString& downloadAttribute)` | eee8bb36 (P0) | 1: svg/SVGAElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void submitForm(Ref<FormSubmission>&&)` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `void scheduleRefreshIfNeeded(Document&, const String& content, IsMetaRefresh)` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep: Z3 caller Document::processMetaHttpEquiv |
| DocumentHost | `void prefetch(const URL&, const Vector<String>& tags, std::optional<ReferrerPolicy>, bool lowPriority)` | eee8bb36 (P0) | 2: dom/Document.cpp, dom/Document.h | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `URL applyLinkDecorationFiltering(const URL&, LinkDecorationFilteringTrigger) const` | eee8bb36 (P0) | 1: rendering/HitTestResult.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool updateIntersectionObservations(IntersectionObserver&)` | bdcab6d2 (P2) | 1: dom/ContentVisibilityDocumentState.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `FloatBoxExtent unobscuredSafeAreaInsets() const` | bdcab6d2 (P2) | 1: dom/ConstantPropertyMap.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `FloatBoxExtent fullscreenInsets() const` | bdcab6d2 (P2) | 1: dom/ConstantPropertyMap.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `Seconds fullscreenAutoHideDuration() const` | bdcab6d2 (P2) | 1: dom/ConstantPropertyMap.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `String userStyleSheet() const` | bdcab6d2 (P2) | 1: dom/ExtensionStyleSheets.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool isLinkVisited(SharedStringHash, const URL& baseURL, const AtomString& attribute) const` | bdcab6d2 (P2) | 1: dom/VisitedLinkState.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void forEachAncestorDocument(NOESCAPE const Function<void(Document&)>&) const` | bdcab6d2 (P2) | 1: dom/UserGestureIndicator.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void forEachDocumentInPage(NOESCAPE const Function<void(Document&)>&) const` | bdcab6d2 (P2) | 1: dom/UserGestureIndicator.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void recordUserInteractionInAncestors(MonotonicTime)` | bdcab6d2 (P2) | 1: dom/UserGestureIndicator.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void setUserDidInteractWithPageExcludingForcedUserGestures(bool)` | bdcab6d2 (P2) | 1: dom/UserGestureIndicator.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void didSetVisibilityAdjustment()` | bdcab6d2 (P2) | 1: dom/Element.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `PAL::SessionID sessionID() const` | eee8bb36 (P0) | 7: dom/Document.cpp, dom/ScriptExecutionContext.cpp, html/HTMLAnchorElement.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool usesEphemeralSession() const` | eee8bb36 (P0) | 1: html/SearchInputType.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool canUseCredentialStorage() const` | eee8bb36 (P0) | 1: html/HTMLAnchorElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `CookieJar* cookieJar() const` | eee8bb36 (P0) | 3: loader/cache/CachedSVGDocument.cpp, loader/cache/CachedSVGFont.cpp, platform/network/soup/SoupNetworkSession.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void deleteCookie(const Document&, const URL&, const String&, CompletionHandler<void()>&&) const` | 10ae789f (P8) | 3: dom/Quirks.cpp, platform/network/margen/NetworkStorageSessionMargen.cpp, platform/network/soup/NetworkStorageSessionSoup.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `const URL& mainFrameURL() const` | eee8bb36 (P0) | 2: dom/Document.cpp, html/HTMLAnchorElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool isVisible() const` | eee8bb36 (P0) | 47: animation/AnimationTimelinesController.cpp, dom/Document.cpp, html/FallbackPopupMenu.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `VisibilityState visibilityState() const` | eee8bb36 (P0) | 6: dom/Document.cpp, dom/Document.h, dom/Element.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool isEditablePage() const` | eee8bb36 (P0) | 1: dom/Node.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool autofocusProcessed() const` | eee8bb36 (P0) | 2: dom/Document.cpp, dom/Element.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void setAutofocusProcessed()` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `Function<void()> autofocusProcessedCallback()` | e7fb47d4 (P3) | 90: animation/KeyframeInterpolation.h, css/CSSFontFaceSet.h, css/CSSStyleSheet.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void setUserDidInteractWithPage(bool)` | eee8bb36 (P0) | 1: dom/UserGestureIndicator.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool hasHadUserInteraction() const` | eee8bb36 (P0) | 3: dom/Document.cpp, dom/Document.h, dom/Element.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void setHasHadUserInteraction()` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `const ViewportArguments* overrideViewportArguments() const` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `UserInterfaceLayoutDirection userInterfaceLayoutDirection() const` | eee8bb36 (P0) | 1: html/shadow/SpatialImageControls.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `std::optional<Seconds> customHTMLTokenizerTimeDelay() const // HTMLParserScheduler` | eee8bb36 (P0) | 1: html/parser/HTMLParserScheduler.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `Function<void()> suspendMemoryCacheClientCalls()` | 03a7125c (P4) | 90: animation/KeyframeInterpolation.h, css/CSSFontFaceSet.h, css/CSSStyleSheet.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void timelineControllerMaximumAnimationFrameRateDidChange(AnimationTimelinesController&)` | 03a7125c (P4) | 1: animation/AnimationTimelinesController.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void scheduleRenderingUpdate(OptionSet<RenderingUpdateStep>)` | eee8bb36 (P0) | 15: animation/DocumentTimeline.cpp, animation/ScrollTimeline.cpp, dom/Document.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void invalidateContentEventRegionsIfNeeded(InvalidateContentEventRegionsReason)` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void didFinishLoadingImageForElement(HTMLImageElement&)` | eee8bb36 (P0) | 1: rendering/RenderImage.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void didFinishLoadingImageForSVGImage(SVGImageElement&)` | eee8bb36 (P0) | 1: rendering/svg/legacy/LegacyRenderSVGImage.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void updateIsPlayingMedia()` | eee8bb36 (P0) | 2: dom/Document.cpp, dom/Document.h | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `MediaProducerMutedStateFlags mutedState() const` | eee8bb36 (P0) | 0 | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | **delete** (74789ad4) |
| DocumentHost | `bool webAPIStatisticsEnabled() const` | 5a00bc4a (P8) | 3: css/CSSFontFaceSource.cpp, css/CSSFontSelector.cpp, page/Screen.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void logScreenPropertyAccess(Document&, ScreenProperty) const` | e38c015c (P8) | 1: page/Screen.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool shouldApplyScreenFingerprintingProtections(Document&) const` | e95c4345 (P8) | 1: page/Screen.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool isWithinResizeDebounceWindow() const` | e95c4345 (P8) | 1: dom/IntersectionObserver.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool hasDocumentLoader() const` | 85cbe88b (P8) | 1: loader/LinkLoader.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool pageIsBeingDismissed() const` | 85cbe88b (P8) | 1: loader/ImageLoader.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void prefetchDNSIfNeeded(const URL&)` | 85cbe88b (P8) | 1: loader/LinkLoader.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void preconnect(ResourceRequest&&, StoredCredentialsPolicy, Function<void(const ResourceError&)>&&, bool shouldPreconnectAsFirstParty = false)` | 713dcd7c (P3) | 2: html/HTMLAnchorElement.cpp, loader/LinkLoader.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool synthesizesAutoplayPauseEvents() const` | e95c4345 (P8) | 1: dom/Quirks.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool requiresConsistentPrivacyQuirkForDomain(const URL&) const` | e95c4345 (P8) | 1: dom/Quirks.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `RenderWidget* ownerRenderer() const` | 812a552a (P7) | 5: rendering/FrameView.cpp, rendering/RenderScrollbar.cpp, rendering/svg/RenderSVGRoot.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void setPageZoomFactor(float scale)` | 812a552a (P7) | 1: svg/SVGSVGElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool topDocumentHasDocumentClass(DocumentClass documentClass) const` | 812a552a (P7) | 1: svg/SVGElement.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool isSVGImageDocument() const` | 812a552a (P7) | 4: html/HTMLAnchorElement.cpp, rendering/svg/RenderSVGRoot.cpp, rendering/svg/legacy/LegacyRenderSVGRoot.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool shouldThrottleSVGAnimations() const` | 812a552a (P7) | 1: svg/animation/SMILTimeContainer.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void addConsoleMessage(MessageSource, MessageLevel, const String&)` | eee8bb36 (P0) | 20: css/CSSStyleSheet.cpp, css/StyleSheetContents.cpp, dom/Document.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool isDescendantOfFrameOwnerContent(const HTMLFrameOwnerElement&) const` | 4b448ce4 (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `Document* openerDocument() const // the opener frame's document (local openers)` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool hasProvisionalDocumentLoader() const` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool isInFinishedLoadingOfEmptyDocument() const // loader().documentLoader()` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `std::optional<MonotonicTime> documentLoadStartTime() const // loader().documentLoader()->timing().startTime()` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void documentURLOrOriginDidChange()` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void addPaintPendingMilestones(OptionSet<LayoutMilestone>) // LocalFrameView` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool scrollToFragment(const URL&) // LocalFrameView` | 0cbcfa6d (P1) | 3: dom/Document.cpp, svg/SVGSVGElement.cpp, svg/SVGSVGElement.h | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `String mainFrameURLFragment() const` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool userDidInteractWithPage() const` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool defersLoading() const` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool shouldDeferResizeEvents() const` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool shouldDeferScrollEvents() const` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void updateStyleAfterChangeInEnvironment()` | 0cbcfa6d (P1) | 2: css/parser/CSSPropertyParserCustom.h, dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void eventTrackingRegionsChanged() // ScrollingCoordinator::frameViewEventTrackingRegionsChanged(view)` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void didChangeEventHandlers() // DebugPageOverlays` | 0cbcfa6d (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `IntDegrees orientation() const` | fc261bc2 (P1) | 44: css/query/ContainerQuery.cpp, css/query/ContainerQuery.h, css/query/ContainerQueryFeatures.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `DeviceOrientationUpdateProvider* deviceOrientationUpdateProvider() const` | fc261bc2 (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `Document* outermostFullscreenDocument() const` | fc261bc2 (P1) | 2: dom/Document.cpp, rendering/LocalFrameViewBase.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `HighlightVisibility appHighlightsVisibility() const` | fc261bc2 (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `bool shouldUpdateCaptureAfterVisibilityChange() const` | fc261bc2 (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentHost | `void checkDocumentForVoiceActivity(Document& document)` | fc261bc2 (P1) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep |
| DocumentUIClient | `bool hasValidationMessageClient() const` | f496276a (P3) | 1: html/ValidationMessage.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void animationDidFinishForElement(Element&)` | 03a7125c (P4) | 1: animation/WebAnimation.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `RefPtr<PopupMenu> createPopupMenu(PopupMenuClient&) const` | eee8bb36 (P0) | 1: html/HTMLSelectElement.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `RefPtr<SearchPopupMenu> createSearchPopupMenu(PopupMenuClient&) const` | eee8bb36 (P0) | 1: rendering/RenderSearchField.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `RefPtr<DataListSuggestionPicker> createDataListSuggestionPicker(DataListSuggestionsClient&)` | eee8bb36 (P0) | 1: html/TextFieldInputType.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `RefPtr<ColorChooser> createColorChooser(ColorChooserClient&, const Color& initialColor)` | eee8bb36 (P0) | 1: html/ColorInputType.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `RefPtr<DateTimeChooser> createDateTimeChooser(DateTimeChooserClient&)` | eee8bb36 (P0) | 1: html/BaseDateAndTimeInputType.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void runOpenPanel(FileChooser&)` | eee8bb36 (P0) | 1: html/FileInputType.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void loadIconForFiles(const Vector<String>&, FileIconLoader&)` | eee8bb36 (P0) | 1: html/FileInputType.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void registerPopupOpeningObserver(PopupOpeningObserver&)` | eee8bb36 (P0) | 1: html/shadow/SpinButtonElement.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void unregisterPopupOpeningObserver(PopupOpeningObserver&)` | eee8bb36 (P0) | 1: html/shadow/SpinButtonElement.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `bool canShowDataListSuggestionLabels() const` | eee8bb36 (P0) | 1: html/TextFieldInputType.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `Function<void(HTMLInputElement&)> autoFillButtonClickCallback()` | e7fb47d4 (P3) | 90: animation/KeyframeInterpolation.h, css/CSSFontFaceSet.h, css/CSSStyleSheet.cpp ... | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void didProgrammaticallyClearTextFormControl(const HTMLTextFormControlElement&)` | eee8bb36 (P0) | 2: html/HTMLInputElement.cpp, html/HTMLTextAreaElement.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void inputElementDidResignStrongPasswordAppearance(HTMLInputElement&)` | eee8bb36 (P0) | 1: html/HTMLInputElement.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void performSwitchHapticFeedback()` | eee8bb36 (P0) | 1: html/CheckboxInputType.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `bool showDataDetectorsUIForElement(const Element&, const Event&)` | eee8bb36 (P0) | 1: html/HTMLAnchorElement.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void showValidationMessage(const Element& anchor, const String& message)` | eee8bb36 (P0) | 1: html/ValidationMessage.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void hideValidationMessage(const Element& anchor)` | eee8bb36 (P0) | 1: html/ValidationMessage.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `bool isValidationMessageVisible(const Element& anchor) const` | eee8bb36 (P0) | 1: html/ValidationMessage.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void scheduleValidationMessageUpdate(ValidatedFormListedElement&, HTMLElement& anchor)` | eee8bb36 (P0) | 1: html/ValidatedFormListedElement.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void focusedElementChanged(Element*, const FocusOptions&, BroadcastFocusedElement)` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void elementDidFocus(Element&, const FocusOptions&)` | eee8bb36 (P0) | 1: dom/Element.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void elementDidRefocus(Element&, const FocusOptions&)` | eee8bb36 (P0) | 1: dom/Element.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void elementDidBlur(Element&)` | eee8bb36 (P0) | 6: dom/Document.cpp, dom/Element.cpp, html/BaseDateAndTimeInputType.cpp ... | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void focusedSelectElementDidChangeOptions(const HTMLSelectElement&)` | eee8bb36 (P0) | 1: html/HTMLSelectElement.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void focusedElementDidChangeReadOnly(Element&)` | eee8bb36 (P0) | 1: html/HTMLTextFormControlElement.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void focusedElementDidChangeInputMode(Element&, InputMode)` | eee8bb36 (P0) | 1: html/HTMLElement.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `bool shouldNotifyOnFormChanges()` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void didAssociateFormControls(const Vector<Ref<Element>>&)` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void didReceiveDocType()` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void dispatchViewportPropertiesDidChange(const ViewportArguments&) const` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void dispatchDisabledAdaptationsDidChange(const OptionSet<DisabledAdaptations>&) const` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void themeColorChanged() const` | eee8bb36 (P0) | 2: dom/Document.cpp, dom/Document.h | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void wheelEventHandlersChanged(bool hasHandlers)` | eee8bb36 (P0) | 2: dom/Document.cpp, dom/Document.h | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void didInvalidateDocumentMarkerRects()` | eee8bb36 (P0) | 1: dom/DocumentMarkerController.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentUIClient | `void imageOrMediaDocumentSizeChanged(const IntSize&)` | eee8bb36 (P0) | 1: html/ImageDocument.cpp | no host: uiClient() is null; caller keeps the no-page branch | keep |
| DocumentInteraction | `bool tabsToAllFormControls(const FocusEventData&) const` | f496276a (P3) | 1: html/HTMLFormControlElement.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool dispatchPointerEventIfNeeded(Element&, const MouseEvent&, const PlatformMouseEvent&, bool& didNotSwallowEvent)` | bdcab6d2 (P2) | 1: dom/Element.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `Element* focusedFrameOwnerElement() const` | bdcab6d2 (P2) | 1: dom/TreeScope.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void handleContextMenuEvent(Event&)` | bdcab6d2 (P2) | 1: dom/Node.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool isPageActive() const // focusController().isActive()` | eee8bb36 (P0) | 7: css/SelectorCheckerTestFunctions.h, dom/Document.cpp, rendering/FrameView.cpp ... | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool isPageFocused() const // focusController().isFocused()` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool isFocusedDocument(const Document&) const // focusedFrame() == this frame` | eee8bb36 (P0) | 0 | no host: interaction() is null; caller keeps the no-frame branch | **delete** (74789ad4) |
| DocumentInteraction | `bool setFocusedElement(Element*, const FocusOptions&, BroadcastFocusedElement)` | eee8bb36 (P0) | 5: dom/Document.cpp, dom/Document.h, dom/Element.cpp ... | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool advanceFocus(FocusDirection, KeyboardEvent*, bool initialFocus)` | eee8bb36 (P0) | 1: html/BaseDateAndTimeInputType.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool tabsToLinks(KeyboardEvent*) const` | eee8bb36 (P0) | 2: html/HTMLAnchorElement.cpp, svg/SVGAElement.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool tabsToLinks(const FocusEventData&) const` | eee8bb36 (P0) | 2: html/HTMLAnchorElement.cpp, svg/SVGAElement.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool tabsToAllFormControls(KeyboardEvent*) const` | eee8bb36 (P0) | 1: html/HTMLFormControlElement.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void setCapturingMouseEventsElement(RefPtr<Element>&&)` | eee8bb36 (P0) | 4: html/CheckboxInputType.cpp, html/HTMLSelectElement.cpp, html/shadow/SliderThumbElement.cpp ... | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `DoublePoint lastKnownMousePosition() const` | eee8bb36 (P0) | 3: dom/Element.cpp, rendering/RenderLayerScrollableArea.cpp, rendering/RenderListBox.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `DoublePoint lastKnownMouseGlobalPosition() const` | eee8bb36 (P0) | 1: dom/Element.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool mousePressed() const` | eee8bb36 (P0) | 1: rendering/RenderLayer.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool isHandlingWheelEvent() const` | eee8bb36 (P0) | 2: rendering/RenderLayerScrollableArea.cpp, rendering/RenderListBox.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void scheduleHoverStateUpdate()` | eee8bb36 (P0) | 1: dom/Document.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void scheduleCursorUpdate()` | eee8bb36 (P0) | 2: dom/ImageOverlay.cpp, rendering/RenderElement.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void dispatchFakeMouseMoveEventSoonInQuad(const FloatQuad&)` | eee8bb36 (P0) | 1: rendering/RenderLayerScrollableArea.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void nodeWillBeRemoved(Node&) // EventHandler + PointerCaptureController` | eee8bb36 (P0) | 7: dom/ContainerNode.cpp, dom/Document.cpp, dom/Document.h ... | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `RenderBox* autoscrollRenderer() const` | eee8bb36 (P0) | 2: html/HTMLSelectElement.cpp, rendering/RenderBox.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool autoscrollInProgress() const` | eee8bb36 (P0) | 2: rendering/RenderLayer.cpp, rendering/RenderLayerScrollableArea.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void updateAutoscrollRenderer()` | eee8bb36 (P0) | 1: rendering/RenderLayerScrollableArea.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void stopAutoscrollTimer(bool rendererIsBeingDestroyed)` | eee8bb36 (P0) | 1: rendering/RenderBox.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void startPanScrolling(RenderElement&)` | eee8bb36 (P0) | 1: dom/Node.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void setMouseDownMayStartAutoscroll()` | eee8bb36 (P0) | 1: html/HTMLSelectElement.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void resizeLayerDestroyed()` | eee8bb36 (P0) | 1: rendering/RenderLayer.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void defaultKeyboardEventHandler(KeyboardEvent&)` | eee8bb36 (P0) | 3: dom/Node.cpp, html/shadow/DateTimeFieldElement.cpp, html/shadow/DateTimeFieldElement.h | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void defaultTextInputEventHandler(TextEvent&)` | eee8bb36 (P0) | 1: dom/Node.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void defaultWheelEventHandler(Node*, WheelEvent&)` | eee8bb36 (P0) | 1: dom/Node.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool accessibilityPreventsEventPropagation(KeyboardEvent&)` | eee8bb36 (P0) | 1: dom/Element.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool needsKeyboardEventDisambiguationQuirks() const` | eee8bb36 (P0) | 1: dom/KeyboardEvent.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `OptionSet<PlatformEventModifier> accessKeyModifiers() const // EventHandler::accessKeyModifiers (static today)` | eee8bb36 (P0) | 1: html/HTMLElement.cpp | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `ExceptionOr<void> setPointerCapture(Element&, PointerID)` | eee8bb36 (P0) | 2: dom/Element.cpp, dom/Element.h | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `ExceptionOr<void> releasePointerCapture(Element&, PointerID)` | eee8bb36 (P0) | 2: dom/Element.cpp, dom/Element.h | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool hasPointerCapture(Element&, PointerID)` | eee8bb36 (P0) | 2: dom/Element.cpp, dom/Element.h | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `void elementWasRemoved(Element&)` | eee8bb36 (P0) | 4: dom/Element.cpp, dom/PseudoElement.cpp, style/Styleable.cpp ... | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentInteraction | `bool scrollRectToVisible(const LayoutRect& absoluteRect, const RenderObject&, bool insideFixed, const ScrollRectToVisibleOptions&)` | eee8bb36 (P0) | 4: dom/Element.cpp, rendering/RenderLayer.cpp, rendering/RenderLayerScrollableArea.cpp ... | no host: interaction() is null; caller keeps the no-frame branch | keep |
| DocumentEditing | `bool hasTextManipulationController() const` | df5e38f5 (P2) | 2: dom/Node.cpp, rendering/updating/RenderTreeUpdater.cpp | return false; | keep |
| DocumentEditing | `void removeTextManipulationNode(Node&)` | df5e38f5 (P2) | 1: dom/Node.cpp | no-op | keep |
| DocumentEditing | `void didUpdateTextManipulationContent(Text&)` | df5e38f5 (P2) | 1: dom/Text.cpp | no-op | keep |
| DocumentEditing | `void didAddOrCreateRendererForNode(Node&)` | e044ec4a (P5) | 2: rendering/RenderElement.cpp, rendering/updating/RenderTreeUpdater.cpp | no-op | keep |
| DocumentEditing | `void nodeWillBeRemoved(Node&) // FrameSelection + DragCaretController` | eee8bb36 (P0) | 7: dom/ContainerNode.cpp, dom/Document.cpp, dom/Document.h ... | no-op | keep |
| DocumentEditing | `void nodeWillBeMoved(Node&) // FrameSelection only` | 0cbcfa6d (P1) | 3: dom/ContainerNode.cpp, dom/Document.cpp, dom/Document.h | no-op | keep |
| DocumentEditing | `void textWasReplaced(CharacterData&, unsigned offset, unsigned oldLength, unsigned newLength)` | eee8bb36 (P0) | 1: dom/CharacterData.cpp | no-op | keep |
| DocumentEditing | `void updateFromAssociatedLiveRange()` | eee8bb36 (P0) | 1: dom/Range.cpp | no-op | keep |
| DocumentEditing | `void willBeRemovedFromFrame() // selection + editor clear` | eee8bb36 (P0) | 1: dom/Document.h | no-op | keep |
| DocumentEditing | `void documentWillBeDestroyed()` | eee8bb36 (P0) | 0 | no-op | **delete** (74789ad4) |
| DocumentEditing | `const VisibleSelection& selection() const` | eee8bb36 (P0) | 28: dom/ContainerNode.cpp, dom/ContentVisibilityDocumentState.cpp, dom/Document.cpp ... | return m_selection; | keep |
| DocumentEditing | `void setSelection(const VisibleSelection&, OptionSet<SetSelectionOption>, AXTextStateChangeIntent, CursorAlignOnScroll, TextGranularity)` | eee8bb36 (P0) | 2: dom/Element.cpp, svg/SVGTextContentElement.cpp | m_selection = _; | keep |
| DocumentEditing | `void moveWithoutValidationTo(const Position&, const Position&, bool selectionHasDirection, OptionSet<SetSelectionOption>, const AXTextStateChangeIntent&)` | eee8bb36 (P0) | 1: html/HTMLTextFormControlElement.cpp | m_selection = VisibleSelection { _, _ }; | keep |
| DocumentEditing | `bool shouldChangeSelection(const VisibleSelection&) const` | eee8bb36 (P0) | 1: dom/Element.cpp | return false; | keep |
| DocumentEditing | `void revealSelection(const RevealSelectionOptions&)` | eee8bb36 (P0) | 1: dom/Element.cpp | no-op | keep |
| DocumentEditing | `void setNeedsSelectionUpdate(RevealSelectionAfterUpdate)` | eee8bb36 (P0) | 4: rendering/RenderBlockFlow.cpp, rendering/RenderInline.cpp, rendering/RenderTextControlSingleLine.cpp ... | no-op | keep |
| DocumentEditing | `void setCaretRectNeedsUpdate()` | eee8bb36 (P0) | 1: rendering/RenderLayerScrollableArea.cpp | no-op | keep |
| DocumentEditing | `void setSelection(const VisibleSelection&) // FrameSelection defaults, without page-owned intent data` | 4137ae00 (P7) | 2: dom/Element.cpp, svg/SVGTextContentElement.cpp | m_selection = _; | keep |
| DocumentEditing | `void clearSelection()` | 4137ae00 (P7) | 1: svg/SVGSVGElement.cpp | m_selection = VisibleSelection(); | keep |
| DocumentEditing | `bool isFocusedAndActive() const` | eee8bb36 (P0) | 7: css/SelectorCheckerTestFunctions.h, html/TextFieldInputType.cpp, rendering/RenderElement.cpp ... | return false; | keep |
| DocumentEditing | `bool selectionContains(const LayoutPoint&) const` | eee8bb36 (P0) | 1: rendering/HitTestResult.cpp | return false; | keep |
| DocumentEditing | `RenderBlock* caretRendererWithoutUpdatingLayout() const` | eee8bb36 (P0) | 1: rendering/RenderBlock.cpp | return { }; | keep |
| DocumentEditing | `void paintCaret(GraphicsContext&, const LayoutPoint&)` | eee8bb36 (P0) | 2: rendering/RenderBlock.cpp, rendering/RenderBlock.h | no-op | keep |
| DocumentEditing | `bool shouldShowBlockCursor() const` | eee8bb36 (P0) | 1: rendering/RenderElement.cpp | return false; | keep |
| DocumentEditing | `CaretAnimator& caretAnimator()` | eee8bb36 (P0) | 0 | RELEASE_ASSERT_NOT_REACHED(); | **delete** (74789ad4) |
| DocumentEditing | `void serviceCaretAnimation()` | eee8bb36 (P0) | 3: dom/Document.cpp, dom/Document.h, platform/CaretAnimator.cpp | no-op | keep |
| DocumentEditing | `RenderBlock* dragCaretRenderer() const` | eee8bb36 (P0) | 1: rendering/RenderBlock.cpp | return { }; | keep |
| DocumentEditing | `void paintDragCaret(GraphicsContext&, const LayoutPoint&) const` | eee8bb36 (P0) | 1: rendering/RenderBlock.cpp | no-op | keep |
| DocumentEditing | `bool dragCaretIsContentEditable() const` | eee8bb36 (P0) | 1: rendering/RenderBlock.cpp | return false; | keep |
| DocumentEditing | `bool defaultParagraphSeparatorIsDiv() const` | e95c4345 (P8) | 1: editing/Editing.cpp | return true; | keep |
| DocumentEditing | `EditingBehavior behavior() const` | eee8bb36 (P0) | 16: animation/WebAnimationUtilities.cpp, dom/ElementData.h, dom/Node.cpp ... | return EditingBehavior { EditingBehaviorType::Unix }; | keep |
| DocumentEditing | `bool markedTextMatchesAreHighlighted() const` | eee8bb36 (P0) | 1: rendering/MarkedText.cpp | return false; | keep |
| DocumentEditing | `Text* compositionNode() const` | eee8bb36 (P0) | 2: dom/KeyboardEvent.cpp, rendering/TextBoxPainter.cpp | return { }; | keep |
| DocumentEditing | `unsigned compositionStart() const` | eee8bb36 (P0) | 1: rendering/TextBoxPainter.cpp | return { }; | keep |
| DocumentEditing | `unsigned compositionEnd() const` | eee8bb36 (P0) | 1: rendering/TextBoxPainter.cpp | return { }; | keep |
| DocumentEditing | `const Vector<CompositionUnderline>& customCompositionUnderlines() const` | eee8bb36 (P0) | 1: rendering/TextBoxPainter.cpp | static NeverDestroyed<Vector<CompositionUnderline>> values; return values.get(); | keep |
| DocumentEditing | `const Vector<CompositionHighlight>& customCompositionHighlights() const` | eee8bb36 (P0) | 1: rendering/TextBoxPainter.cpp | static NeverDestroyed<Vector<CompositionHighlight>> values; return values.get(); | keep |
| DocumentEditing | `RenderInline* writingSuggestionRenderer() const` | eee8bb36 (P0) | 1: rendering/updating/RenderTreeUpdaterGeneratedContent.cpp | return { }; | keep |
| DocumentEditing | `void setWritingSuggestionRenderer(RenderInline&)` | eee8bb36 (P0) | 1: rendering/updating/RenderTreeUpdaterGeneratedContent.cpp | no-op | keep |
| DocumentEditing | `WritingSuggestionData* writingSuggestionData() const` | eee8bb36 (P0) | 1: rendering/updating/RenderTreeUpdaterGeneratedContent.cpp | return { }; | keep |
| DocumentEditing | `Node* nodeBeforeWritingSuggestions() const` | eee8bb36 (P0) | 1: rendering/updating/RenderTreeUpdaterGeneratedContent.cpp | return { }; | keep |
| DocumentEditing | `Vector<String> dictationAlternativesForMarker(const DocumentMarker&)` | eee8bb36 (P0) | 1: rendering/HitTestResult.cpp | return { }; | keep |
| DocumentEditing | `void renderLayerDidScroll(const RenderLayer&)` | eee8bb36 (P0) | 1: rendering/RenderLayerScrollableArea.cpp | no-op | keep |
| DocumentEditing | `bool shouldBeginEditing(const SimpleRange&)` | eee8bb36 (P0) | 1: dom/Document.cpp | return false; | keep |
| DocumentEditing | `void didBeginEditing()` | eee8bb36 (P0) | 1: dom/Document.cpp | no-op | keep |
| DocumentEditing | `void didEndEditing()` | eee8bb36 (P0) | 1: dom/Document.cpp | no-op | keep |
| DocumentEditing | `void textFieldDidBeginEditing(Element&)` | eee8bb36 (P0) | 1: html/TextFieldInputType.cpp | no-op | keep |
| DocumentEditing | `void textFieldDidEndEditing(Element&)` | eee8bb36 (P0) | 1: html/HTMLInputElement.cpp | no-op | keep |
| DocumentEditing | `void textDidChangeInTextField(Element&)` | eee8bb36 (P0) | 1: html/TextFieldInputType.cpp | no-op | keep |
| DocumentEditing | `void textDidChangeInTextArea(Element&)` | eee8bb36 (P0) | 1: html/HTMLTextAreaElement.cpp | no-op | keep |
| DocumentEditing | `bool doTextFieldCommandFromEvent(Element&, KeyboardEvent*)` | eee8bb36 (P0) | 1: html/TextFieldInputType.cpp | return false; | keep |
| DocumentEditing | `void markMisspellingsAndBadGrammar(const VisibleSelection&)` | eee8bb36 (P0) | 1: html/HTMLTextFormControlElement.cpp | no-op | keep |
| DocumentEditing | `void clearMisspellingsAndBadGrammar(const VisibleSelection&)` | eee8bb36 (P0) | 1: html/HTMLTextFormControlElement.cpp | no-op | keep |
| DocumentEditing | `String selectedText() const` | eee8bb36 (P0) | 4: html/HTMLTextFormControlElement.cpp, html/HTMLTextFormControlElement.h, rendering/HitTestResult.cpp ... | return { }; | keep |
| DocumentEditing | `bool executeCommand(const String& name, bool userInterface, const String& value) // Document::execCommand` | eee8bb36 (P0) | 0 | return false; | **delete** (74789ad4) |
| DocumentEditing | `bool isCommandEnabled(const String& name) // queryCommand*` | eee8bb36 (P0) | 0 | return false; | **delete** (74789ad4) |
| DocumentEditing | `void removeTextEffects()` | eee8bb36 (P0) | 0 | no-op | **delete** (74789ad4) |
| DocumentEditing | `bool isDocumentEditingController() const` | eee8bb36 (P0) | 0 | return false; | keep: type tag behind the checked static_cast in the page accessors Document::editor()/selection(); removing it would leave that downcast unchecked |
| AXNotificationSink | `bool accessibilityEnabled(); // dom-level flag; AXObjectCache::enableAccessibility() sets it` | eee8bb36 (P0) | 6: dom/AXNotificationSink.cpp, dom/Document.cpp, dom/Node.cpp ... | dom-defined static | keep |
| AXNotificationSink | `void setAccessibilityEnabled(bool)` | eee8bb36 (P0) | 1: dom/AXNotificationSink.cpp | dom-defined static | keep |
| AXNotificationSink | `bool isRelationAttribute(const QualifiedName&); // moved from AXObjectCache (pure attribute table)` | eee8bb36 (P0) | 2: dom/AXNotificationSink.cpp, dom/Element.cpp | dom-defined static | keep |
| AXNotificationSink | `void childrenChanged(Node&)` | eee8bb36 (P0) | 36: dom/CharacterData.cpp, dom/ContainerNode.cpp, dom/Document.cpp ... | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void childrenChanged(RenderObject&, RenderObject* newChild = nullptr)` | eee8bb36 (P0) | 36: dom/CharacterData.cpp, dom/ContainerNode.cpp, dom/Document.cpp ... | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void remove(Node&)` | eee8bb36 (P0) | 236: animation/AcceleratedTimelinesUpdater.cpp, animation/AnimationTimeline.cpp, animation/AnimationTimelinesController.cpp ... | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void remove(RenderObject&)` | eee8bb36 (P0) | 236: animation/AcceleratedTimelinesUpdater.cpp, animation/AnimationTimeline.cpp, animation/AnimationTimelinesController.cpp ... | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onRendererCreated(Node&)` | eee8bb36 (P0) | 1: rendering/updating/RenderTreeUpdater.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void prepareForDocumentDestruction(const Document&)` | eee8bb36 (P0) | 0 | no sink: axSink() is null, as existingAXObjectCache() was without AX | **delete** (74789ad4) |
| AXNotificationSink | `void onTopDocumentLoaded(RenderObject&)` | eee8bb36 (P0) | 0 | no sink: axSink() is null, as existingAXObjectCache() was without AX | **delete** (74789ad4) |
| AXNotificationSink | `void onNonTopDocumentLoaded(RenderObject&)` | eee8bb36 (P0) | 0 | no sink: axSink() is null, as existingAXObjectCache() was without AX | **delete** (74789ad4) |
| AXNotificationSink | `void onLaidOutInlineContent(const RenderBlockFlow&)` | eee8bb36 (P0) | 1: rendering/RenderBlockFlow.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onWidgetVisibilityChanged(RenderWidget&)` | eee8bb36 (P0) | 1: rendering/RenderWidget.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onInertOrVisibilityChange(RenderElement&)` | eee8bb36 (P0) | 1: rendering/RenderElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onPaint(const RenderObject&, IntRect&&) const` | eee8bb36 (P0) | 3: platform/ScrollView.cpp, rendering/AccessibilityRegionContext.cpp, rendering/AccessibilityRegionContext.h | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onPaint(const Widget&, IntRect&&) const` | eee8bb36 (P0) | 3: platform/ScrollView.cpp, rendering/AccessibilityRegionContext.cpp, rendering/AccessibilityRegionContext.h | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onPaint(const RenderText&, size_t lineIndex)` | 7dc5bf8f (P5) | 3: platform/ScrollView.cpp, rendering/AccessibilityRegionContext.cpp, rendering/AccessibilityRegionContext.h | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void willUpdateObjectRegions()` | eee8bb36 (P0) | 1: dom/Document.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onStyleChange(Element&, OptionSet<Style::Change>, const Style::ComputedStyle* oldStyle, const Style::ComputedStyle* newStyle)` | eee8bb36 (P0) | 2: rendering/RenderText.cpp, style/StyleTreeResolver.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onStyleChange(RenderText&, Style::Difference, const Style::ComputedStyle* oldStyle, const Style::ComputedStyle& newStyle)` | eee8bb36 (P0) | 2: rendering/RenderText.cpp, style/StyleTreeResolver.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `const Element* rootAXEditableElement(const Node*)` | e95c4345 (P8) | 0 (was 1: editing/Editing.cpp) | n/a | delete (U4, PR #16 review): the walk moved to dom/EditableRootWalk.h; AXObjectCache keeps a non-virtual member for its own caller; see "U4" |
| AXNotificationSink | `TextControlClassifier& editableRootTextControlClassifier()` | Z-B U4 (PR #16 review) | 2: editing/Editing.cpp (isEditableToAccessibility, editableRootForPosition) | no sink: axSink() is null and Editing.cpp keeps the old no-cache fallbacks (false; rootEditableElement()) | keep (new in Z-B U4) |
| TextControlClassifier | `bool isEditableRootTextControl(const Element&)` | Z-B U4 (PR #16 review) | 1: dom/EditableRootWalk.h (rootEditableElementIncludingTextControls) | no classifier without an AX cache; the caller never runs the walk then | keep (new in Z-B U4); AXObjectCache implements it as elementIsTextControl |
| AXNotificationSink | `void deferAttributeChangeIfNeeded(Element&, const QualifiedName&, const AtomString& oldValue, const AtomString& newValue)` | eee8bb36 (P0) | 1: dom/Element.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void updateRelations(Element&, const QualifiedName&)` | eee8bb36 (P0) | 1: dom/Element.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void trackRelationAttributeElement(Element&)` | eee8bb36 (P0) | 1: dom/Element.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void handleReferenceTargetChanged()` | eee8bb36 (P0) | 1: dom/ShadowRoot.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void valueChanged(Element&)` | eee8bb36 (P0) | 10: html/BaseButtonInputType.cpp, html/BaseDateAndTimeInputType.cpp, html/ColorInputType.cpp ... | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void checkedStateChanged(Element&)` | eee8bb36 (P0) | 1: html/HTMLInputElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onValidityChange(Element&)` | eee8bb36 (P0) | 1: html/ValidatedFormListedElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onSelectedOptionChanged(Element&)` | eee8bb36 (P0) | 2: html/HTMLOptionElement.cpp, html/HTMLSelectElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onSelectedOptionChanged(HTMLSelectElement&, int optionIndex)` | eee8bb36 (P0) | 2: html/HTMLOptionElement.cpp, html/HTMLSelectElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onRadioGroupMembershipChanged(HTMLElement&)` | eee8bb36 (P0) | 1: dom/RadioButtonGroups.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onPopoverToggle(const HTMLElement&)` | eee8bb36 (P0) | 1: html/HTMLElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onDetailsSummarySlotChange(const HTMLDetailsElement&)` | eee8bb36 (P0) | 1: html/HTMLDetailsElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onSlottedContentChange(const HTMLSlotElement&)` | eee8bb36 (P0) | 1: html/HTMLSlotElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onTextSecurityChanged(HTMLInputElement&)` | eee8bb36 (P0) | 1: html/HTMLInputElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void autofillTypeChanged(HTMLInputElement&)` | eee8bb36 (P0) | 1: html/HTMLInputElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void setWillPresentDatePopover(bool)` | eee8bb36 (P0) | 1: html/BaseDateAndTimeInputType.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onTitleChange(Document&)` | eee8bb36 (P0) | 1: dom/Document.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void handlePageEditibilityChanged(Document&)` | eee8bb36 (P0) | 1: dom/Document.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onFocusChange(Element* oldElement, Element* newElement)` | eee8bb36 (P0) | 1: dom/Document.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onEventListenerAdded(Node&, const AtomString& eventType)` | eee8bb36 (P0) | 1: dom/Node.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onEventListenerRemoved(Node&, const AtomString& eventType)` | eee8bb36 (P0) | 1: dom/Node.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void onEditableTextValueChanged(Node&)` | eee8bb36 (P0) | 1: html/HTMLTextFormControlElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void deferRecomputeIsIgnored(Element*)` | eee8bb36 (P0) | 2: rendering/LegacyLineLayout.cpp, rendering/RenderBlockFlow.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void deferRecomputeIsIgnoredIfNeeded(Element*)` | eee8bb36 (P0) | 2: rendering/RenderImage.cpp, rendering/svg/RenderSVGImage.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void deferSelectedChildrenChangedIfNeeded(Element&)` | eee8bb36 (P0) | 1: rendering/RenderListBox.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void deferTextChangedIfNeeded(Node*)` | eee8bb36 (P0) | 1: rendering/RenderText.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void deferTextReplacementNotificationForTextControl(HTMLTextFormControlElement&, const String& previousValue)` | eee8bb36 (P0) | 1: html/HTMLTextFormControlElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void postARIANotifyNotification(Node&, const String&, const AriaNotifyOptions&)` | eee8bb36 (P0) | 2: dom/Document.cpp, dom/Element.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void postNotification(Node*, AXNotification, PostTarget = PostTarget::Element) // AXNotification enum: P0 moves AXNotifications.h to dom/` | eee8bb36 (P0) | 1: html/HTMLHeadingElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void postNotification(RenderObject*, AXNotification, PostTarget = PostTarget::Element)` | eee8bb36 (P0) | 1: html/HTMLHeadingElement.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| AXNotificationSink | `void performDeferredCacheUpdate(ForceLayout)` | eee8bb36 (P0) | 1: dom/Document.cpp | no sink: axSink() is null, as existingAXObjectCache() was without AX | keep |
| WindowServices | `DOMWindow* domWindow()` | d55ed698 (P2) | 1: dom/UIEvent.h | no window: windowServices() is null, as window() was | keep: opaque projection (EventView), forward-declared |
| WindowServices | `Document* eventDocument() const` | d55ed698 (P2) | 1: dom/KeyboardEvent.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `LocalFrameViewBase* eventFrameView() const` | d55ed698 (P2) | 1: dom/MouseRelatedEvent.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `EventView& eventView()` | d55ed698 (P2) | 7: dom/Element.cpp, dom/KeyboardEvent.cpp, dom/MouseRelatedEvent.cpp ... | no window: windowServices() is null, as window() was | keep |
| WindowServices | `Document* documentForWindowProperty() const` | 882fedcd (P8) | 1: page/VisualViewport.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `DocumentHost* hostForWindowProperty() const` | 882fedcd (P8) | 2: page/Screen.cpp, page/VisualViewport.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `LocalDOMWindow* localDOMWindow() // Opaque compatibility projection.` | d55ed698 (P2) | 1: dom/Range.cpp | no window: windowServices() is null, as window() was | keep: opaque compatibility projection for page callers; forward-declared, never dereferenced below page |
| WindowServices | `EventTarget& eventTarget() // the window as an event target (dispatch, listeners)` | eee8bb36 (P0) | 5: dom/CustomElementRegistry.cpp, dom/Document.cpp, dom/Document.h ... | no window: windowServices() is null, as window() was | keep |
| WindowServices | `void dispatchLoadEvent()` | eee8bb36 (P0) | 7: dom/Document.cpp, html/HTMLImageLoader.cpp, loader/ImageLoader.cpp ... | no window: windowServices() is null, as window() was | keep |
| WindowServices | `void dispatchEvent(Event&, EventTarget* target) // Document::dispatchWindowEvent` | 9f52ab3d (P1) | 36: animation/AnimationTimelinesController.cpp, css/MediaQueryList.cpp, dom/AbortSignal.cpp ... | no window: windowServices() is null, as window() was | keep |
| WindowServices | `void willDetachDocumentFromFrame()` | eee8bb36 (P0) | 0 | no window: windowServices() is null, as window() was | **delete** (74789ad4) |
| WindowServices | `void frameDestroyed()` | eee8bb36 (P0) | 1: dom/Document.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `void resetUnlessSuspendedForDocumentSuspension()` | eee8bb36 (P0) | 1: dom/Document.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `void didSecureTransitionTo(Document&)` | eee8bb36 (P0) | 1: dom/Document.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `ReducedResolutionSeconds nowTimestamp() const` | eee8bb36 (P0) | 3: animation/AnimationTimelinesController.cpp, dom/IntersectionObserver.cpp, dom/IntersectionObserver.h | no window: windowServices() is null, as window() was | keep |
| WindowServices | `ReducedResolutionSeconds frozenNowTimestamp() const` | eee8bb36 (P0) | 2: dom/Document.cpp, dom/IntersectionObserver.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `Performance& performance() const` | eee8bb36 (P0) | 1: animation/DocumentTimeline.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `double eventTimestamp(MonotonicTime) const` | d55ed698 (P2) | 1: dom/Event.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `void scrollTo(const ScrollToOptions&, ScrollClamping, ScrollSnapPointSelectionMethod, std::optional<FloatSize>) const` | 0e5411ca (P2) | 7: dom/Element.cpp, dom/Element.h, platform/ScrollView.cpp ... | no window: windowServices() is null, as window() was | keep |
| WindowServices | `bool hasTransientActivation() const` | eee8bb36 (P0) | 0 | no window: windowServices() is null, as window() was | keep (lead): margen_g1_plumbing checks it through the interface; that test is lead-owned |
| WindowServices | `bool consumeTransientActivation()` | eee8bb36 (P0) | 4: dom/DocumentFullscreen.cpp, dom/DocumentImmersive.cpp, html/HTMLInputElement.cpp ... | no window: windowServices() is null, as window() was | keep |
| WindowServices | `void notifyActivated(MonotonicTime)` | eee8bb36 (P0) | 1: dom/UserGestureIndicator.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `MonotonicTime lastActivationTimestamp() const` | eee8bb36 (P0) | 1: dom/Document.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `bool hasHistoryActionActivation() const` | eee8bb36 (P0) | 1: html/closewatcher/CloseWatcher.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `bool consumeHistoryActionUserActivation()` | eee8bb36 (P0) | 1: html/closewatcher/CloseWatcher.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `CloseWatcherManager& closeWatcherManager()` | eee8bb36 (P0) | 1: html/closewatcher/CloseWatcher.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `CustomElementRegistry& ensureCustomElementRegistry()` | eee8bb36 (P0) | 2: dom/Element.cpp, dom/ShadowRoot.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `VisualViewport& visualViewport()` | eee8bb36 (P0) | 1: dom/Document.cpp | no window: windowServices() is null, as window() was | keep |
| WindowServices | `DOMSelection* getSelection()` | eee8bb36 (P0) | 2: dom/Document.cpp, dom/Document.h | no window: windowServices() is null, as window() was | keep |
| WindowServices | `void printErrorMessage(const String&) const` | eee8bb36 (P0) | 1: html/PermissionsPolicy.cpp | no window: windowServices() is null, as window() was | keep |
| BrowsingContext | `HTMLFrameOwnerElement* ownerElementForContext() const` | f496276a (P3) | 1: html/HTMLFrameOwnerElement.cpp | no context: contentBrowsingContext() is null, as contentFrame() was | keep |
| BrowsingContext | `BrowsingContext* parentContext() const` | 60971b27 (P8) | 1: dom/IntersectionObserver.cpp | no context: contentBrowsingContext() is null, as contentFrame() was | keep |
| BrowsingContext | `SecurityOrigin* contextSecurityOrigin() const` | 60971b27 (P8) | 1: dom/IntersectionObserver.cpp | no context: contentBrowsingContext() is null, as contentFrame() was | keep |
| BrowsingContext | `RenderWidget* contextOwnerRenderer() const` | 60971b27 (P8) | 1: dom/IntersectionObserver.cpp | no context: contentBrowsingContext() is null, as contentFrame() was | keep |
| BrowsingContext | `bool isLocal() const` | eee8bb36 (P0) | 2: dom/IntersectionObserver.cpp, dom/ScriptExecutionContext.cpp | no context: contentBrowsingContext() is null, as contentFrame() was | keep |
| BrowsingContext | `FrameIdentifier browsingContextID() const` | eee8bb36 (P0) | 0 | no context: contentBrowsingContext() is null, as contentFrame() was | keep (lead): margen_g1_plumbing checks it through the interface; that test is lead-owned |
| BrowsingContext | `Document* contentDocument() const // null for remote frames` | eee8bb36 (P0) | 8: dom/Document.cpp, dom/IntersectionObserver.cpp, dom/Node.cpp ... | no context: contentBrowsingContext() is null, as contentFrame() was | keep |
| BrowsingContext | `LocalFrameViewBase* contentFrameView() const // null for remote frames` | eee8bb36 (P0) | 0 | no context: contentBrowsingContext() is null, as contentFrame() was | keep (lead): margen_g1_plumbing checks it through the interface; that test is lead-owned |
| BrowsingContext | `Widget* contentWidget() const // Frame::virtualView()` | eee8bb36 (P0) | 1: dom/IntersectionObserver.cpp | no context: contentBrowsingContext() is null, as contentFrame() was | keep |
| BrowsingContext | `void disconnectOwnerElement()` | eee8bb36 (P0) | 1: html/HTMLFrameOwnerElement.cpp | no context: contentBrowsingContext() is null, as contentFrame() was | keep |
| BrowsingContext | `void ownerElementDidChangeSandboxFlags(SandboxFlags) // updateSandboxFlags(flags, NotifyUIProcess::Yes)` | eee8bb36 (P0) | 1: html/HTMLFrameOwnerElement.cpp | no context: contentBrowsingContext() is null, as contentFrame() was | keep |
| BrowsingContext | `void frameDetached()` | eee8bb36 (P0) | 1: html/HTMLFrameOwnerElement.cpp | no context: contentBrowsingContext() is null, as contentFrame() was | keep |
| DocumentServicesProvider | `std::unique_ptr<DocumentEditing> createEditing(Document&)` | eee8bb36 (P0) | 1: dom/Document.cpp | return makeUnique<NullDocumentEditing>(); | keep |
| DocumentServicesProvider | `std::unique_ptr<AXNotificationSink> createAXSink(Document& topDocument) // returns null when AX is off` | eee8bb36 (P0) | 1: dom/Document.cpp | return nullptr; | keep |
| DocumentServicesProvider | `Ref<ResourceRequester> createResourceRequester(Document&, DocumentHost*)` | eee8bb36 (P0) | 1: dom/Document.cpp | no-op | keep |
| DocumentServicesProvider | `RefPtr<WindowServices> createWindow(Document&)` | eee8bb36 (P0) | 1: dom/Document.cpp | return nullptr; | keep |
| DocumentServicesProvider | `void removeRequestFromSessionCaches(ScriptExecutionContext&, const ResourceRequest&)` | eeea46c8 (P3) | 1: html/DOMURL.cpp | no-op | keep |
| DocumentServicesProvider | `std::unique_ptr<PasteboardContext> createPasteboardContext(std::optional<PageIdentifier>)` | df5e38f5 (P2) | 3: dom/DataTransfer.cpp, platform/DragData.cpp, platform/glib/PasteboardGLib.cpp | return makeUnique<NullPasteboardContext>(); | keep |
| DocumentServicesProvider | `String sanitizeMarkup(const String&, Document*, MSOListQuirks, NOESCAPE const Function<void(DocumentFragment&)>&, NOESCAPE const Function<void(Element&)>&)` | 1933528d (P8) | 3: dom/DataTransfer.cpp, editing/markup.cpp, editing/markup.h | no-op | keep |
| DocumentServicesProvider | `DocumentHost* hostForFrame(LocalFrame*) const` | df5e38f5 (P2) | 5: dom/DOMImplementation.cpp, dom/UserTypingGestureIndicator.cpp, dom/XMLDocument.cpp ... | return nullptr; | **delete** (7dacbe49) |
| DocumentServicesProvider | `WindowServices& servicesForWindow(LocalDOMWindow&) const` | df5e38f5 (P2) | 1: dom/CustomElementRegistry.cpp | RELEASE_ASSERT_NOT_REACHED(); | **delete** (7dacbe49) |
| DocumentServicesProvider | `void allowHighPrecisionTime()` | df5e38f5 (P2) | 0 | no-op | keep: dom caller DocumentServicesProvider::requestHighPrecisionTime/registerProvider |
| DocumentServicesProvider | `void logUserInteraction(Document&)` | df5e38f5 (P2) | 3: dom/UserGestureIndicator.cpp, html/HTMLInputElement.cpp, html/HTMLInputElement.h | no-op | keep |
| DocumentServicesProvider | `String decodeDocumentBytes(DocumentWriter&, std::span<const uint8_t>)` | df5e38f5 (P2) | 1: dom/DecodedDataDocumentParser.cpp | return { }; | keep: DocumentWriter is an opaque forward-declared handle passed through DocumentParser::appendBytes (WebKit parser API) |
| DocumentServicesProvider | `String flushDocumentBytes(DocumentWriter&)` | df5e38f5 (P2) | 1: dom/DecodedDataDocumentParser.cpp | return { }; | keep: as decodeDocumentBytes (DocumentParser::flush) |
| DocumentServicesProvider | `void registerMarkupProviderInitializer(void (*)())` | afe30283 (P8) | 0 | dom-defined static | keep: dom-defined registry static; the integrated runtime installs the sanitizer bootstrap |
| DocumentServicesProvider | `void requestHighPrecisionTime()` | df5e38f5 (P2) | 1: dom/ScriptExecutionContext.cpp | dom-defined static | keep |
| DocumentServicesProvider | `void updateStyleForAllPagesAfterGlobalChangeInEnvironment()` | f6639b89 (P5) | 1: rendering/RenderTheme.cpp | no-op | keep |
| DocumentServicesProvider | `DocumentServicesProvider& current(); // registered provider, or the null provider` | eee8bb36 (P0) | 42: dom/ComposedTreeIterator.h, dom/CustomElementRegistry.cpp, dom/DOMImplementation.cpp ... | dom-defined static | keep |
| DocumentServicesProvider | `void registerProvider(DocumentServicesProvider&); // Page::Page calls this once (std::once_flag)` | eee8bb36 (P0) | 0 | dom-defined static | keep: dom-defined registry static (D3); Page::Page calls it |
| DocumentServicesProvider | `const StyleEnvironment& nullStyleEnvironment()` | eee8bb36 (P0) | 0 | dom-defined static | keep: dom-defined static; the page StyleEnvironment fallback |
| DocumentServicesProvider | `unsigned nonUtilityPageCount()` | eee8bb36 (P0) | 1: svg/animation/SMILTimeContainer.cpp | dom-defined static | keep |
| DocumentServicesProvider | `void incrementNonUtilityPageCount()` | eee8bb36 (P0) | 0 | dom-defined static | keep: dom-defined counter static (Page::Page) |
| DocumentServicesProvider | `void decrementNonUtilityPageCount()` | eee8bb36 (P0) | 0 | dom-defined static | keep: dom-defined counter static (Page::~Page) |
| ResourceRequester | `bool isCachedResourceLoader() const` | 53603338 (P1) | 0 | return false; | keep: type tag behind downcast<CachedResourceLoader>(ResourceRequester&) (CachedResourceLoader::isType) |
| ResourceRequester | `ResourceErrorOr<RefPtr<CachedImage>> requestImage(CachedResourceRequest&&, ImageLoading = ImageLoading::Immediate)` | eee8bb36 (P0) | 4: css/CSSImageValue.cpp, loader/ImageLoader.cpp, style/StylePendingResources.cpp ... | return makeUnexpected(ResourceError { "Margen"_s, 1, { }, "No resource requester registered"_s }); | keep |
| ResourceRequester | `ResourceErrorOr<Ref<CachedCSSStyleSheet>> requestCSSStyleSheet(CachedResourceRequest&&)` | eee8bb36 (P0) | 4: css/StyleRuleImport.cpp, dom/ProcessingInstruction.cpp, html/HTMLLinkElement.cpp ... | return makeUnexpected(ResourceError { "Margen"_s, 1, { }, "No resource requester registered"_s }); | keep |
| ResourceRequester | `CachedResourceHandle<CachedCSSStyleSheet> requestUserCSSStyleSheet(CachedResourceRequest&&) // impl passes its own Page` | eee8bb36 (P0) | 2: css/StyleRuleImport.cpp, loader/cache/CachedResourceSlot.cpp | return { }; | keep |
| ResourceRequester | `ResourceErrorOr<Ref<CachedFont>> requestFont(CachedResourceRequest&&, bool isSVG)` | eee8bb36 (P0) | 2: dom/DocumentFontLoader.cpp, svg/SVGFontFaceUriElement.cpp | return makeUnexpected(ResourceError { "Margen"_s, 1, { }, "No resource requester registered"_s }); | keep |
| ResourceRequester | `ResourceErrorOr<Ref<CachedSVGDocument>> requestSVGDocument(CachedResourceRequest&&)` | eee8bb36 (P0) | 2: loader/cache/CachedSVGDocumentReference.cpp, svg/SVGUseElement.cpp | return makeUnexpected(ResourceError { "Margen"_s, 1, { }, "No resource requester registered"_s }); | keep |
| ResourceRequester | `ResourceErrorOr<Ref<CachedXSLStyleSheet>> requestXSLStyleSheet(CachedResourceRequest&&)` | eee8bb36 (P0) | 1: dom/ProcessingInstruction.cpp | return makeUnexpected(ResourceError { "Margen"_s, 1, { }, "No resource requester registered"_s }); | keep |
| ResourceRequester | `ResourceErrorOr<Ref<CachedResource>> requestLinkResource(CachedResourceType, CachedResourceRequest&&)` | eee8bb36 (P0) | 1: loader/LinkLoader.cpp | return makeUnexpected(ResourceError { "Margen"_s, 1, { }, "No resource requester registered"_s }); | keep |
| ResourceRequester | `ResourceErrorOr<Ref<CachedResource>> preload(CachedResourceType, CachedResourceRequest&&)` | 85cbe88b (P8) | 1: loader/LinkLoader.cpp | return requestLinkResource(type, WTF::move(request)); | keep |
| ResourceRequester | `RefPtr<CachedImage> createManuallyLoadedImage(CachedResourceRequest&&, Document&)` | 85cbe88b (P8) | 1: loader/ImageLoader.cpp | return nullptr; | keep |
| ResourceRequester | `void printAccessDeniedMessage(const URL&) const` | 270d4ee7 (P2) | 1: xml/parser/XMLDocumentParserLibxml2.cpp | no-op | keep |
| ResourceRequester | `bool loadXMLExternalEntity(const URL&, ResourceResponse&, RefPtr<SharedBuffer>&)` | 270d4ee7 (P2) | 1: xml/parser/XMLDocumentParserLibxml2.cpp | return false; | keep |
| ResourceRequester | `CachedResource* cachedResource(const URL&) const` | eee8bb36 (P0) | 0 | return { }; | **delete** (74789ad4) |
| ResourceRequester | `bool imagesEnabled() const` | eee8bb36 (P0) | 0 | return { }; | keep (lead): margen_g1_plumbing checks it through the interface; that test is lead-owned |
| ResourceRequester | `bool autoLoadImages() const` | eee8bb36 (P0) | 0 | return { }; | **delete** (74789ad4) |
| ResourceRequester | `bool shouldDeferImageLoad(const URL&) const` | eee8bb36 (P0) | 0 | return { }; | **delete** (74789ad4) |
| ResourceRequester | `void incrementRequestCount(const CachedResource&)` | eee8bb36 (P0) | 1: dom/DocumentFontLoader.cpp | no-op | keep |
| ResourceRequester | `void decrementRequestCount(const CachedResource&)` | eee8bb36 (P0) | 2: dom/DocumentFontLoader.cpp, platform/network/glib/DNSResolveQueueGLib.cpp | no-op | keep |
| ResourceRequester | `void notifyFinished(const CachedResource&)` | 07c46ea4 (P5) | 12: loader/ImageLoader.cpp, loader/LinkLoader.cpp, loader/cache/CachedResource.cpp ... | no-op | keep |
| ResourceRequester | `void clearPreloads(ClearPreloadsMode)` | eee8bb36 (P0) | 1: dom/Document.cpp | no-op | keep |
| ResourceRequester | `void stopUnusedPreloadsTimer()` | eee8bb36 (P0) | 0 | no-op | **delete** (74789ad4) |
| ResourceRequester | `void documentDidFinishLoadEvent()` | 9f52ab3d (P1) | 1: dom/Document.cpp | no-op | keep |
| ResourceRequester | `void beginLoadFont(CachedFont&)` | 7f7d8db4 (P1) | 2: dom/DocumentFontLoader.cpp, svg/SVGFontFaceUriElement.cpp | no-op | keep |
| ResourceRequester | `void fontLoadDone()` | 7f7d8db4 (P1) | 1: dom/DocumentFontLoader.cpp | no-op | keep |
| ResourceRequester | `Document* document() const` | eee8bb36 (P0) | 407: animation/AcceleratedEffectStackUpdater.cpp, animation/AnimationTimelinesController.cpp, animation/AnimationTimelinesController.h ... | return m_document.get(); | keep |
| ResourceRequester | `void setDocument(Document*) // XMLDocumentParserScope swaps the loader's document` | eee8bb36 (P0) | 1: dom/Document.cpp | m_document = _; | keep |
| ResourceRequester | `const ResourceLoaderOptions& defaultOptions()` | eee8bb36 (P0) | 12: css/ResourceRequester.cpp, css/StyleRuleImport.cpp, dom/DocumentFontLoader.cpp ... | dom-defined static | keep |
| ResourceRequester | `void suspendPendingRequests()` | 4f4e103c (P4) | 1: style/StyleTreeResolver.cpp | no-op | keep |
| ResourceRequester | `void resumePendingRequests()` | 4f4e103c (P4) | 1: style/StyleTreeResolver.cpp | no-op | keep |
| StyleEnvironment | `float pageZoomFactor() const` | eee8bb36 (P0) | 14: dom/Document.cpp, dom/Element.cpp, dom/Touch.cpp ... | return 1; | keep |
| StyleEnvironment | `float textZoomFactor() const` | eee8bb36 (P0) | 4: dom/Document.cpp, style/StyleBuilderCustom.h, style/StyleBuilderState.cpp ... | return 1; | keep |
| StyleEnvironment | `float frameScaleFactor() const` | eee8bb36 (P0) | 11: dom/Element.cpp, dom/Touch.cpp, dom/TreeScope.cpp ... | return 1; | keep |
| StyleEnvironment | `float deviceScaleFactor() const` | eee8bb36 (P0) | 70: animation/KeyframeEffect.cpp, css/query/MediaQueryFeatures.cpp, dom/DataTransfer.cpp ... | return 1; | keep |
| StyleEnvironment | `float initialScaleIgnoringContentSize() const` | eee8bb36 (P0) | 1: style/StyleAdjuster.cpp | return 1; | keep |
| StyleEnvironment | `bool useDarkAppearance() const // Page::useDarkAppearance && settings` | eee8bb36 (P0) | 17: css/CSSLightDarkImageValue.cpp, css/query/MediaQueryFeatures.cpp, dom/Document.cpp ... | return { }; | keep |
| StyleEnvironment | `bool useElevatedUserInterfaceLevel() const` | 0cbcfa6d (P1) | 2: dom/Document.cpp, dom/Document.h | return { }; | keep |
| StyleEnvironment | `bool ownerElementAncestorsUseDarkAppearance() const // walks the frame tree in the impl` | eee8bb36 (P0) | 1: css/query/MediaQueryFeatures.cpp | return { }; | keep |
| StyleEnvironment | `OptionSet<StyleColorOptions> styleColorOptions() const` | eee8bb36 (P0) | 14: dom/Document.cpp, dom/Document.h, rendering/LocalFrameViewBase.cpp ... | return { }; | keep |
| StyleEnvironment | `AtomString mediaType() const // LocalFrameView::mediaType` | eee8bb36 (P0) | 10: css/MediaQueryList.cpp, css/MediaQueryMatcher.cpp, css/MediaQueryMatcher.h ... | return screenAtom(); | keep |
| StyleEnvironment | `IntSize layoutSizeForMediaQueries() const // view()->layoutWidth/layoutHeight` | eee8bb36 (P0) | 1: css/query/MediaQueryFeatures.cpp | return { }; | keep |
| StyleEnvironment | `Widget* screenQueryWidget() const // main frame's view, for screenDepth()/screenSupportsExtendedColor()` | eee8bb36 (P0) | 1: css/query/MediaQueryFeatures.cpp | return { }; | keep |
| StyleEnvironment | `std::optional<Widget*> localMainFrameScreenQueryWidget() const` | 03a7125c (P4) | 1: css/query/MediaQueryFeatures.cpp | return std::nullopt; | keep |
| StyleEnvironment | `FloatSize screenSize() const // LocalFrame::screenSize / Chrome::screenSize` | eee8bb36 (P0) | 3: css/query/MediaQueryFeatures.cpp, html/ImageDocument.cpp, page/Screen.cpp | return { }; | keep |
| StyleEnvironment | `FloatRect screenAvailableRect() const` | e95c4345 (P8) | 3: page/Screen.cpp, platform/gtk/PlatformScreenGtk.cpp, platform/playstation/PlatformScreenPlayStation.cpp | return { }; | keep |
| StyleEnvironment | `unsigned screenColorDepth() const` | e95c4345 (P8) | 1: page/Screen.cpp | return 24; | keep |
| StyleEnvironment | `FloatRect visualViewportRect() const` | e95c4345 (P8) | 4: page/VisualViewport.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h ... | return { }; | keep |
| StyleEnvironment | `FloatRect layoutViewportRect() const` | e95c4345 (P8) | 9: dom/Document.cpp, dom/IntersectionObserver.cpp, dom/TreeScope.cpp ... | return { }; | keep |
| StyleEnvironment | `double visualViewportScale() const` | 1839af9b (P8) | 1: page/VisualViewport.cpp | return 1; | keep |
| StyleEnvironment | `std::optional<PointerCharacteristics> primaryPointingDevice() const` | eee8bb36 (P0) | 1: css/query/MediaQueryFeatures.cpp | return { }; | keep |
| StyleEnvironment | `OptionSet<PointerCharacteristics> allPointingDevices() const` | eee8bb36 (P0) | 1: css/query/MediaQueryFeatures.cpp | return { }; | keep |
| StyleEnvironment | `bool hoverSupportedByPrimaryPointingDevice() const` | eee8bb36 (P0) | 1: css/query/MediaQueryFeatures.cpp | return { }; | keep |
| StyleEnvironment | `bool hoverSupportedByAnyAvailablePointingDevice() const` | eee8bb36 (P0) | 1: css/query/MediaQueryFeatures.cpp | return { }; | keep |
| StyleEnvironment | `Headroom displayEDRHeadroom() const` | eee8bb36 (P0) | 1: rendering/RenderLayerBacking.cpp | return Headroom::None; | keep |
| StyleEnvironment | `bool isPrinting() const` | eee8bb36 (P0) | 2: dom/Document.cpp, platform/graphics/displaylists/DisplayListItems.cpp | return { }; | keep |
| StyleEnvironment | `FloatSize sizeForCSSSmallViewportUnits() const` | eee8bb36 (P0) | 7: css/CSSToLengthConversionData.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h ... | return { }; | keep |
| StyleEnvironment | `FloatSize sizeForCSSLargeViewportUnits() const` | eee8bb36 (P0) | 8: css/CSSToLengthConversionData.cpp, dom/ViewTransition.cpp, rendering/LocalFrameViewBase.cpp ... | return { }; | keep |
| StyleEnvironment | `FloatSize sizeForCSSDynamicViewportUnits() const` | eee8bb36 (P0) | 9: css/CSSToLengthConversionData.cpp, dom/Quirks.cpp, rendering/LocalFrameViewBase.cpp ... | return { }; | keep |
| StyleEnvironment | `FloatSize sizeForCSSDefaultViewportUnits() const` | eee8bb36 (P0) | 9: css/CSSToLengthConversionData.cpp, dom/Quirks.cpp, rendering/LocalFrameViewBase.cpp ... | return { }; | keep |
| StyleEnvironment | `const Pagination& viewPagination() const // LocalFrameView::pagination` | eee8bb36 (P0) | 3: css/query/MediaQueryFeatures.cpp, style/StyleAdjuster.cpp, style/StyleResolveForDocument.cpp | static NeverDestroyed<Pagination> pagination; return pagination.get(); | keep |
| StyleEnvironment | `bool shouldBuildInteractionRegions() const` | eee8bb36 (P0) | 4: rendering/EventRegion.cpp, rendering/RenderBlock.cpp, rendering/RenderLayerBacking.cpp ... | return { }; | keep |
| StyleEnvironment | `std::optional<FramesPerSecond> displayNominalFramesPerSecond() const` | eee8bb36 (P0) | 2: animation/DocumentTimeline.cpp, platform/graphics/DisplayRefreshMonitorManager.cpp | return { }; | keep |
| StyleEnvironment | `std::optional<FramesPerSecond> preferredRenderingUpdateFramesPerSecond() const` | eee8bb36 (P0) | 1: animation/AnimationTimelinesController.cpp | return { }; | keep |
| StyleEnvironment | `std::optional<FramesPerSecond> preferredRenderingUpdateFramesPerSecond(OptionSet<PreferredRenderingUpdateOption>) const` | 03a7125c (P4) | 1: animation/AnimationTimelinesController.cpp | return { }; | keep |
| StyleEnvironment | `Seconds preferredRenderingUpdateInterval() const` | eee8bb36 (P0) | 4: animation/AnimationTimelinesController.cpp, animation/DocumentTimeline.cpp, html/CheckboxInputType.cpp ... | return 1_s / 60; | keep |
| StyleEnvironment | `bool imageAnimationEnabled() const` | eee8bb36 (P0) | 5: html/HTMLImageElement.cpp, rendering/RenderElement.cpp, rendering/RenderView.cpp ... | return { }; | keep |
| FrameViewHost | `BrowsingContext& browsingContext() const` | 60971b27 (P8) | 1: dom/IntersectionObserver.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `FrameView* parentFrameViewIncludingRemote() const` | 60971b27 (P8) | 1: dom/IntersectionObserver.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `RenderView* renderView() const` | 60971b27 (P8) | 40: css/CSSToLengthConversionData.cpp, css/CSSToLengthConversionData.h, css/ComputedStyleDependencies.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `LayoutRect layoutViewportRectIncludingObscuredInsets() const` | 60971b27 (P8) | 3: dom/IntersectionObserver.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `FloatRect absoluteToClientRect(FloatRect, std::optional<float>) const` | 60971b27 (P8) | 3: dom/IntersectionObserver.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `std::optional<LayoutRect> visibleRectOfChild(const BrowsingContext&) const` | 60971b27 (P8) | 1: dom/IntersectionObserver.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `LayoutPoint childFrameOwnerContentBoxLocation(const BrowsingContext&) const` | 60971b27 (P8) | 1: dom/IntersectionObserver.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `TransformationMatrix childFrameOwnerToRootContentTransform(const BrowsingContext&) const` | 60971b27 (P8) | 1: dom/IntersectionObserver.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `TransformationMatrix absoluteToChildFrameOwnerLocalTransform(const BrowsingContext&) const` | 60971b27 (P8) | 1: dom/IntersectionObserver.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `float documentToAbsoluteScaleFactor() const` | 52fea543 (P2) | 5: dom/MouseRelatedEvent.cpp, dom/MouseRelatedEvent.h, dom/ViewTransition.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `DoublePoint absoluteToDocumentPoint(DoublePoint point) const` | 52fea543 (P2) | 3: dom/MouseRelatedEvent.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `DoublePoint documentToClientPoint(DoublePoint point) const` | 52fea543 (P2) | 3: dom/MouseRelatedEvent.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `FloatPoint clientToLayoutViewportPoint(FloatPoint point) const` | 52fea543 (P2) | 3: dom/TreeScope.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `FloatPoint layoutViewportToAbsolutePoint(FloatPoint point) const` | 52fea543 (P2) | 3: dom/TreeScope.cpp, rendering/FrameView.cpp, rendering/FrameView.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `DocumentHost* documentHost() const` | 51c9d34e (P5) | 2: rendering/RenderScrollbar.cpp, rendering/RenderWidget.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void deviceOrPageScaleFactorChanged()` | 51c9d34e (P5) | 5: platform/graphics/GraphicsLayer.cpp, platform/graphics/texmap/coordinated/GraphicsLayerCoordinated.cpp, rendering/RenderLayerCompositor.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void scheduleResizeEventIfNeeded()` | 51c9d34e (P5) | 1: rendering/RenderWidget.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool useSlowRepaintsIfNotOverlapped() const` | 51c9d34e (P5) | 1: rendering/RenderWidget.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool frameOwnerContentIsSameOriginDomain(const HTMLFrameOwnerElement&, const Document&) const` | 51c9d34e (P5) | 1: rendering/RenderWidget.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void forceLayout()` | 64e6549e (P4) | 1: animation/KeyframeEffect.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `LayoutPoint scrollPositionRespectingCustomFixedPosition() const` | 64e6549e (P4) | 5: rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h, rendering/PositionedLayoutConstraints.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool isMainFrame() const` | eee8bb36 (P0) | 17: dom/DOMImplementation.cpp, dom/Document.cpp, dom/DocumentMarkerController.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool isRootFrame() const` | eee8bb36 (P0) | 3: rendering/RenderLayerBacking.cpp, rendering/RenderLayerCompositor.cpp, rendering/RenderObject.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `std::optional<FrameIdentifier> frameID() const` | eee8bb36 (P0) | 5: dom/Document.cpp, dom/Document.h, loader/cache/CachedResource.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `LocalFrameViewBase* rootFrameView() const // frame().rootFrame().view()` | eee8bb36 (P0) | 0 | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (74789ad4) |
| FrameViewHost | `LocalFrameViewBase* parentFrameView() const` | eee8bb36 (P0) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `LocalFrameViewBase* localMainFrameView() const` | eee8bb36 (P0) | 0 | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (74789ad4) |
| FrameViewHost | `RenderWidget* ownerRenderer() const` | eee8bb36 (P0) | 5: rendering/FrameView.cpp, rendering/RenderScrollbar.cpp, rendering/svg/RenderSVGRoot.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `HTMLFrameOwnerElement* ownerElement() const` | eee8bb36 (P0) | 22: css/MediaQueryList.cpp, dom/Attr.h, dom/Document.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void forEachChildFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>&) const // frame().tree() walks` | eee8bb36 (P0) | 0 | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (74789ad4) |
| FrameViewHost | `bool hasEverSetVisibilityAdjustment() const` | b9b0432d (P2) | 2: dom/Element.cpp, rendering/RenderLayer.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `Document* outermostFullscreenDocument() const` | 9c6772b5 (P6) | 2: dom/Document.cpp, rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `Element* fullscreenElement(Document&) const` | 9c6772b5 (P6) | 10: css/SelectorCheckerTestFunctions.h, dom/Document.cpp, dom/DocumentFullscreen.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `Document* document() const` | a90bb957 (P6) | 407: animation/AcceleratedEffectStackUpdater.cpp, animation/AnimationTimelinesController.cpp, animation/AnimationTimelinesController.h ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool shouldUpdate() const` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `FloatBoxExtent layoutViewportObscuredInsets() const` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `const Settings& settings() const` | 9c50e2e3 (P6) | 179: animation/AnimationTimelinesController.cpp, animation/DocumentTimeline.cpp, animation/KeyframeEffect.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `AtomString overrideMediaType() const` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void updateCanBlitOnScrollRecursively()` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void didAddOrRemoveViewportConstrainedObjects()` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void setNeedsOneShotDrawingSynchronization()` | 9c50e2e3 (P6) | 3: rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h, rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool hasParentFrame() const` | 9c50e2e3 (P6) | 1: rendering/RenderView.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `std::optional<bool> ownerElementDarkAppearance() const` | 9c50e2e3 (P6) | 1: rendering/RenderView.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool shouldUsePrintingLayout() const` | 9c50e2e3 (P6) | 2: rendering/RenderView.cpp, rendering/RenderView.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `std::optional<ScrollbarOverlayStyle> preferredScrollbarOverlayStyle() const` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void updateBackgroundRecursively(const std::optional<Color>& color)` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `BoxSideSet calculateExtendedBackgroundMode() const` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void updateTilesForExtendedBackgroundMode(BoxSideSet mode)` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void checkAndDispatchDidReachVisuallyNonEmptyState()` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void detachCustomScrollbars()` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool hasFrameView() const` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void updateValidationBubbleStateIfNeeded()` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void applyRecursivelyWithVisibleRect(NOESCAPE const Function<void(LocalFrameViewBase&, const IntRect&)>& callback)` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void resumeVisibleImageAnimations(const IntRect& rect)` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void didChangeScrollOffset()` | 9c50e2e3 (P6) | 3: rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h, rendering/RenderLayerScrollableArea.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `ScrollbarMode scrollingMode() const` | 9c50e2e3 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void forEachRenderedDescendantFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>& callback) const` | 1483b162 (P6) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void forEachFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>& callback) const` | 1483b162 (P6) | 2: rendering/LocalFrameViewBase.cpp, rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void triggerRenderingUpdateForTesting()` | 1483b162 (P6) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool hasRemoteFrame(const RenderWidget& widget) const` | 1483b162 (P6) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `OptionSet<LayoutMilestone> milestonesPendingPaint() const` | 1483b162 (P6) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void firePaintRelatedMilestonesIfNeeded()` | 1483b162 (P6) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `const Settings* pageSettings() const` | a90bb957 (P6) | 4: rendering/FrameView.cpp, rendering/LocalFrameViewBase.cpp, rendering/RenderView.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `float frameScaleFactor() const` | a90bb957 (P6) | 11: dom/Element.cpp, dom/Touch.cpp, dom/TreeScope.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `float pageZoomFactor() const` | 4f6abc58 (P6) | 14: dom/Document.cpp, dom/Element.cpp, dom/Touch.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `TiledBacking* tiledBacking() const` | 4f6abc58 (P6) | 5: platform/graphics/GraphicsLayer.cpp, rendering/LocalFrameViewBase.cpp, rendering/RenderLayerBacking.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void broadcastLayoutViewportRect(const LayoutRect& rect)` | 4f6abc58 (P6) | 1: rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool isAutoSizeEnabled() const` | af4adb39 (P6) | 2: rendering/LocalFrameViewBase.h, rendering/RenderBox.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool hasEnoughContentForVisualMilestones() const` | af4adb39 (P6) | 2: rendering/LocalFrameViewBase.h, rendering/updating/RenderTreeBuilder.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void autoSizeIfEnabled()` | 4f6abc58 (P6) | 1: rendering/LocalFrameViewLayoutContext.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void adjustViewSize()` | 4f6abc58 (P6) | 2: rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewLayoutContext.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void willDoLayout(SingleThreadWeakPtr<RenderElement> root)` | 4f6abc58 (P6) | 1: rendering/LocalFrameViewLayoutContext.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void didLayout(SingleThreadWeakPtr<RenderElement> root, bool defer)` | 4f6abc58 (P6) | 3: rendering/LocalFrameViewLayoutContext.cpp, rendering/LocalFrameViewLayoutContext.h, rendering/RenderLayerScrollableArea.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void performPostLayoutTasks()` | 4f6abc58 (P6) | 1: rendering/LocalFrameViewLayoutContext.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void applyPaginationToViewport()` | 4f6abc58 (P6) | 1: rendering/LocalFrameViewLayoutContext.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void didLayoutRenderTree()` | 4f6abc58 (P6) | 2: rendering/LocalFrameViewLayoutContext.cpp, rendering/RenderLayerScrollableArea.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `float deviceScaleFactor() const` | eee8bb36 (P0) | 70: animation/KeyframeEffect.cpp, css/query/MediaQueryFeatures.cpp, dom/DataTransfer.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `float pageScaleFactor() const` | eee8bb36 (P0) | 8: platform/ScrollAnimator.cpp, platform/ScrollingEffectsController.cpp, platform/graphics/texmap/GraphicsLayerTextureMapper.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `std::optional<float> pageScaleFactorIfPresent() const` | 3932aa98 (P8) | 1: dom/IntersectionObserver.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `float zoomedOutPageScaleFactor() const` | eee8bb36 (P0) | 2: rendering/RenderLayerBacking.cpp, rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool delegatesScaling() const` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool overlayScrollbarsLockedHidden() const` | 258280e0 (P6) | 1: rendering/RenderLayerScrollableArea.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool isPageVisible() const` | eee8bb36 (P0) | 1: rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool isInWindow() const` | eee8bb36 (P0) | 2: rendering/RenderLayerBacking.cpp, rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool isPageActive() const // focusController().isActive()` | eee8bb36 (P0) | 7: css/SelectorCheckerTestFunctions.h, dom/Document.cpp, rendering/FrameView.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `int pageHeaderHeight() const // FrameView::headerHeight` | eee8bb36 (P0) | 1: rendering/FrameView.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `int pageFooterHeight() const` | eee8bb36 (P0) | 1: rendering/FrameView.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `FloatBoxExtent obscuredContentInsets(InsetType) const` | eee8bb36 (P0) | 5: platform/ScrollView.cpp, rendering/BackgroundPainter.cpp, rendering/FrameView.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `CornerRadii scrollbarAvoidanceCornerRadii() const` | eee8bb36 (P0) | 2: platform/ScrollView.cpp, rendering/FrameView.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `float visibleContentScaleFactor() const` | eee8bb36 (P0) | 2: platform/ScrollView.cpp, rendering/FrameView.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `HostWindow* hostWindow() const // Chrome (already an abstract platform class)` | eee8bb36 (P0) | 12: dom/DataTransfer.cpp, html/HTMLSelectElement.cpp, html/SearchInputType.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void invalidateContentsAndRootView(const IntRect&)` | eee8bb36 (P0) | 2: platform/ScrollView.cpp, rendering/FrameView.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void recommendedScrollbarStyleDidChange(ScrollbarStyle)` | eee8bb36 (P0) | 1: rendering/FrameView.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `const Pagination& pagePagination() const` | eee8bb36 (P0) | 2: rendering/LocalFrameViewBase.cpp, rendering/RenderView.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool imageAnimationEnabled() const` | eee8bb36 (P0) | 5: html/HTMLImageElement.cpp, rendering/RenderElement.cpp, rendering/RenderView.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool inLowQualityImageInterpolationMode() const` | eee8bb36 (P0) | 1: rendering/ImageQualityController.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `OptionSet<FilterRenderingMode> preferredFilterRenderingModes(const GraphicsContext&) const` | eee8bb36 (P0) | 3: rendering/RenderLayerFilters.cpp, rendering/svg/legacy/LegacyRenderSVGResourceFilter.cpp, style/values/images/kinds/StyleFilterImage.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `Headroom displayEDRHeadroom() const` | eee8bb36 (P0) | 1: rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool hdrLayersRequireTonemapping() const` | eee8bb36 (P0) | 1: rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `Color underPageBackgroundColorOverride() const` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool shouldBuildInteractionRegions() const` | eee8bb36 (P0) | 4: rendering/EventRegion.cpp, rendering/RenderBlock.cpp, rendering/RenderLayerBacking.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool shouldBuildEditableRegion() const` | eee8bb36 (P0) | 3: rendering/RenderBlock.cpp, rendering/RenderElement.cpp, rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `MonotonicTime lastRenderingUpdateTimestamp() const` | eee8bb36 (P0) | 1: rendering/RenderLayer.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void scheduleRenderingUpdate(OptionSet<RenderingUpdateStep>)` | eee8bb36 (P0) | 15: animation/DocumentTimeline.cpp, animation/ScrollTimeline.cpp, dom/Document.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void setPageIsPainting(bool)` | eee8bb36 (P0) | 1: rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool pageIsPainting() const` | eee8bb36 (P0) | 1: rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool hasLocalDataForURL(const URL&) const` | eee8bb36 (P0) | 1: rendering/HitTestResult.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `URL applyLinkDecorationFiltering(const URL&, LinkDecorationFilteringTrigger) const` | eee8bb36 (P0) | 1: rendering/HitTestResult.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void addRelevantRepaintedObject(const RenderObject&, const LayoutRect&)` | eee8bb36 (P0) | 4: rendering/RenderImage.cpp, rendering/TextBoxPainter.cpp, rendering/svg/RenderSVGImage.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void addRelevantUnpaintedObject(const RenderObject&, const LayoutRect&)` | eee8bb36 (P0) | 4: rendering/RenderImage.cpp, rendering/svg/RenderSVGImage.cpp, rendering/svg/RenderSVGRoot.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void didLayout(bool isScrollRelatedLayout) // ChromeClient::didLayout + FrameLoader milestones` | eee8bb36 (P0) | 3: rendering/LocalFrameViewLayoutContext.cpp, rendering/LocalFrameViewLayoutContext.h, rendering/RenderLayerScrollableArea.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void willPaintContents(bool flattened)` | eee8bb36 (P0) | 3: rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h, rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void didPaintContents(bool flattened, bool paintingDisabled)` | eee8bb36 (P0) | 3: rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h, rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `GraphicsLayerFactory* graphicsLayerFactory() const` | eee8bb36 (P0) | 3: rendering/RenderLayerBacking.cpp, rendering/RenderLayerCompositor.cpp, rendering/RenderLayerCompositor.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void attachRootGraphicsLayer(GraphicsLayer*)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void didFlushCompositingLayers()` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void didAddHeaderLayer(GraphicsLayer&)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void didAddFooterLayer(GraphicsLayer&)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `CompositingTriggerFlags allowedCompositingTriggers() const` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `std::optional<CompositingPolicy> compositingPolicyOverride() const` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool shouldUseTiledBacking() const` | eee8bb36 (P0) | 1: rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool isUsingUISideCompositing() const` | eee8bb36 (P0) | 1: rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool hasStablePageScaleFactor() const` | eee8bb36 (P0) | 1: rendering/RenderLayer.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `const FixedContainerEdges& fixedContainerEdges() const` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void setNeedsFixedContainerEdgesUpdate()` | eee8bb36 (P0) | 1: rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void pageExtendedBackgroundColorDidChange()` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `size_t pageOverlayCount() const` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool hasDocumentOverlays() const` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `GraphicsLayer* layerWithDocumentOverlays()` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `ScrollingNodeRegistry* scrollingNodeRegistry() const` | eee8bb36 (P0) | 5: rendering/LocalFrameViewBase.cpp, rendering/RenderLayer.cpp, rendering/RenderLayerBacking.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `PerformanceLoggingClient* performanceLoggingClient() const` | eee8bb36 (P0) | 0 | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (74789ad4) |
| FrameViewHost | `DebugOverlayVisibility debugOverlayVisibility() const` | 16e75956 (P6) | 1: rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void logFilledVisibleFreshTile(unsigned blankPixelCount)` | 16e75956 (P6) | 1: rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void ensureScrollbarsController(ScrollableArea&, bool update) const` | eee8bb36 (P0) | 2: rendering/RenderLayerCompositor.cpp, rendering/RenderLayerScrollableArea.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void didStartOverflowScroll()` | eee8bb36 (P0) | 1: rendering/RenderLayerScrollableArea.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void didEndOverflowScroll()` | eee8bb36 (P0) | 1: rendering/RenderLayerScrollableArea.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void attachWheelEventTestMonitorIfNeeded(ScrollAnimator&) const` | eee8bb36 (P0) | 3: rendering/RenderBox.cpp, rendering/RenderLayerScrollableArea.cpp, rendering/RenderListBox.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void attachWheelEventTestMonitorIfNeeded(ScrollableArea&) const` | 51c9d34e (P5) | 3: rendering/RenderBox.cpp, rendering/RenderLayerScrollableArea.cpp, rendering/RenderListBox.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool isHandlingWheelEvent() const` | eee8bb36 (P0) | 2: rendering/RenderLayerScrollableArea.cpp, rendering/RenderListBox.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `DoublePoint lastKnownMousePosition() const` | eee8bb36 (P0) | 3: dom/Element.cpp, rendering/RenderLayerScrollableArea.cpp, rendering/RenderListBox.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void scheduleCursorUpdate()` | eee8bb36 (P0) | 2: dom/ImageOverlay.cpp, rendering/RenderElement.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `void showPopupMenu(PopupMenu&, const IntRect&, int selectedIndex)` | 61e13ac5 (P5) | 1: rendering/RenderSearchField.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep: one declaration; the body is P6 4b5d22b0 (lead decision PR #4) |
| FrameViewHost | `RefPtr<SearchPopupMenu> createSearchPopupMenu(PopupMenuClient&) const` | eee8bb36 (P0) | 1: rendering/RenderSearchField.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `std::optional<LayerHostingContextIdentifier> remoteLayerHostingContext(const RenderWidget&) const` | cbd37be2 (P6) | 2: rendering/RenderLayerBacking.cpp, rendering/RenderLayerCompositor.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `std::optional<String> remoteLayerTreeAsText(const RenderWidget&, size_t indent, OptionSet<LayerTreeAsTextOptions>) const` | cbd37be2 (P6) | 1: rendering/RenderLayerBacking.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `VisiblePosition visiblePositionForPoint(const IntPoint&) const` | eee8bb36 (P0) | 5: editing/Editing.cpp, editing/VisibleUnits.cpp, rendering/HitTestResult.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `std::optional<SimpleRange> rangeForPoint(const IntPoint&)` | eee8bb36 (P0) | 1: rendering/HitTestResult.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `LocalFrameViewLayoutContext& layoutContext()` | 4b448ce4 (P1) | 46: dom/Document.cpp, layout/integration/LayoutIntegrationFormattingContextLayout.cpp, layout/integration/inline/LayoutIntegrationLineLayout.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `bool isPainting() const` | 4b448ce4 (P1) | 4: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `bool needsLayout() const` | 4b448ce4 (P1) | 59: dom/Document.cpp, dom/DocumentMarkerController.cpp, html/HTMLFormElement.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `void willRecalcStyle()` | 4b448ce4 (P1) | 8: dom/Document.cpp, dom/Element.cpp, rendering/LocalFrameViewBase.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `void styleAndRenderTreeDidChange()` | 4b448ce4 (P1) | 3: dom/Document.cpp, platform/ScrollView.cpp, rendering/LocalFrameViewBase.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `void viewportContentsChanged()` | 4b448ce4 (P1) | 4: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `void updateBaseBackgroundColorIfNecessary()` | 4b448ce4 (P1) | 3: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `void flushAnyPendingPostLayoutTasks()` | 4b448ce4 (P1) | 3: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `void willDestroyRenderTree()` | 4b448ce4 (P1) | 3: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `void didDestroyRenderTree()` | 4b448ce4 (P1) | 3: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `void fireLayoutRelatedMilestonesIfNeeded()` | 4b448ce4 (P1) | 1: dom/Document.cpp | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `bool isVisuallyNonEmpty() const` | 4b448ce4 (P1) | 6: dom/Document.cpp, rendering/LocalFrameViewBase.h, rendering/RenderLayer.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `bool hasEverPainted() const` | 4b448ce4 (P1) | 2: dom/Document.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `const WeakHashSet<ScrollableArea>* scrollableAreas() const` | 4b448ce4 (P1) | 3: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `const WeakHashSet<ScrollableArea>* scrollableAreasForAnimatedScroll() const` | 4b448ce4 (P1) | 2: dom/Document.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `void adjustScrollAnchoringPositionForScrollableAreas()` | 4b448ce4 (P1) | 3: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `ScrollableArea* scrollableAreaForNode(ContainerNode& node)` | 4b448ce4 (P1) | 3: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `void invalidateScrollbarsForAllScrollableAreas()` | 4b448ce4 (P1) | 3: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `void setIsInWindow(bool value)` | 4b448ce4 (P1) | 7: dom/Document.cpp, platform/graphics/GraphicsLayer.cpp, rendering/RenderLayerBacking.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| FrameViewHost | `float absoluteToDocumentScaleFactor(std::optional<float> zoom) const` | 4b448ce4 (P1) | 3: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `FloatSize documentToClientOffset() const` | 4b448ce4 (P1) | 4: dom/Document.cpp, dom/MouseRelatedEvent.cpp, rendering/LocalFrameViewBase.cpp ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `FloatRect absoluteToDocumentRect(FloatRect rect, std::optional<float> zoom) const` | 4b448ce4 (P1) | 3: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `FloatRect documentToClientRect(FloatRect rect) const` | 4b448ce4 (P1) | 3: dom/Document.cpp, rendering/LocalFrameViewBase.cpp, rendering/LocalFrameViewBase.h | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `bool isTransparent() const` | 4b448ce4 (P1) | 23: dom/Document.cpp, dom/Element.cpp, rendering/BorderEdge.h ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | **delete** (57824bdf) |
| FrameViewHost | `void updateLayoutAndStyleIfNeededRecursive(OptionSet<LayoutOptions> = { })` | 9788502e (P1) | 5: dom/Document.cpp, dom/DocumentMarkerController.cpp, rendering/LocalFrameViewBase.h ... | always present: reached through a LocalFrameViewBase/FrameView, which exists only in a frame | keep |
| ScrollingNodeRegistry | `std::unique_ptr<LayerTreeHitTestLock> lockLayersForHitTesting()` | d179b966 (P6) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `std::optional<ScrollingNodeID> createNode(FrameIdentifier, ScrollingNodeType, ScrollingNodeID newNodeID)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `std::optional<ScrollingNodeID> insertNode(FrameIdentifier, ScrollingNodeType, ScrollingNodeID newNodeID, std::optional<ScrollingNodeID> , size_t = notFound)` | eee8bb36 (P0) | 3: dom/Range.cpp, dom/Range.h, rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void unparentNode(ScrollingNodeID)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void unparentChildrenAndDestroyNode(std::optional<ScrollingNodeID>)` | eee8bb36 (P0) | 3: rendering/LayerAncestorClippingStack.cpp, rendering/RenderLayerBacking.cpp, rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void clearAllNodes(FrameIdentifier)` | eee8bb36 (P0) | 0 | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | **delete** (74789ad4) |
| ScrollingNodeRegistry | `Vector<ScrollingNodeID> childrenOfNode(ScrollingNodeID) const` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `ScrollingNodeID uniqueScrollingNodeID()` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void setNodeLayers(ScrollingNodeID, const NodeLayers&)` | eee8bb36 (P0) | 2: rendering/LayerAncestorClippingStack.cpp, rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void setScrollingNodeScrollableAreaGeometry(std::optional<ScrollingNodeID>, ScrollableArea&)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void setFrameScrollingNodeState(ScrollingNodeID, const LocalFrameViewBase&)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void setViewportConstraintedNodeConstraints(ScrollingNodeID, const ViewportConstraints&)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void setPositionedNodeConstraints(ScrollingNodeID, const AbsolutePositionConstraints&)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void setRelatedOverflowScrollingNodes(ScrollingNodeID, Vector<ScrollingNodeID>&&)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void setSynchronousScrollingReasons(std::optional<ScrollingNodeID>, OptionSet<SynchronousScrollingReason>)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `OptionSet<SynchronousScrollingReason> synchronousScrollingReasons(std::optional<ScrollingNodeID>) const` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `bool hasSynchronousScrollingReasons(std::optional<ScrollingNodeID> nodeID) const` | eee8bb36 (P0) | 1: rendering/RenderLayerBacking.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void setLayerHostingContextIdentifierForFrameHostingNode(ScrollingNodeID, std::optional<LayerHostingContextIdentifier>)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void scrollableAreaScrollbarLayerDidChange(ScrollableArea&, ScrollbarOrientation)` | eee8bb36 (P0) | 2: rendering/RenderLayerBacking.cpp, rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void frameViewRootLayerDidChange(LocalFrameViewBase&)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void frameViewWillBeDetached(LocalFrameViewBase&)` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void frameViewFixedObjectsDidChange(LocalFrameViewBase&)` | eee8bb36 (P0) | 2: rendering/LocalFrameViewBase.cpp, rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void frameViewEventTrackingRegionsChanged(LocalFrameViewBase&)` | eee8bb36 (P0) | 1: rendering/LocalFrameViewBase.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `bool coordinatesScrollingForFrameView(const LocalFrameViewBase&) const` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `bool coordinatesScrollingForOverflowLayer(const RenderLayer&) const` | eee8bb36 (P0) | 1: rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `bool hasSubscrollers(FrameIdentifier) const` | eee8bb36 (P0) | 2: rendering/RenderLayerBacking.cpp, rendering/RenderLayerCompositor.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `bool shouldUpdateScrollLayerPositionSynchronously(const LocalFrameViewBase&) const` | eee8bb36 (P0) | 1: rendering/RenderLayer.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `bool requestScrollToPosition(ScrollableArea&, const ScrollPosition&, const ScrollPositionChangeOptions&)` | eee8bb36 (P0) | 4: platform/ScrollView.cpp, platform/ScrollableArea.cpp, rendering/RenderLayerScrollableArea.cpp ... | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `bool requestStartKeyboardScrollAnimation(ScrollableArea&, const KeyboardScroll&)` | eee8bb36 (P0) | 2: platform/ScrollableArea.cpp, rendering/RenderLayerScrollableArea.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `bool requestStopKeyboardScrollAnimation(ScrollableArea&, bool)` | eee8bb36 (P0) | 2: platform/ScrollableArea.cpp, rendering/RenderLayerScrollableArea.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `void stopAnimatedScroll(ScrollableArea&)` | eee8bb36 (P0) | 4: platform/ScrollAnimator.cpp, platform/ScrollSnapAnimatorState.cpp, platform/ScrollingEffectsController.cpp ... | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `bool isUserScrollInProgress(std::optional<ScrollingNodeID>) const` | eee8bb36 (P0) | 6: platform/KeyboardScrollingAnimator.cpp, platform/ScrollableArea.cpp, platform/ScrollingEffectsController.cpp ... | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `bool isRubberBandInProgress(std::optional<ScrollingNodeID>) const` | eee8bb36 (P0) | 3: platform/ScrollView.cpp, rendering/RenderLayerScrollableArea.cpp, rendering/ScrollbarUpdateScope.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `bool isScrollSnapInProgress(std::optional<ScrollingNodeID>) const` | eee8bb36 (P0) | 3: platform/ScrollableArea.cpp, platform/ScrollingEffectsController.cpp, rendering/RenderLayerScrollableArea.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| ScrollingNodeRegistry | `WheelEventHandlingResult handleWheelEventForScrolling(const PlatformWheelEvent&, ScrollingNodeID, std::optional<WheelScrollGestureState>)` | eee8bb36 (P0) | 2: platform/ScrollableArea.cpp, rendering/RenderLayerScrollableArea.cpp | no registry: scrollingNodeRegistry() is null, as scrollingCoordinator() was | keep |
| DocumentHost | `DocumentLoadFacts committedLoadFacts(const Document&) const // each field keeps its loader; see DocumentLoadFacts.h` | 37068caf (Z-B) | 2: dom/Document.cpp, dom/DocumentLoadFacts.h | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `SandboxFlags sandboxFlagsFromSandboxAttributeNotCSP() const` | 37068caf (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `ReferrerPolicy effectiveReferrerPolicy() const` | 37068caf (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `ContentSecurityPolicyOverride overrideContentSecurityPolicy() const // loader client, then committed status` | 37068caf (Z-B), PR #16 review: status read after the callback | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `bool shouldForceUniversalAccessFromLocalURL(const URL&) const // loader client` | 37068caf (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `SecurityOrigin& topOrigin() const` | 37068caf (Z-B) | 7: dom/Document.cpp, dom/DocumentInlines.h, dom/DocumentSecurityOrigin.h ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `bool cookieEnabledSetting() const // page->settings().cookieEnabled()` | 37068caf (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `void remoteCookiesEnabled(const Document&, CompletionHandler<void(bool)>&&) const` | 37068caf (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `void clearCookieCacheForHost(const String&)` | 37068caf (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `std::optional<uint64_t> noiseInjectionHashSalt(const RegistrableDomain&) const` | 37068caf (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `std::optional<CrossOriginOpenerPolicy> mainFrameCrossOriginOpenerPolicy() const` | 37068caf (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `bool isMaskedURLScheme(StringView) const // page->maskedURLSchemes()` | 37068caf (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `uint64_t browsingContextGroupID() const // page->browsingContextGroupIdentifier(), 0 when absent` | bc768e73 (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `GraphicsClient* graphicsClient() const // page->chrome()` | bc768e73 (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `bool allowsContentJavaScriptFromMostRecentNavigation() const // loader client` | bc768e73 (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `void broadcastFrameDocumentIsSandboxedOrigin(bool) // loader client (site isolation)` | bc768e73 (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `bool isFullyActive(const Document&) const // HTML "fully active" over the frame tree` | bc768e73 (Z-B) | 7: dom/Document.cpp, dom/Document.h, dom/DocumentFullscreen.cpp ... | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `bool ancestorsAreSecureContexts(NOESCAPE const Function<bool(const Document&)>&) const` | bc768e73 (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| DocumentHost | `Document* topLevelAncestorDocument() const // null when the top ancestor is remote` | bc768e73 (Z-B) | 1: dom/Document.cpp | no host: Document::host()/boundHost()/pageHost() is null and the caller keeps the pre-G1 no-frame branch | keep (new in Z-B Z3) |
| Image (platform) | `bool isDimensionless() const` | a32f73ff (P5) | 1: rendering/RenderImage.cpp | base `Image`: false | keep (no overlap with P7's operations) |
| Image (platform) | `RenderReplaced* embeddedSVGRoot() const` | a32f73ff (P5) | 1: rendering/RenderImage.cpp | base `Image`: nullptr | keep |
| Image (platform) | `void scheduleStartAnimation()` | a32f73ff (P5) | 1: rendering/RenderElement.cpp | base `Image`: startAnimation() | keep |
| Image (platform) | `SVGDocument* svgDocument() const` | fbeec834 (P7) | 1: svg/IsolatedSVGDocumentContext.cpp | base `Image`: nullptr | keep (Z-C consumes it) |
| Image (platform) | `RefPtr<Image> createForContainer(const FloatSize&, float, const URL&)` | fbeec834 (P7) | 1: svg/graphics/SVGImageCache.cpp | base `Image`: nullptr | keep (Z-C consumes it) |

## Z results

Closing step Z (Z1, Z2, Z-A, Z-B, Z-C, Z-D), final package Z-D (Claude Opus 5.5, 2026-12-02). Link gate: `BUILD_DIR=build/g1 scripts/g1-gate.sh` (PAGE cuts per component dom / style / render / css). Include gate: `scripts/check-layer-includes.py --build build/g1` (violation pairs). Each row was measured by its package on its own base, so the rows show the trend, not one continuous series. The P packages merged between the rows account for the rest of each drop.

| Point | Base | PAGE dom / style / render / css | Include violations |
|---|---|---|---|
| P0 baseline | before P1 | 850 / 826 / 828 / 826 | 9,154 |
| Plan time (Z plan) | 75183424 (P0, P1, P2, P4, P6 merged) | 289 each | 8,368 |
| Z1: data and model headers classified (#8) | 75183424 | 289 each (unchanged) | 8,368 → 3,545 |
| Z2: platform upward edges (#9) | P3-less tree | 289 → 287 each | unchanged |
| Brief time | 639abaa7 (P3 merged) | 141 each | 2,220 |
| Z-A: render accessors, AccessibilityRegionContext exception (#15) | 6859cff2 (P5 merged) | 32 → 23 each | 482 → 481 |
| Z-B: P0b reconciliation, Document load facts (#16) | 6859cff2 | 32 → 14 each | 482 → 407 |
| Z-C: CSP, CORS, SVG image factory (#20) | 9a941945 | 5 → **0** each (link gate GREEN) | 404 → 378 |
| Z-D: relocation, directory classification, G2 boundary section | 2bd13b31 (Z-C, G2 P5, G3 P0 and G5 P0 merged) | 0 → **0** (seams unchanged) | 378 → **0**, plus 10 G2-boundary pairs listed, not counted |

**Final G1 gate (Z-D, merged tree).** `scripts/g1-gate.sh` without `--report-only` exits 0. dom, style, render and css: 0 PAGE cuts each. The 9 `AccessibilityRegionContext` edges are exempt under the explicit exception, and the axregion proof holds. STOP cuts reported for G2: dom 343, style 340, render 340, css 0. Before Z-D they were 344 / 341 / 341. The seams of all five runs (dom, style, render, css, axregion) were identical before and after the six move groups (start commit compared with f782c810). The one STOP seam that is gone, `Style::crossfadeBlend → CachedResourceHandleBase::get` (a static helper in `StyleImageWrapper.cpp`), went away with the G2 P5 merge's re-bundling of style sources. It is now inlined into its caller, which already has its own STOP edges. Include gate: 209 lower-layer objects (206 before the G3 P0 and G5 P0 merge added three), 0 violations. The "G2 boundary" section lists 10 pairs into 7 headers: `CachedResourceSlot.h` 4, and `MemoryCache.h`, `LinkPreloadResourceClients.h`, `CachedRawResource.h`, `CachedRawResourceClient.h`, `CachedScript.h` and `CachedTextTrack.h` 1 each. The decision rows are in `docs/cut/G1-data-headers.md` under "G2 boundary". `scripts/check-quick.sh` now runs the include gate as a required step.

**What Z-D changed in the gate.** Classification follows directories again. The editing models, DOM models, CSP, render values and the webdata headers moved to `dom/editing/`, `dom/`, `dom/csp/`, `rendering/`, `html/parser/`, `css/` and `platform/network/` (165 renames, one `git mv` commit per group). `MODEL`, `RECLASSIFIED`, `MODEL_PREFIXES` and the stem cases of `lower_source()` are deleted, and so are the stem and prefix overrides in `docs/layers.txt`. The 363 non-boundary pairs that remained at Z-D's start all came from 9 mixed unified bundles (`editing-1/3/8/9`, `loader-4`, `page-9/10/11/12`), where a reclassified model `.cpp` shared an object with page, editing or loader runtime files. After the moves, the models compile in bundles of their own layer, and those bundles report 0 pairs. The G2-boundary pairs went from 15 to 10. `CachedRawResource.h` and `CachedRawResourceClient.h` dropped from 3 to 1 each, because the moves split the bundle that had reached them three times. `LoaderStrategy.h` dropped from 1 to 0, because its includer `platform/PlatformStrategies.cpp` is no longer bundled with lower sources.

**Review round (PR #30, 2026-12-02).** F1: `check-layer-includes.py` fails closed. The expected lower-layer objects come from the configured build graph (`ninja -t compdb`, with unified-source members read from the generated bundle files), and the gate exits 2, also with `--report-only`, when an expected object or its dependency record is missing or STALE, a source or unified-source member is missing from its record, a recorded dependency does not exist, or the graph holds no lower-layer object. `--self-test` (ten fixtures, including the review scenario of one clean record and one omitted object that includes `Page.h`) runs in `check-quick.sh` and `g1-gate.sh`. On the real tree the result is unchanged: 209 lower-layer objects, 0 violations, 10 G2-boundary pairs. The first run of the new gate on the merged tree exited 2 for five objects (`UnifiedSource-html-8`, `layout-7`, `layout-10`, `style-6`, `svg-7`) whose records named moved headers: the shared-ccache stale `.d` effect, which the old gate reported as false pairs or not at all. They were deleted and rebuilt with `CCACHE_RECACHE=1`. F2: every one of the 38 remaining allow entries has a decision row with target layer and owner (the 19 P0 `page/` entries: G2 Z, lead decision), and `--check-decisions` checks them. F3: 378 = 363 + 15. G7 rebaseline: the 103 pagerun and 1 axtree manifest entries for relocated files are removed and the four split-off page-runtime TUs are listed; `g7-gate.sh --report-only` went from exit 2 (`g7-includes.py` rejected the missing manifest `.cpp`) to completing; the include scan covers pagerun 243 TUs (906 file/header violations at the P0 baseline, 830 now), axtree 59 (2,346, 1,451), docshot 2 (59, 36), paintcompose 15 (564, 239), stylecompose 6 (201, 90). Link seams of the g1-gate are unchanged (PAGE 0/0/0/0, STOP 343/340/340/0).

**Left for G2 (resload, decision O2).** The G2-boundary headers above, plus `LoaderStrategy.h`, which `platform/PlatformStrategies.cpp:30` includes and which produces no pair. The STOP cuts. The allowlist entries G2 R relocates: the resload family, `ResourceLoaderOptions.h` and `FetchOptions*.h`. There are also 19 `page/` value entries from P0's allowlist (SettingsBase, FrameIdentifier, ScrollBehavior, ...). The lead assigned them to **G2 Z** (2026-12-02); each has a decision row with target layer and owner in `docs/cut/G1-data-headers.md` ("Remaining allowlist entries"), and `--check-decisions` validates every remaining allow entry. **G1 is complete except these 19 recorded allow entries, owned by G2 Z** (and the resload and fetch-option entries of G2 R). Also left for G2: `check-phase1.sh` D8 and D9 fail on the ASan-tree assertion in `Style::BuilderResolutionContext` (G2 P1); see the evidence list in `docs/cut/G1-data-headers.md`.
