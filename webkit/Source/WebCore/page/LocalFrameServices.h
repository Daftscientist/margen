// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <WebCore/DocumentHost.h>
#include <WebCore/StyleEnvironment.h>
#include <WebCore/DocumentUIClient.h>
#include <WebCore/DocumentInteraction.h>
#include <wtf/WeakHashSet.h>

namespace WebCore {
class LocalFrame;
class WeakPtrImplWithEventTargetData;
class LocalFrameServices final : public DocumentHost, public StyleEnvironment, public DocumentUIClient, public DocumentInteraction {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(LocalFrameServices);
public:
    bool locationChangePending() const final;
    Document* topDocument() const final;
    bool isProhibitedSelfReference(const URL&) const final;
    ContentSecurityPolicyModeForExtension contentSecurityPolicyModeForExtension() const final;
    std::optional<std::pair<uint16_t, uint16_t>> portsForUpgradingInsecureSchemeForTesting() const final;
    void didChangeCSPOriginsThatUpgradeInsecureNavigations(const HashSet<SecurityOriginData>&) final;
    bool shouldDisableCorsForRequestTo(const URL&) const final;
    std::optional<bool> lastNavigationWasAppInitiated(const Document&) const final;
    void sendPing(URL&&, const URL&) final;
    void changeLocationForAnchor(const URL&, const AtomString&, Event*, const ReferrerPolicy&, ShouldOpenExternalURLsPolicy, NewFrameOpenerPolicy, const AtomString&, Element&) final;
    void dispatchWillSendSubmitEvent(HTMLFormElement&, const AtomString&, Vector<std::pair<String, String>>&&) final;
    void cancelFormSubmission(WeakPtr<FormSubmission>&) final;
    bool prepareAndSubmitForm(HTMLFormElement&, HTMLFormControlElement*, const FormSubmissionAttributes&, Event*, bool processingUserGesture, FormSubmissionTrigger, WeakPtr<FormSubmission>&) final;
    RefPtr<StyleSheetContents> restoreParsedStyleSheet(CachedCSSStyleSheet&, const CSSParserContext&, CachePolicy) final;
    bool hasValidationMessageClient() const final;
    bool tabsToAllFormControls(const FocusEventData&) const final;
    bool useImageDocumentForSubframePDF() const final;
    explicit LocalFrameServices(LocalFrame& frame) : m_frame(frame) { }
    bool webAPIStatisticsEnabled() const final;
    void logScreenPropertyAccess(Document&, ScreenProperty) const final;
    bool shouldApplyScreenFingerprintingProtections(Document&) const final;
    bool isWithinResizeDebounceWindow() const final;
    bool hasDocumentLoader() const final;
    bool pageIsBeingDismissed() const final;
    void prefetchDNSIfNeeded(const URL&) final;
    void preconnect(ResourceRequest&&, StoredCredentialsPolicy, Function<void(const ResourceError&)>&&, bool shouldPreconnectAsFirstParty = false) final;
    bool synthesizesAutoplayPauseEvents() const final;
    bool requiresConsistentPrivacyQuirkForDomain(const URL&) const final;
    ~LocalFrameServices();
    void ref() const final;
    void deref() const final;
    const StyleEnvironment& styleEnvironment() const final;
    DocumentUIClient& uiClient() final;
    DocumentInteraction& interaction() final;
    LocalFrameViewBase* frameView() const final;
    RetainedFrameView retainFrameView() final;
    HostWindow* hostWindow() const final;
    Document* document() const final;
    LocalFrame* localFrame() const final;
    bool canDisplayURL(const Document&, const URL&) const final;
    void bindDocument(Document&) final;
    void unbindDocument(Document&) final;
    Vector<Ref<Document>> boundDocuments() const; // LocalFrame delivers the document lifecycle callbacks to these
    RenderWidget* ownerRenderer() const final;
    void setPageZoomFactor(float scale) final;
    bool topDocumentHasDocumentClass(DocumentClass documentClass) const final;
    bool isSVGImageDocument() const final;
    bool shouldThrottleSVGAnimations() const final;
    Ref<Document> createDocumentForMIMEType(DocumentKind, const String&, const Settings&, const URL&, std::optional<ScriptExecutionContextIdentifier>) final;
    void cancelScheduledScrolls() final;
    void scheduleScrollToFocusedElement(SelectionRevealMode) final;
    String filterLinkDecoration(const String& value, LinkDecorationFilteringTrigger trigger) const final;
    String readPasteboardMarkup(Pasteboard& pasteboard, WebContentReadingPolicy policy) final;
    DragImage createDragImageForElement(Ref<Element>&& element) final;
    DragImage createDragImageForImage(CachedImage&, float deviceScaleFactor) final;
    bool isAssociatedWithPage(const Page*) const final;
    RefPtr<ViewTransitionSnapshot> snapshotElementForViewTransition(RenderLayerModelObject&, const LayoutRect&, const LayoutSize&) final;
    bool isMainFrame() const final;
    bool isRootFrame() const final;
    std::optional<FrameIdentifier> frameID() const final;
    bool hasPage() const final;
    std::optional<PageIdentifier> pageID() const final;
    HTMLFrameOwnerElement* ownerElement() const final;
    Document* parentDocument() const final;
    Document* mainFrameDocument() const final;
    unsigned connectedSubframeCount() const final;
    void didFinishParsing() final;
    void checkCompleted() final;
    void checkLoadComplete() final;
    void completePageTransitionIfNeeded() final;
    void didReachLayoutMilestone(OptionSet<LayoutMilestone> arg0) final;
    OptionSet<LayoutMilestone> requestedLayoutMilestones() const final;
    void setDocumentVisualUpdatesAllowed(bool arg0) final;
    bool isLoadingMultipartContent(const Document&) const final;
    RefPtr<FragmentedSharedBuffer> mainResourceData(const Document&) const final;
    bool isInitialAboutBlank() const final;
    void stopNavigationForDocumentOpen(Document&) final;
    void didExplicitOpen() final;
    void willDispatchLoadEvent(Document&) final;
    void dispatchOnloadEvents() final;
    void didDispatchLoadEvent(Document&) final;
    void didFinishLoadEvent(Document&) final;
    String referrer() const final;
    String userAgent(const URL& arg0) const final;
    const ResourceResponse* currentDocumentResponse(const Document&) const final;
    const ResourceResponse* frameDocumentLoaderResponse() const final;
    BrowsingContext& mainFrameContext() const final;
    bool usesPerDocumentAutoplayBehavior() const final;
    String responseMIMEType() const final;
    CachePolicy subresourceCachePolicy(const URL& arg0) const final;
    bool shouldTreatURLAsSrcdocDocument(const URL& arg0) const final;
    bool mainFrameShouldSuppressTextInputFromEditing() const final;
    void setTitle(const StringWithDirection& arg0) final;
    void loadApplicationManifest() final;
    OptionSet<AdvancedPrivacyProtections> advancedPrivacyProtections() const final;
    DocumentLoadFacts committedLoadFacts(const Document&) const final;
    SandboxFlags sandboxFlagsFromSandboxAttributeNotCSP() const final;
    ReferrerPolicy effectiveReferrerPolicy() const final;
    ContentSecurityPolicyOverride overrideContentSecurityPolicy() const final;
    bool shouldForceUniversalAccessFromLocalURL(const URL&) const final;
    SecurityOrigin& topOrigin() const final;
    bool cookieEnabledSetting() const final;
    void remoteCookiesEnabled(const Document&, CompletionHandler<void(bool)>&&) const final;
    void clearCookieCacheForHost(const String&) final;
    std::optional<uint64_t> noiseInjectionHashSalt(const RegistrableDomain&) const final;
    std::optional<CrossOriginOpenerPolicy> mainFrameCrossOriginOpenerPolicy() const final;
    bool isMaskedURLScheme(StringView) const final;
    uint64_t browsingContextGroupID() const final;
    GraphicsClient* graphicsClient() const final;
    bool allowsContentJavaScriptFromMostRecentNavigation() const final;
    void broadcastFrameDocumentIsSandboxedOrigin(bool) final;
    bool isFullyActive(const Document&) const final;
    bool ancestorsAreSecureContexts(NOESCAPE const Function<bool(const Document&)>&) const final;
    Document* topLevelAncestorDocument() const final;
    void changeLocation(const URL& arg0, const AtomString& arg1, Event* arg2, const ReferrerPolicy& arg3, ShouldOpenExternalURLsPolicy arg4, std::optional<NewFrameOpenerPolicy> arg5, const AtomString& arg6) final;
    void scheduleRefreshIfNeeded(Document& arg0, const String& arg1, IsMetaRefresh arg2) final;
    void prefetch(const URL& arg0, const Vector<String>& arg1, std::optional<ReferrerPolicy> arg2, bool arg3) final;
    URL applyLinkDecorationFiltering(const URL& arg0, LinkDecorationFilteringTrigger arg1) const final;
    FloatBoxExtent unobscuredSafeAreaInsets() const final;
    FloatBoxExtent fullscreenInsets() const final;
    Seconds fullscreenAutoHideDuration() const final;
    String userStyleSheet() const final;
    bool isLinkVisited(SharedStringHash, const URL& baseURL, const AtomString& attribute) const final;
    void forEachAncestorDocument(NOESCAPE const Function<void(Document&)>&) const final;
    void forEachDocumentInPage(NOESCAPE const Function<void(Document&)>&) const final;
    void recordUserInteractionInAncestors(MonotonicTime) final;
    void setUserDidInteractWithPageExcludingForcedUserGestures(bool) final;
    void didSetVisibilityAdjustment() final;
    bool hasEverSetVisibilityAdjustment() const final;

    bool updateIntersectionObservations(IntersectionObserver&) final;
    PAL::SessionID sessionID() const final;
    bool usesEphemeralSession() const final;
    bool canUseCredentialStorage() const final;
    CookieJar* cookieJar() const final;
    void deleteCookie(const Document&, const URL&, const String&, CompletionHandler<void()>&&) const final;
    const URL& mainFrameURL() const final;
    bool isVisible() const final;
    VisibilityState visibilityState() const final;
    bool isEditablePage() const final;
    bool autofocusProcessed() const final;
    void setAutofocusProcessed() final;
    Function<void()> autofocusProcessedCallback() final;
    void setUserDidInteractWithPage(bool arg0) final;
    bool hasHadUserInteraction() const final;
    const ViewportArguments* overrideViewportArguments() const final;
    UserInterfaceLayoutDirection userInterfaceLayoutDirection() const final;
    std::optional<Seconds> customHTMLTokenizerTimeDelay() const final;
    Function<void()> suspendMemoryCacheClientCalls() final;
    void timelineControllerMaximumAnimationFrameRateDidChange(AnimationTimelinesController&) final;
    void animationDidFinishForElement(Element&) final;
    void scheduleRenderingUpdate(OptionSet<RenderingUpdateStep> arg0) final;
    void invalidateContentEventRegionsIfNeeded(InvalidateContentEventRegionsReason arg0) final;
    void didFinishLoadingImageForElement(HTMLImageElement& arg0) final;
    void didFinishLoadingImageForSVGImage(SVGImageElement& arg0) final;
    void updateIsPlayingMedia() final;
    void addConsoleMessage(MessageSource arg0, MessageLevel arg1, const String& arg2) final;
    bool isDescendantOfFrameOwnerContent(const HTMLFrameOwnerElement&) const final;
    Document* openerDocument() const final;
    bool hasProvisionalDocumentLoader() const final;
    bool isInFinishedLoadingOfEmptyDocument() const final;
    std::optional<MonotonicTime> documentLoadStartTime() const final;
    void documentURLOrOriginDidChange() final;
    void addPaintPendingMilestones(OptionSet<LayoutMilestone>) final;
    bool scrollToFragment(const URL&) final;
    String mainFrameURLFragment() const final;
    bool userDidInteractWithPage() const final;
    bool defersLoading() const final;
    bool shouldDeferResizeEvents() const final;
    bool shouldDeferScrollEvents() const final;
    void updateStyleAfterChangeInEnvironment() final;
    void eventTrackingRegionsChanged() final;
    void didChangeEventHandlers() final;
    bool useElevatedUserInterfaceLevel() const final;
    float pageZoomFactor() const final;
    float textZoomFactor() const final;
    float frameScaleFactor() const final;
    float deviceScaleFactor() const final;
    float initialScaleIgnoringContentSize() const final;
    bool useDarkAppearance() const final;
    bool ownerElementAncestorsUseDarkAppearance() const final;
    OptionSet<StyleColorOptions> styleColorOptions() const final;
    AtomString mediaType() const final;
    IntSize layoutSizeForMediaQueries() const final;
    Widget* screenQueryWidget() const final;
    std::optional<Widget*> localMainFrameScreenQueryWidget() const final;
    FloatSize screenSize() const final;
    FloatRect screenAvailableRect() const final;
    unsigned screenColorDepth() const final;
    int screenDepthPerComponent(Widget*) const final;
    bool screenIsMonochrome(Widget*) const final;
    bool screenSupportsExtendedColor(Widget*) const final;
    bool screenHasInvertedColors() const final;
    FloatRect visualViewportRect() const final;
    FloatRect layoutViewportRect() const final;
    double visualViewportScale() const final;
    std::optional<PointerCharacteristics> primaryPointingDevice() const final;
    OptionSet<PointerCharacteristics> allPointingDevices() const final;
    bool hoverSupportedByPrimaryPointingDevice() const final;
    bool hoverSupportedByAnyAvailablePointingDevice() const final;
    Headroom displayEDRHeadroom() const final;
    bool isPrinting() const final;
    FloatSize sizeForCSSSmallViewportUnits() const final;
    FloatSize sizeForCSSLargeViewportUnits() const final;
    FloatSize sizeForCSSDynamicViewportUnits() const final;
    FloatSize sizeForCSSDefaultViewportUnits() const final;
    const Pagination& viewPagination() const final;
    bool shouldBuildInteractionRegions() const final;
    std::optional<FramesPerSecond> displayNominalFramesPerSecond() const final;
    std::optional<FramesPerSecond> preferredRenderingUpdateFramesPerSecond() const final;
    std::optional<FramesPerSecond> preferredRenderingUpdateFramesPerSecond(OptionSet<PreferredRenderingUpdateOption>) const final;
    Seconds preferredRenderingUpdateInterval() const final;
    bool imageAnimationEnabled() const final;
    RefPtr<PopupMenu> createPopupMenu(PopupMenuClient& arg0) const final;
    RefPtr<SearchPopupMenu> createSearchPopupMenu(PopupMenuClient& arg0) const final;
    RefPtr<DataListSuggestionPicker> createDataListSuggestionPicker(DataListSuggestionsClient& arg0) final;
    RefPtr<ColorChooser> createColorChooser(ColorChooserClient& arg0, const Color& arg1) final;
    RefPtr<DateTimeChooser> createDateTimeChooser(DateTimeChooserClient& arg0) final;
    void runOpenPanel(FileChooser& arg0) final;
    void loadIconForFiles(const Vector<String>& arg0, FileIconLoader& arg1) final;
    void registerPopupOpeningObserver(PopupOpeningObserver& arg0) final;
    void unregisterPopupOpeningObserver(PopupOpeningObserver& arg0) final;
    bool canShowDataListSuggestionLabels() const final;
    Function<void(HTMLInputElement&)> autoFillButtonClickCallback() final;
    void didProgrammaticallyClearTextFormControl(const HTMLTextFormControlElement& arg0) final;
    void inputElementDidResignStrongPasswordAppearance(HTMLInputElement& arg0) final;
    void performSwitchHapticFeedback() final;
    bool showDataDetectorsUIForElement(const Element& arg0, const Event& arg1) final;
    void showValidationMessage(const Element& arg0, const String& arg1) final;
    void hideValidationMessage(const Element& arg0) final;
    bool isValidationMessageVisible(const Element& arg0) const final;
    void scheduleValidationMessageUpdate(ValidatedFormListedElement& arg0, HTMLElement& arg1) final;
    void focusedElementChanged(Element* arg0, const FocusOptions& arg1, BroadcastFocusedElement arg2) final;
    void elementDidFocus(Element& arg0, const FocusOptions& arg1) final;
    void elementDidRefocus(Element& arg0, const FocusOptions& arg1) final;
    void elementDidBlur(Element& arg0) final;
    void focusedSelectElementDidChangeOptions(const HTMLSelectElement& arg0) final;
    void focusedElementDidChangeReadOnly(Element& arg0) final;
    void focusedElementDidChangeInputMode(Element& arg0, InputMode arg1) final;
    bool shouldNotifyOnFormChanges() final;
    void didAssociateFormControls(const Vector<Ref<Element>>& arg0) final;
    void didReceiveDocType() final;
    void dispatchViewportPropertiesDidChange(const ViewportArguments& arg0) const final;
    void dispatchDisabledAdaptationsDidChange(const OptionSet<DisabledAdaptations>& arg0) const final;
    void themeColorChanged() const final;
    void wheelEventHandlersChanged(bool arg0) final;
    void didInvalidateDocumentMarkerRects() final;
    void imageOrMediaDocumentSizeChanged(const IntSize& arg0) final;
    bool dispatchPointerEventIfNeeded(Element&, const MouseEvent&, const PlatformMouseEvent&, bool& didNotSwallowEvent) final;
    Element* focusedFrameOwnerElement() const final;
#if ENABLE(CONTEXT_MENUS)
    void handleContextMenuEvent(Event&) final;
#endif
    bool isPageActive() const final;
    bool isPageFocused() const final;
    bool setFocusedElement(Element* arg0, const FocusOptions& arg1, BroadcastFocusedElement arg2) final;
    bool advanceFocus(FocusDirection arg0, KeyboardEvent* arg1, bool arg2) final;
    bool tabsToLinks(KeyboardEvent* arg0) const final;
    bool tabsToLinks(const FocusEventData& arg0) const final;
    bool tabsToAllFormControls(KeyboardEvent* arg0) const final;
    void setCapturingMouseEventsElement(RefPtr<Element>&& arg0) final;
    DoublePoint lastKnownMousePosition() const final;
    DoublePoint lastKnownMouseGlobalPosition() const final;
    bool mousePressed() const final;
    bool isHandlingWheelEvent() const final;
    void scheduleHoverStateUpdate() final;
    void scheduleCursorUpdate() final;
    void dispatchFakeMouseMoveEventSoonInQuad(const FloatQuad& arg0) final;
    void nodeWillBeRemoved(Node& arg0) final;
    RenderBox* autoscrollRenderer() const final;
    bool autoscrollInProgress() const final;
    void updateAutoscrollRenderer() final;
    void stopAutoscrollTimer(bool arg0) final;
    void startPanScrolling(RenderElement& arg0) final;
    void setMouseDownMayStartAutoscroll() final;
    void resizeLayerDestroyed() final;
    void defaultKeyboardEventHandler(KeyboardEvent& arg0) final;
    void defaultTextInputEventHandler(TextEvent& arg0) final;
    void defaultWheelEventHandler(Node* arg0, WheelEvent& arg1) final;
    bool accessibilityPreventsEventPropagation(KeyboardEvent& arg0) final;
    bool needsKeyboardEventDisambiguationQuirks() const final;
    OptionSet<PlatformEventModifier> accessKeyModifiers() const final;
    ExceptionOr<void> setPointerCapture(Element& arg0, PointerID arg1) final;
    ExceptionOr<void> releasePointerCapture(Element& arg0, PointerID arg1) final;
    bool hasPointerCapture(Element& arg0, PointerID arg1) final;
    void elementWasRemoved(Element& arg0) final;
    bool scrollRectToVisible(const LayoutRect& arg0, const RenderObject& arg1, bool arg2, const ScrollRectToVisibleOptions& arg3) final;
#if ENABLE(ORIENTATION_EVENTS)
    IntDegrees orientation() const final;
#endif
#if PLATFORM(IOS_FAMILY) && ENABLE(DEVICE_ORIENTATION)
    DeviceOrientationUpdateProvider* deviceOrientationUpdateProvider() const final;
#endif
#if ENABLE(FULLSCREEN_API)
    Document* outermostFullscreenDocument() const final;
#endif
#if ENABLE(APP_HIGHLIGHTS)
    HighlightVisibility appHighlightsVisibility() const final;
#endif
#if ENABLE(MEDIA_STREAM) && PLATFORM(IOS_FAMILY)
    bool shouldUpdateCaptureAfterVisibilityChange() const final;
#endif
#if ENABLE(MEDIA_STREAM)
    void checkDocumentForVoiceActivity(Document& document) final;
#endif

private:
    LocalFrame& m_frame;
    WeakHashSet<Document, WeakPtrImplWithEventTargetData> m_boundDocuments;
};
}
