// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/AbstractThreadSafeRefCountedAndCanMakeWeakPtr.h>
#include <wtf/CheckedPtr.h>
#include <wtf/Function.h>
#include <wtf/MonotonicTime.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/Seconds.h>
#include <WebCore/BoxExtents.h>
#include <WebCore/FloatSize.h>
#include <WebCore/DragImage.h>
#include <WebCore/SharedStringHash.h>
#include <WebCore/ScriptExecutionContextIdentifier.h>
#include <WebCore/FrameIdentifier.h>
#include <WebCore/IntDegrees.h>
#include <WebCore/PageIdentifier.h>
#include <WebCore/FrameLoadState.h>
#include <WebCore/RenderingUpdateStep.h>
#include <WebCore/InvalidateContentEventRegionsReason.h>
#include <WebCore/LinkDecorationFilteringTrigger.h>
#include <WebCore/NewFrameOpenerPolicy.h>
#include <WebCore/ReferrerPolicy.h>
#include <WebCore/SandboxFlags.h>
#include <pal/SessionID.h>


namespace WebCore {
class Page; class HTMLFormElement; class HTMLFormControlElement; class FormSubmissionAttributes; class CachedCSSStyleSheet; class StyleSheetContents; struct CSSParserContext;
enum FormSubmissionTrigger : unsigned;
enum class ContentSecurityPolicyModeForExtension : uint8_t;
class SecurityOriginData;
enum class PageIsEditable : bool { No, Yes };


struct StringWithDirection; struct ViewportArguments;
enum class LayoutMilestone : uint16_t;
enum class AdvancedPrivacyProtections : uint16_t;
enum class AutoplayPolicy : uint8_t;
enum class CachePolicy : uint8_t;
enum class ShouldOpenExternalURLsPolicy : uint8_t;
enum class IsMetaRefresh : bool;
enum class VisibilityState : bool;
enum class UserInterfaceLayoutDirection : bool;
enum class MediaProducerMutedState : uint8_t;
using MediaProducerMutedStateFlags = OptionSet<MediaProducerMutedState>;
class FragmentedSharedBuffer;
class ResourceRequest; class ResourceError;
enum class StoredCredentialsPolicy : uint8_t;
enum class DocumentKind : uint8_t { HTML, XHTML, Text, Image, PDFJS, Media, Model, SVG, XML };
class ImageBuffer; class RenderLayerModelObject; class LayoutSize; class LayoutRect;
class Page; class IntersectionObserver; class Settings; class Pasteboard; enum class WebContentReadingPolicy : bool;
struct ScrollToOptions; enum class ScrollClamping : bool; enum class ScrollSnapPointSelectionMethod : uint8_t; enum class SelectionRevealMode : uint8_t;
class DeviceOrientationUpdateProvider;
enum class HighlightVisibility : bool;
enum class ScreenProperty : uint8_t { Height, Width, ColorDepth, AvailLeft, AvailTop, AvailHeight, AvailWidth };

enum class MessageSource : uint8_t; enum class MessageLevel : uint8_t;
class BrowsingContext; class CookieJar; class Document; class DocumentInteraction; class DocumentUIClient;
class Element; class Event; class FormSubmission; class HTMLFrameOwnerElement; class HTMLImageElement;
class AnimationTimelinesController;
class RenderWidget;
class Page;
enum class DocumentClass : uint16_t;
class CachedImage; class HostWindow; class LocalFrame; class LocalFrameViewBase; class ResourceResponse; class SVGImageElement; class StyleEnvironment;
class RegistrableDomain; class SecurityOrigin; struct CrossOriginOpenerPolicy; struct DocumentLoadFacts; struct ContentSecurityPolicyOverride; class GraphicsClient;

class DocumentHost : public AbstractRefCountedAndCanMakeWeakPtr<DocumentHost> {
public:
    virtual bool useImageDocumentForSubframePDF() const = 0;
    virtual ~DocumentHost() = default;
    virtual bool locationChangePending() const = 0;
    virtual Document* topDocument() const = 0;
    virtual bool isProhibitedSelfReference(const URL&) const = 0;
    virtual ContentSecurityPolicyModeForExtension contentSecurityPolicyModeForExtension() const = 0;
    virtual std::optional<std::pair<uint16_t, uint16_t>> portsForUpgradingInsecureSchemeForTesting() const = 0;
    virtual void didChangeCSPOriginsThatUpgradeInsecureNavigations(const HashSet<SecurityOriginData>&) = 0;
    virtual bool shouldDisableCorsForRequestTo(const URL&) const = 0;
    // nullopt preserves Document::loader()'s missing/current-document guard.
    virtual std::optional<bool> lastNavigationWasAppInitiated(const Document&) const = 0;
    virtual void sendPing(URL&&, const URL&) = 0;
    // The anchor is the <a> or <area> element followed; the host reads its private click measurement attributes.
    virtual void changeLocationForAnchor(const URL&, const AtomString&, Event*, const ReferrerPolicy&, ShouldOpenExternalURLsPolicy, NewFrameOpenerPolicy, const AtomString&, Element& anchor) = 0;
    virtual void dispatchWillSendSubmitEvent(HTMLFormElement&, const AtomString&, Vector<std::pair<String, String>>&&) = 0;
    virtual void cancelFormSubmission(WeakPtr<FormSubmission>&) = 0;
    virtual bool prepareAndSubmitForm(HTMLFormElement&, HTMLFormControlElement*, const FormSubmissionAttributes&, Event*, bool processingUserGesture, FormSubmissionTrigger, WeakPtr<FormSubmission>&) = 0;
    virtual RefPtr<StyleSheetContents> restoreParsedStyleSheet(CachedCSSStyleSheet&, const CSSParserContext&, CachePolicy) = 0;

    virtual Ref<Document> createDocumentForMIMEType(DocumentKind, const String&, const Settings&, const URL&, std::optional<ScriptExecutionContextIdentifier>) = 0;

    virtual void cancelScheduledScrolls() = 0;
    virtual void scheduleScrollToFocusedElement(SelectionRevealMode) = 0;
    virtual String filterLinkDecoration(const String& value, LinkDecorationFilteringTrigger trigger) const = 0;
    virtual String readPasteboardMarkup(Pasteboard& pasteboard, WebContentReadingPolicy policy) = 0;
    // The drag image of a DataTransfer, drawn by the host (the DOM has no drawing code): of an element, or of the image of
    // a disconnected <img> given to setDragImage(), at the document's device scale factor.
    virtual DragImage createDragImageForElement(Ref<Element>&& element) = 0;
    virtual DragImage createDragImageForImage(CachedImage&, float deviceScaleFactor) = 0;
    virtual bool isAssociatedWithPage(const Page*) const = 0;
    virtual RefPtr<ImageBuffer> snapshotElementForViewTransition(RenderLayerModelObject&, const LayoutRect&, const LayoutSize&) = 0;
    // --- sibling services (same lifetime as the host; do not store) ---
    virtual const StyleEnvironment& styleEnvironment() const = 0;
    virtual DocumentUIClient& uiClient() = 0;
    virtual DocumentInteraction& interaction() = 0;
    virtual LocalFrameViewBase* frameView() const = 0;              // replaces document.view() below page
    // P0b (Z): dom and html code that keeps the view alive across a call, or hands it on, never names its type
    // (FrameViewRetention below). retainFrameView() refs the view; the release function derefs that exact view and does not
    // need the host, which may be gone by then. A host without a view answers { nullptr, nullptr }.
    struct RetainedFrameView {
        LocalFrameViewBase* view { nullptr };
        void (*release)(LocalFrameViewBase*) { nullptr };
    };
    virtual RetainedFrameView retainFrameView() = 0;
    virtual HostWindow* hostWindow() const = 0;                     // frameView()->hostWindow(); null without a view
    virtual Document* document() const = 0;                         // the frame's current document
    virtual LocalFrame* localFrame() const = 0;                     // opaque back pointer for Document::frame(); never dereferenced below page

    // Frame-dependent hit-test link check.
    virtual bool canDisplayURL(const Document&, const URL&) const = 0;
    // --- document binding (replaces Document's FrameDestructionObserver registration) ---
    // A bound document receives Document::hostWillDetachPage()/hostDestroyed() from the frame.
    virtual void bindDocument(Document&) = 0;
    virtual void unbindDocument(Document&) = 0;

    // --- position in the frame tree ---
    virtual bool isMainFrame() const = 0;
    virtual bool isRootFrame() const = 0;
    virtual std::optional<FrameIdentifier> frameID() const = 0;
    virtual bool hasPage() const = 0;
    virtual std::optional<PageIdentifier> pageID() const = 0;
    virtual HTMLFrameOwnerElement* ownerElement() const = 0;
    virtual Document* parentDocument() const = 0;                   // frame().tree().parent()->document()
    virtual Document* mainFrameDocument() const = 0;                // null when the main frame is remote
    virtual unsigned connectedSubframeCount() const = 0;

    // --- load lifecycle (FrameLoader) ---
    virtual void didFinishParsing() = 0;                            // loader().finishedParsing()
    virtual void checkCompleted() = 0;
    virtual void checkLoadComplete() = 0;
    virtual void completePageTransitionIfNeeded() = 0;
    virtual void didReachLayoutMilestone(OptionSet<LayoutMilestone>) = 0;
    virtual OptionSet<LayoutMilestone> requestedLayoutMilestones() const = 0;
    virtual void setDocumentVisualUpdatesAllowed(bool) = 0;
    virtual bool isLoadingMultipartContent(const Document&) const = 0;
    virtual RefPtr<FragmentedSharedBuffer> mainResourceData(const Document&) const = 0;
    virtual bool isInitialAboutBlank() const = 0;
    // document.open() (Document::open): stops a navigation in progress before the document is replaced, and tells
    // the loader afterwards that the document was opened by script.
    virtual void stopNavigationForDocumentOpen(Document&) = 0;
    virtual void didExplicitOpen() = 0;                             // advanceStatePastInitialEmptyDocument(), didExplicitOpen()
    // The load event (Document::implicitClose), in this order. The document's own steps run between them.
    virtual void willDispatchLoadEvent(Document&) = 0;              // XSLT, icon loading, pending load events of the page
    virtual void dispatchOnloadEvents() = 0;                        // the loader's, after the window's load and pageshow
    virtual void didDispatchLoadEvent(Document&) = 0;               // checkCallImplicitClose(), style and layout after load
    virtual void didFinishLoadEvent(Document&) = 0;                 // font faces, accessibility, SVG animations

    // --- loader facts ---
    virtual String referrer() const = 0;
    virtual String userAgent(const URL&) const = 0;
    // Document::loader(): current document only, never the provisional loader.
    virtual const ResourceResponse* currentDocumentResponse(const Document&) const = 0;
    // frame->loader().documentLoader(): the frame's committed loader, without Document::loader()'s current-document check.
    virtual const ResourceResponse* frameDocumentLoaderResponse() const = 0;
    virtual BrowsingContext& mainFrameContext() const = 0;
    virtual bool usesPerDocumentAutoplayBehavior() const = 0;
    virtual String responseMIMEType() const = 0;
    virtual CachePolicy subresourceCachePolicy(const URL&) const = 0;
    virtual bool shouldTreatURLAsSrcdocDocument(const URL&) const = 0;
    virtual bool mainFrameShouldSuppressTextInputFromEditing() const = 0;
    virtual void setTitle(const StringWithDirection&) = 0;          // DocumentLoader::setTitle via loader client
    virtual void loadApplicationManifest() = 0;
    virtual OptionSet<AdvancedPrivacyProtections> advancedPrivacyProtections() const = 0;

    // --- committed load facts and document security (Z3; Document::initSecurityContext and friends) ---
    virtual DocumentLoadFacts committedLoadFacts(const Document&) const = 0; // each field keeps its loader; see DocumentLoadFacts.h
    virtual SandboxFlags sandboxFlagsFromSandboxAttributeNotCSP() const = 0;
    virtual ReferrerPolicy effectiveReferrerPolicy() const = 0;
    virtual ContentSecurityPolicyOverride overrideContentSecurityPolicy() const = 0; // loader client, then committed status
    virtual bool shouldForceUniversalAccessFromLocalURL(const URL&) const = 0; // loader client
    virtual SecurityOrigin& topOrigin() const = 0;
    // Page facts; callers keep the old page guard through Document::pageHost().
    virtual bool cookieEnabledSetting() const = 0;                     // page->settings().cookieEnabled()
    virtual void remoteCookiesEnabled(const Document&, CompletionHandler<void(bool)>&&) const = 0;
    virtual void clearCookieCacheForHost(const String&) = 0;
    virtual std::optional<uint64_t> noiseInjectionHashSalt(const RegistrableDomain&) const = 0;
    virtual std::optional<CrossOriginOpenerPolicy> mainFrameCrossOriginOpenerPolicy() const = 0;
    virtual bool isMaskedURLScheme(StringView) const = 0;              // page->maskedURLSchemes()
    virtual uint64_t browsingContextGroupID() const = 0;               // page->browsingContextGroupIdentifier(), 0 when absent
    virtual GraphicsClient* graphicsClient() const = 0;                // page->chrome()
    // Frame facts behind Document's ScriptExecutionContext/SecurityContext overrides.
    virtual bool allowsContentJavaScriptFromMostRecentNavigation() const = 0; // loader client
    virtual void broadcastFrameDocumentIsSandboxedOrigin(bool) = 0;     // loader client (site isolation)
    virtual bool isFullyActive(const Document&) const = 0;             // HTML "fully active" over the frame tree
    // Walks the ancestor frames: local ones through the predicate on their document, remote ones
    // through their document security origin. False at the first insecure ancestor.
    virtual bool ancestorsAreSecureContexts(NOESCAPE const Function<bool(const Document&)>&) const = 0;
    virtual Document* topLevelAncestorDocument() const = 0;            // null when the top ancestor is remote

    // --- navigation requests (anchors, forms, meta refresh, link prefetch) ---
    virtual void changeLocation(const URL&, const AtomString& target, Event*, const ReferrerPolicy&, ShouldOpenExternalURLsPolicy,
        std::optional<NewFrameOpenerPolicy>, const AtomString& downloadAttribute) = 0;
    virtual void scheduleRefreshIfNeeded(Document&, const String& content, IsMetaRefresh) = 0;
    virtual void prefetch(const URL&, const Vector<String>& tags, std::optional<ReferrerPolicy>, bool lowPriority) = 0;
    virtual URL applyLinkDecorationFiltering(const URL&, LinkDecorationFilteringTrigger) const = 0;

    virtual bool updateIntersectionObservations(IntersectionObserver&) = 0;

    // DOM consumers of page data and frame-tree traversal.
    virtual FloatBoxExtent unobscuredSafeAreaInsets() const = 0;
    virtual FloatBoxExtent fullscreenInsets() const = 0;
    virtual Seconds fullscreenAutoHideDuration() const = 0;
    virtual String userStyleSheet() const = 0;
    virtual bool isLinkVisited(SharedStringHash, const URL& baseURL, const AtomString& attribute) const = 0;
    virtual void forEachAncestorDocument(NOESCAPE const Function<void(Document&)>&) const = 0;
    virtual void forEachDocumentInPage(NOESCAPE const Function<void(Document&)>&) const = 0;
    virtual void recordUserInteractionInAncestors(MonotonicTime) = 0;
    virtual void setUserDidInteractWithPageExcludingForcedUserGestures(bool) = 0;
    virtual void didSetVisibilityAdjustment() = 0;
    // P0b (N1): Page::hasEverSetVisibilityAdjustment(), which Element::isInVisibilityAdjustmentSubtree read through the frame view's host.
    virtual bool hasEverSetVisibilityAdjustment() const = 0;

    // --- page facts ---
    virtual PAL::SessionID sessionID() const = 0;
    virtual bool usesEphemeralSession() const = 0;
    virtual bool canUseCredentialStorage() const = 0;
    virtual CookieJar* cookieJar() const = 0;
    virtual void deleteCookie(const Document&, const URL&, const String&, CompletionHandler<void()>&&) const = 0;
    virtual const URL& mainFrameURL() const = 0;
    virtual bool isVisible() const = 0;
    virtual VisibilityState visibilityState() const = 0;
    virtual bool isEditablePage() const = 0;
    virtual bool autofocusProcessed() const = 0;
    virtual void setAutofocusProcessed() = 0;
    // Captures the current Page strongly so script cannot change the completion target.
    virtual Function<void()> autofocusProcessedCallback() = 0;
    virtual void setUserDidInteractWithPage(bool) = 0;
    virtual bool hasHadUserInteraction() const = 0;
    virtual const ViewportArguments* overrideViewportArguments() const = 0;
    virtual UserInterfaceLayoutDirection userInterfaceLayoutDirection() const = 0;
    virtual std::optional<Seconds> customHTMLTokenizerTimeDelay() const = 0; // HTMLParserScheduler

    // Returns a callback retaining the main browsing context until cache clients can resume.
    virtual Function<void()> suspendMemoryCacheClientCalls() = 0;
    virtual void timelineControllerMaximumAnimationFrameRateDidChange(AnimationTimelinesController&) = 0;

    // --- rendering-update scheduling ---
    virtual void scheduleRenderingUpdate(OptionSet<RenderingUpdateStep>) = 0;
    virtual void invalidateContentEventRegionsIfNeeded(InvalidateContentEventRegionsReason) = 0;
    virtual void didFinishLoadingImageForElement(HTMLImageElement&) = 0;
    virtual void didFinishLoadingImageForSVGImage(SVGImageElement&) = 0;
    virtual void updateIsPlayingMedia() = 0;

    virtual bool webAPIStatisticsEnabled() const = 0;
    virtual void logScreenPropertyAccess(Document&, ScreenProperty) const = 0;
    virtual bool shouldApplyScreenFingerprintingProtections(Document&) const = 0;
    virtual bool isWithinResizeDebounceWindow() const = 0;
    virtual bool hasDocumentLoader() const = 0;
    virtual bool pageIsBeingDismissed() const = 0;
    virtual void prefetchDNSIfNeeded(const URL&) = 0;
    // Link-loader callers keep the default; anchors opt in to first-party preconnect.
    virtual void preconnect(ResourceRequest&&, StoredCredentialsPolicy, Function<void(const ResourceError&)>&&, bool shouldPreconnectAsFirstParty = false) = 0;
    virtual bool synthesizesAutoplayPauseEvents() const = 0;
    virtual bool requiresConsistentPrivacyQuirkForDomain(const URL&) const = 0;

    // --- SVG frame and page facts ---
    virtual RenderWidget* ownerRenderer() const = 0;
    virtual void setPageZoomFactor(float scale) = 0;
    virtual bool topDocumentHasDocumentClass(DocumentClass documentClass) const = 0;
    virtual bool isSVGImageDocument() const = 0;
    virtual bool shouldThrottleSVGAnimations() const = 0;

    // --- console ---
    virtual void addConsoleMessage(MessageSource, MessageLevel, const String&) = 0;

    // --- Document lifecycle, loader and page facts needed by dom/Document.cpp (P1) ---
    virtual bool isDescendantOfFrameOwnerContent(const HTMLFrameOwnerElement&) const = 0;
    virtual Document* openerDocument() const = 0;                   // the opener frame's document (local openers)
    virtual bool hasProvisionalDocumentLoader() const = 0;
    virtual bool isInFinishedLoadingOfEmptyDocument() const = 0;    // loader().documentLoader()
    virtual std::optional<MonotonicTime> documentLoadStartTime() const = 0; // loader().documentLoader()->timing().startTime()
    virtual void documentURLOrOriginDidChange() = 0;
    virtual void addPaintPendingMilestones(OptionSet<LayoutMilestone>) = 0; // LocalFrameView
    virtual bool scrollToFragment(const URL&) = 0;                  // LocalFrameView
    virtual String mainFrameURLFragment() const = 0;
    virtual bool userDidInteractWithPage() const = 0;
    virtual bool defersLoading() const = 0;
    virtual bool shouldDeferResizeEvents() const = 0;
    virtual bool shouldDeferScrollEvents() const = 0;
    virtual void updateStyleAfterChangeInEnvironment() = 0;
    virtual void eventTrackingRegionsChanged() = 0;                 // ScrollingCoordinator::frameViewEventTrackingRegionsChanged(view)
    virtual void didChangeEventHandlers() = 0;                      // DebugPageOverlays
    // Feature-specific page operations used by Document.
#if ENABLE(ORIENTATION_EVENTS)
    virtual IntDegrees orientation() const = 0;
#endif
#if PLATFORM(IOS_FAMILY) && ENABLE(DEVICE_ORIENTATION)
    virtual DeviceOrientationUpdateProvider* deviceOrientationUpdateProvider() const = 0;
#endif
#if ENABLE(FULLSCREEN_API)
    virtual Document* outermostFullscreenDocument() const = 0;
#endif
#if ENABLE(APP_HIGHLIGHTS)
    virtual HighlightVisibility appHighlightsVisibility() const = 0;
#endif
#if ENABLE(MEDIA_STREAM) && PLATFORM(IOS_FAMILY)
    virtual bool shouldUpdateCaptureAfterVisibilityChange() const = 0;
#endif
#if ENABLE(MEDIA_STREAM)
    virtual void checkDocumentForVoiceActivity(Document& document) = 0;
#endif

};

} // namespace WebCore
