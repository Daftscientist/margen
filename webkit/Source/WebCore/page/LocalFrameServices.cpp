// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "LocalFrameServices.h"

#include "AnchorPrivateClickMeasurement.h"
#include "CookieJar.h"
#include "CrossOriginOpenerPolicy.h"
#include "DocumentLoadFacts.h"
#include "SubresourceLoader.h"

#include "CSSParserContext.h"
#include "AXNotificationSink.h"
#include "CSSFontSelector.h"
#include "CachedCSSStyleSheet.h"
#include "CachedImage.h"
#include "Chrome.h"
#include "ChromeClient.h"
#include "ColorChooser.h"
#include "CommonAtomStrings.h"
#include "ContainerNodeInlines.h"
#include "ContextMenuController.h"
#include "CookieJar.h"
#include "DataListSuggestionPicker.h"
#include "DateTimeChooser.h"
#include "DebugPageOverlays.h"
#include "DeprecatedGlobalSettings.h"
#include "Document.h"
#include "DocumentLoader.h"
#include "DragController.h"
#include "DocumentPage.h"
#include "DocumentSecurityOrigin.h"
#include "DocumentView.h"
#include "EventHandler.h"
#include "EventNames.h"
#include "FileChooser.h"
#include "FileIconLoader.h"
#include "FocusController.h"
#include "FocusControllerTypes.h"
#include "FormState.h"
#include "FormSubmission.h"
#include "FrameInlines.h"
#include "FrameLoader.h"
#include "FrameLoaderStateMachine.h"
#include "FrameSnapshotting.h"
#include "FrameTree.h"
#include "HTMLAnchorElement.h"
#include "HTMLDocument.h"
#include "HTMLFormElement.h"
#include "HTMLFrameOwnerElement.h"
#include "HTMLImageElement.h"
#include "HTMLLinkElement.h"
#include "HTMLStyleElement.h"
#include "ImageLoader.h"
#include "FontFaceSet.h"
#include "HTMLNames.h"
#include "HostWindow.h"
#include "Image.h"
#include "ImageBuffer.h"
#include "ImageDocument.h"
#include "IntersectionObserver.h"
#include "LoaderStrategy.h"
#include "LocalDOMWindow.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "LocalFrameLoaderClient.h"
#include "LocalFrameView.h"
#include "LocalFrameViewBase.h"
#include "LocalFrameViewInlines.h"
#include "Logging.h"
#include "MIMETypeRegistry.h"
#include "MouseEvent.h"
#include "NavigationScheduler.h"
#include "OriginAccessPatterns.h"
#include "Page.h"
#include "Pasteboard.h"
#include "PingLoader.h"
#include "ContentSecurityPolicy.h"
#include "PlatformMouseEvent.h"
#include "PlatformScreen.h"
#include "PlatformStrategies.h"
#include "PointerCaptureController.h"
#include "PointerEvent.h"
#include "PolicyChecker.h"
#include "PopupMenu.h"
#include "PrivateClickMeasurement.h"
#include "RenderLayer.h"
#include "RenderLayerInlines.h"
#include "RenderLayerModelObject.h"
#include "RenderView.h"
#include "ResourceError.h"
#include "ResourceLoadObserver.h"
#include "ResourceResponse.h"
#include "SVGDocument.h"
#include "SVGDocumentExtensions.h"
#include "RenderViewOf.h"
#include "SVGImageElement.h"
#include "Screen.h"
#include "ScrollRectToVisibleOptions.h"
#include "ScrollingCoordinator.h"
#include "SearchPopupMenu.h"
#include "SecurityOrigin.h"
#include "Settings.h"
#include "SpaceSplitString.h"
#include "StyleColorOptions.h"
#include "StyleSheetContents.h"
#include "TextDocument.h"
#include "ValidatedFormListedElement.h"
#include "ValidationMessageClient.h"
#include "ViewTransitionSnapshot.h"
#include "ViewportArguments.h"
#include "VisitedLinkStore.h"
#include "WebContentReader.h"

#if ENABLE(MEDIA_STREAM)
#include "UserMediaController.h"
#endif
#if ENABLE(MEDIA_STREAM) && PLATFORM(IOS_FAMILY)
#include "MediaSessionManagerInterface.h"
#endif

namespace WebCore {


Frame* HTMLFrameOwnerElement::contentFrame() const { return static_cast<Frame*>(m_contentFrame.get()); }
HTMLFrameOwnerElement* Frame::ownerElementForContext() const { return ownerElement(); }



bool LocalFrameServices::locationChangePending() const { return m_frame.navigationScheduler().locationChangePending(); }
Document* LocalFrameServices::topDocument() const { return m_frame.tree().top().contentDocument(); }
bool LocalFrameServices::isProhibitedSelfReference(const URL& url) const
{
    bool found = false;
    for (RefPtr<Frame> frame = &m_frame; frame; frame = frame->tree().parent()) {
        RefPtr local = dynamicDowncast<LocalFrame>(frame);
        if (!local)
            continue;
        if (equalIgnoringFragmentIdentifier(local->document()->creationURL(), url)) {
            if (found)
                return true;
            found = true;
        }
    }
    return false;
}
ContentSecurityPolicyModeForExtension LocalFrameServices::contentSecurityPolicyModeForExtension() const
{
    auto* page = m_frame.page();
    return page ? page->contentSecurityPolicyModeForExtension() : ContentSecurityPolicyModeForExtension::None;
}

std::optional<std::pair<uint16_t, uint16_t>> LocalFrameServices::portsForUpgradingInsecureSchemeForTesting() const
{
    auto* page = m_frame.page();
    return page ? page->portsForUpgradingInsecureSchemeForTesting() : std::nullopt;
}

void LocalFrameServices::didChangeCSPOriginsThatUpgradeInsecureNavigations(const HashSet<SecurityOriginData>& origins)
{
    m_frame.loader().client().dispatchDidChangeCSPOriginsThatUpgradeInsecureNavigations(origins);
}

bool LocalFrameServices::shouldDisableCorsForRequestTo(const URL& url) const
{
    RefPtr page = m_frame.page();
    return page && page->shouldDisableCorsForRequestTo(url);
}

std::optional<bool> LocalFrameServices::lastNavigationWasAppInitiated(const Document& document) const
{
    if (RefPtr loader = document.loader())
        return loader->lastNavigationWasAppInitiated();
    return std::nullopt;
}

void LocalFrameServices::sendPing(URL&& ping, const URL& destination) { PingLoader::sendPing(m_frame, WTF::move(ping), destination); }
void LocalFrameServices::changeLocationForAnchor(const URL& url, const AtomString& target, Event* event, const ReferrerPolicy& policy, ShouldOpenExternalURLsPolicy external, NewFrameOpenerPolicy opener, const AtomString& download, Element& source)
{
    // HTMLAnchorElement::handleClick parsed the measurement just before this call; the parsing moved here with it.
    std::optional<PrivateClickMeasurement> pcm;
    if (RefPtr anchor = dynamicDowncast<HTMLAnchorElement>(source))
        pcm = privateClickMeasurementForAnchor(*anchor, url);
    // A matching triggering event needs to happen before an attribution report can be sent.
    // Thus, URLs should be empty for now.
    ASSERT(!pcm || (pcm->attributionReportClickSourceURL().isNull() && pcm->attributionReportClickDestinationURL().isNull()));
    m_frame.loader().changeLocation(url, target, event, policy, external, opener, download, WTF::move(pcm), NavigationHistoryBehavior::Auto, &source);
}
void LocalFrameServices::dispatchWillSendSubmitEvent(HTMLFormElement& form, const AtomString& target, Vector<std::pair<String, String>>&& values)
{
    RefPtr targetFrame = m_frame.loader().findFrameForNavigation(target, &form.document());
    if (!targetFrame)
        targetFrame = &m_frame;
    auto state = FormState::create(form, WTF::move(values), form.document(), NotSubmittedByJavaScript);
    if (RefPtr local = dynamicDowncast<LocalFrame>(targetFrame))
        local->loader().client().dispatchWillSendSubmitEvent(WTF::move(state));
}
void LocalFrameServices::cancelFormSubmission(WeakPtr<FormSubmission>& submission)
{
    if (auto planned = std::exchange(submission, nullptr))
        planned->cancel();
}
bool LocalFrameServices::prepareAndSubmitForm(HTMLFormElement& form, HTMLFormControlElement* submitter, const FormSubmissionAttributes& attributes, Event* event, bool processingUserGesture, FormSubmissionTrigger trigger, WeakPtr<FormSubmission>& planned)
{
    auto submission = FormSubmission::create(form, submitter, attributes, event, processingUserGesture ? LockHistory::No : LockHistory::Yes, trigger);
    if (!submission || !form.isConnected())
        return false;
    bool noopener = false, noreferrer = false, opener = false;
    for (auto token : StringView(form.getAttribute(HTMLNames::relAttr)).split(' ')) {
        if (equalLettersIgnoringASCIICase(token, "noopener"_s))
            noopener = true;
        else if (equalLettersIgnoringASCIICase(token, "noreferrer"_s))
            noreferrer = true;
        else if (equalLettersIgnoringASCIICase(token, "opener"_s))
            opener = true;
    }
    if (noopener || noreferrer || (!opener && isBlankTargetFrameName(submission->target()) && !submission->requestURL().protocolIsJavaScript()))
        submission->setNewFrameOpenerPolicy(NewFrameOpenerPolicy::Suppress);
    if (noreferrer)
        submission->setReferrerPolicy(ReferrerPolicy::NoReferrer);
    planned = submission;
    if (submission->method() != FormSubmission::Method::Dialog)
        m_frame.loader().submitForm(submission.releaseNonNull());
    return true;
}
RefPtr<StyleSheetContents> LocalFrameServices::restoreParsedStyleSheet(CachedCSSStyleSheet& sheet, const CSSParserContext& context, CachePolicy policy)
{
    return sheet.restoreParsedStyleSheet(context, policy);
}

bool LocalFrameServices::hasValidationMessageClient() const { return m_frame.page() && m_frame.page()->validationMessageClient(); }
bool LocalFrameServices::tabsToAllFormControls(const FocusEventData& data) const { return m_frame.eventHandler().tabsToAllFormControls(data); }

void LocalFrameServices::ref() const { m_frame.ref(); }
void LocalFrameServices::deref() const { m_frame.deref(); }
const StyleEnvironment& LocalFrameServices::styleEnvironment() const
{
    return *this;
}

DocumentUIClient& LocalFrameServices::uiClient()
{
    return *this;
}

DocumentInteraction& LocalFrameServices::interaction()
{
    return *this;
}

LocalFrameViewBase* LocalFrameServices::frameView() const
{
    return m_frame.view();
}

DocumentHost::RetainedFrameView LocalFrameServices::retainFrameView()
{
    RefPtr view = m_frame.view();
    if (!view)
        return { };
    auto* raw = view.leakRef();
    return { raw, [](LocalFrameViewBase* retained) { adoptRef(*retained); } };
}

HostWindow* LocalFrameServices::hostWindow() const
{
    RefPtr view = m_frame.view();
    return view ? view->hostWindow() : nullptr;
}

Document* LocalFrameServices::document() const
{
    return m_frame.document();
}

LocalFrame* LocalFrameServices::localFrame() const
{
    return &m_frame;
}

bool LocalFrameServices::canDisplayURL(const Document& document, const URL& url) const
{
    return protect(document.securityOrigin())->canDisplay(url, OriginAccessPatternsForWebProcess::singleton());
}
bool LocalFrameServices::useImageDocumentForSubframePDF() const
{
    return m_frame.settings().useImageDocumentForSubframePDF();
}

Ref<Document> LocalFrameServices::createDocumentForMIMEType(DocumentKind kind, const String& contentType, const Settings& settings, const URL& url, std::optional<ScriptExecutionContextIdentifier> documentIdentifier)
{
    auto* frame = &m_frame;
    switch (kind) {
    case DocumentKind::HTML:
        return HTMLDocument::create(HTMLDocument::HostConstruction { }, &frame->services(), settings, url, documentIdentifier);
    case DocumentKind::XHTML:
        return XMLDocument::createXHTML(XMLDocument::HostConstruction { }, &frame->services(), settings, url);
    case DocumentKind::Text:
        return TextDocument::create(TextDocument::HostConstruction { }, &frame->services(), settings, url, documentIdentifier);
    case DocumentKind::Image:
        return ImageDocument::create(frame->services(), frame->settings(), url);
#if ENABLE(PDFJS)
    case DocumentKind::PDFJS:
        return PDFJSDocument::create(*frame, url);
#endif
#if ENABLE(VIDEO)
    case DocumentKind::Media:
        return MediaDocument::create(frame, settings, url);
#endif
#if ENABLE(MODEL_ELEMENT)
    case DocumentKind::Model:
        return ModelDocument::create(frame, settings, url);
#endif
    case DocumentKind::SVG:
        return SVGDocument::create(SVGDocument::HostConstruction { }, &frame->services(), settings, url);
    case DocumentKind::XML: {
        auto document = XMLDocument::create(XMLDocument::HostConstruction { }, &frame->services(), settings, url);
        document->overrideMIMEType(contentType);
        return document;
    }
    default:
        RELEASE_ASSERT_NOT_REACHED();
    }
}

void LocalFrameServices::cancelScheduledScrolls()
{
    if (RefPtr view = m_frame.view())
        view->cancelScheduledScrolls();
}

void LocalFrameServices::scheduleScrollToFocusedElement(SelectionRevealMode mode)
{
    if (RefPtr view = m_frame.view())
        view->scheduleScrollToFocusedElement(mode);
}


String LocalFrameServices::filterLinkDecoration(const String& value, LinkDecorationFilteringTrigger trigger) const
{
    RefPtr page = m_frame.page();
    return page ? page->applyLinkDecorationFiltering(value, trigger) : value;
}

String LocalFrameServices::readPasteboardMarkup(Pasteboard& pasteboard, WebContentReadingPolicy policy)
{
    WebContentMarkupReader reader { m_frame };
    pasteboard.read(reader, policy);
    return reader.takeMarkup();
}

DragImage LocalFrameServices::createDragImageForElement(Ref<Element>&& element)
{
    return DragImage { createDragImageForNode(m_frame, WTF::move(element)) };
}

DragImage LocalFrameServices::createDragImageForImage(CachedImage& image, float deviceScaleFactor)
{
    return DragImage { createDragImageFromImage(protect(image.image()).get(), ImageOrientation::Orientation::None, hostWindow(), deviceScaleFactor) };
}

// A snapshot for a view transition, in an image buffer.
class ImageBufferSnapshot final : public ViewTransitionSnapshot {
public:
    explicit ImageBufferSnapshot(Ref<ImageBuffer>&& buffer) : m_buffer(WTF::move(buffer)) { }
    ImageBuffer& imageBuffer() const final { return m_buffer.get(); }
    void flushDrawing() final { protect(m_buffer)->flushDrawingContextAsync(); }

private:
    const Ref<ImageBuffer> m_buffer;
};

RefPtr<ViewTransitionSnapshot> LocalFrameServices::snapshotElementForViewTransition(RenderLayerModelObject& renderer, const LayoutRect& snapshotRect, const LayoutSize& subpixelOffset)
{
    Ref protectedFrame = m_frame;
    auto& frame = m_frame;
    ASSERT(renderer.hasLayer());
    CheckedRef layerRenderer = renderer;

    IntRect paintRect = enclosingIntRect(snapshotRect);

    if (layerRenderer->isDocumentElementRenderer()) {
        CheckedRef view = layerRenderer->view();
        layerRenderer = view.get();

        auto scrollPosition = protect(view->frameView())->scrollPosition();
        paintRect.moveBy(scrollPosition);
    }

    ASSERT(frame.page());
    float scaleFactor = frame.page()->deviceScaleFactor();

    ASSERT(frame.document());
    RefPtr frameView = frame.document()->view();
    if (!frameView)
        return nullptr;

    auto hostWindow = frameView->root() ? protect(frameView->root())->hostWindow() : nullptr;
    auto colorSpace = screenColorSpace(frameView);
#if PLATFORM(IOS_FAMILY)
    colorSpace = DestinationColorSpace::SRGB(); // FIXME: We should use the screen colorspace on iOS too, but that has blending issues: webkit.org/b/318764.
#endif

    auto buffer = ImageBuffer::create(paintRect.size(), RenderingMode::Accelerated, RenderingPurpose::Snapshot, scaleFactor, colorSpace, PixelFormat::BGRA8, hostWindow);
    if (!buffer)
        return nullptr;

    buffer->context().translate(-paintRect.location());

    auto oldPaintBehavior = frameView->paintBehavior();
    frameView->setPaintBehavior(oldPaintBehavior | PaintBehavior::FlattenCompositingLayers | PaintBehavior::Snapshotting);

    auto paintFlags = RenderLayer::paintLayerPaintingCompositingAllPhasesFlags();
    paintFlags.add(RenderLayer::PaintLayerFlag::TemporaryClipRects);
    paintFlags.add(RenderLayer::PaintLayerFlag::AppliedTransform);
    paintFlags.add(RenderLayer::PaintLayerFlag::PaintingSkipDescendantViewTransition);
    layerRenderer->layer()->paint(buffer->context(), paintRect, subpixelOffset, frameView->paintBehavior(), nullptr, paintFlags);

    frameView->setPaintBehavior(oldPaintBehavior);
    return adoptRef(*new ImageBufferSnapshot(buffer.releaseNonNull()));
}


LocalFrameServices::~LocalFrameServices() = default;

void LocalFrameServices::bindDocument(Document& document)
{
    m_boundDocuments.add(document);
}

void LocalFrameServices::unbindDocument(Document& document)
{
    m_boundDocuments.remove(document);
}

Vector<Ref<Document>> LocalFrameServices::boundDocuments() const
{
    return copyToVectorOf<Ref<Document>>(m_boundDocuments);
}

bool LocalFrameServices::isAssociatedWithPage(const Page* page) const
{
    return m_frame.page() == page;
}

bool LocalFrameServices::isDescendantOfFrameOwnerContent(const HTMLFrameOwnerElement& owner) const
{
    return m_frame.tree().isDescendantOf(owner.contentFrame());
}

Document* LocalFrameServices::openerDocument() const
{
    if (auto* opener = dynamicDowncast<LocalFrame>(m_frame.opener()))
        return opener->document();
    return nullptr;
}

bool LocalFrameServices::hasProvisionalDocumentLoader() const
{
    return !!m_frame.loader().provisionalDocumentLoader();
}

bool LocalFrameServices::isInFinishedLoadingOfEmptyDocument() const
{
    RefPtr loader = m_frame.loader().documentLoader();
    return loader && loader->isInFinishedLoadingOfEmptyDocument();
}

std::optional<MonotonicTime> LocalFrameServices::documentLoadStartTime() const
{
    RefPtr loader = m_frame.loader().documentLoader();
    if (!loader)
        return std::nullopt;
    return loader->timing().startTime();
}

void LocalFrameServices::documentURLOrOriginDidChange()
{
    m_frame.documentURLOrOriginDidChange();
}

void LocalFrameServices::addPaintPendingMilestones(OptionSet<LayoutMilestone> milestones)
{
    if (RefPtr view = m_frame.view())
        view->addPaintPendingMilestones(milestones);
}

bool LocalFrameServices::scrollToFragment(const URL& url)
{
    RefPtr view = m_frame.view();
    return view && view->scrollToFragment(url);
}

String LocalFrameServices::mainFrameURLFragment() const
{
    RefPtr page = m_frame.page();
    return page->mainFrameURLFragment();
}

bool LocalFrameServices::userDidInteractWithPage() const
{
    RefPtr page = m_frame.page();
    return page->userDidInteractWithPage();
}

bool LocalFrameServices::defersLoading() const
{
    RefPtr page = m_frame.page();
    return page->defersLoading();
}

bool LocalFrameServices::shouldDeferResizeEvents() const
{
    RefPtr page = m_frame.page();
    return page->shouldDeferResizeEvents();
}

bool LocalFrameServices::shouldDeferScrollEvents() const
{
    RefPtr page = m_frame.page();
    return page->shouldDeferScrollEvents();
}

void LocalFrameServices::updateStyleAfterChangeInEnvironment()
{
    RefPtr page = m_frame.page();
    page->updateStyleAfterChangeInEnvironment();
}

void LocalFrameServices::eventTrackingRegionsChanged()
{
    RefPtr page = m_frame.page();
    if (RefPtr view = m_frame.view()) {
        if (RefPtr scrollingCoordinator = page->scrollingCoordinator())
            scrollingCoordinator->frameViewEventTrackingRegionsChanged(*view);
    }
}

void LocalFrameServices::didChangeEventHandlers()
{
    DebugPageOverlays::didChangeEventHandlers(m_frame);
}

bool LocalFrameServices::useElevatedUserInterfaceLevel() const
{
    RefPtr page = m_frame.page();
    return page->useElevatedUserInterfaceLevel();
}

bool LocalFrameServices::isMainFrame() const
{
    return m_frame.isMainFrame();
}

bool LocalFrameServices::isRootFrame() const
{
    return m_frame.isRootFrame();
}

std::optional<FrameIdentifier> LocalFrameServices::frameID() const
{
    return m_frame.frameID();
}

bool LocalFrameServices::hasPage() const
{
    return !!m_frame.page();
}

std::optional<PageIdentifier> LocalFrameServices::pageID() const
{
    RefPtr page = m_frame.page();
    return page ? std::optional { page->identifier() } : std::nullopt;
}

HTMLFrameOwnerElement* LocalFrameServices::ownerElement() const
{
    return m_frame.ownerElement();
}

Document* LocalFrameServices::parentDocument() const
{
    if (auto* parent = dynamicDowncast<LocalFrame>(m_frame.tree().parent())) return parent->document(); return nullptr;
}


Document* LocalFrameServices::mainFrameDocument() const
{
    RefPtr page = m_frame.page();
    RefPtr main = page ? page->localMainFrame() : nullptr;
    return main ? main->document() : nullptr;
}


unsigned LocalFrameServices::connectedSubframeCount() const
{
    return m_frame.document() ? m_frame.document()->connectedSubframeCount() : 0;
}



void LocalFrameServices::didFinishParsing()
{
    m_frame.loader().finishedParsing();
}

void LocalFrameServices::checkCompleted()
{
    m_frame.loader().checkCompleted();
}

void LocalFrameServices::checkLoadComplete()
{
    m_frame.loader().checkLoadComplete();
}



void LocalFrameServices::completePageTransitionIfNeeded()
{
    m_frame.loader().completePageTransitionIfNeeded();
}

void LocalFrameServices::didReachLayoutMilestone(OptionSet<LayoutMilestone> arg0)
{
    m_frame.loader().didReachLayoutMilestone(arg0);
}

OptionSet<LayoutMilestone> LocalFrameServices::requestedLayoutMilestones() const
{
    RefPtr page = m_frame.page();
    return page->requestedLayoutMilestones();
}

void LocalFrameServices::setDocumentVisualUpdatesAllowed(bool arg0)
{
    m_frame.loader().setDocumentVisualUpdatesAllowed(arg0);
}



bool LocalFrameServices::isLoadingMultipartContent(const Document& document) const
{
    auto* loader = m_frame.document() == &document ? m_frame.loader().documentLoader() : nullptr;
    return loader && loader->isLoadingMultipartContent();
}

RefPtr<FragmentedSharedBuffer> LocalFrameServices::mainResourceData(const Document& document) const
{
    auto* loader = m_frame.document() == &document ? m_frame.loader().documentLoader() : nullptr;
    return loader ? loader->mainResourceData() : nullptr;
}





void LocalFrameServices::stopNavigationForDocumentOpen(Document& document)
{
    Ref frameLoader = m_frame.loader();
    bool isNavigating = frameLoader->policyChecker().delegateIsDecidingNavigationPolicy() || frameLoader->state() == FrameState::Provisional || m_frame.navigationScheduler().hasQueuedNavigation();
    if (frameLoader->policyChecker().delegateIsDecidingNavigationPolicy())
        frameLoader->policyChecker().stopCheck();
    // Null-checking the document's frame again as `policyChecker().stopCheck()` may have cleared it.
    if (RefPtr frame = document.frame(); isNavigating && frame)
        frame->loader().stopAllLoaders();
}

void LocalFrameServices::didExplicitOpen()
{
    Ref frameLoader = m_frame.loader();
    frameLoader->advanceStatePastInitialEmptyDocument();
    frameLoader->didExplicitOpen();
}

void LocalFrameServices::willDispatchLoadEvent(Document& document)
{
    // FIXME: We kick off the icon loader when the Document is done parsing.
    // There are earlier opportunities we could start it:
    //  -When the <head> finishes parsing
    //  -When any new HTMLLinkElement is inserted into the document
    // But those add a dynamic component to the favicon that has UI
    // ramifications, and we need to decide what is the Right Thing To Do(tm)
#if ENABLE(XSLT)
    // Apply XSL transforms before load events so that event handlers can access the transformed DOM tree.
    document.applyPendingXSLTransformsNowIfScheduled();
#endif

    if (RefPtr documentLoader = document.loader())
        documentLoader->startIconLoading();

    // FIXME: We shouldn't be dispatching pending events globally on all Documents here.
    // For now, only do this when there is a Frame, otherwise this could cause JS reentrancy
    // below SVG font parsing, for example. <https://webkit.org/b/136269>
    if (RefPtr currentPage = document.page()) {
        ImageLoader::dispatchPendingLoadEvents(currentPage.get());
        HTMLLinkElement::dispatchPendingLoadEvents(currentPage.get());
        HTMLStyleElement::dispatchPendingLoadEvents(currentPage.get());
    }

    if (CheckedPtr svgExtensions = document.svgExtensionsIfExists())
        svgExtensions->dispatchLoadEventToOutermostSVGElements();
}

void LocalFrameServices::dispatchOnloadEvents()
{
    m_frame.loader().dispatchOnloadEvents();
}

void LocalFrameServices::didDispatchLoadEvent(Document& document)
{
    m_frame.loader().checkCallImplicitClose();

    // We used to force a synchronous display and flush here. This really isn't
    // necessary and can in fact be actively harmful if pages are loading at a rate of > 60fps
    // (if your platform is syncing flushes and limiting them to 60fps).
    RefPtr ownerElement = document.ownerElement();
    if (!ownerElement || (ownerElement->renderer() && !ownerElement->renderer()->needsLayout())) {
        document.updateStyleIfNeeded();

        // Always do a layout after loading if needed.
        RefPtr view = document.view();
        if (view && renderViewOf(document) && (!renderViewOf(document)->firstChild() || renderViewOf(document)->needsLayout())) {
            view->layoutContext().layout();
            view->layoutContext().updateCompositingLayersAfterLayoutIfNeeded();
        }
    }
}

void LocalFrameServices::didFinishLoadEvent(Document& document)
{
    if (RefPtr fontSelector = document.fontSelectorIfExists()) {
        if (RefPtr fontFaceSet = downcast<CSSFontSelector>(*fontSelector).fontFaceSetIfExists())
            fontFaceSet->documentDidFinishLoading();
    }

#if PLATFORM(COCOA) || PLATFORM(WIN) || PLATFORM(GTK)
    if (document.hasLivingRenderTree() && AXNotificationSink::accessibilityEnabled()) {
        // The AX cache may have been cleared at this point, but we need to make sure it contains an
        // AX object to send the notification to. getOrCreate will make sure that an valid AX object
        // exists in the cache (we ignore the return value because we don't need it here). This is
        // only safe to call when a layout is not in progress, so it can not be used in postNotification.
        //
        // This notification is now called AXNewDocumentLoadComplete because there are other handlers that will
        // catch new AND page history loads, and that uses AXLoadComplete

        // ensureAXSink() is null only when no accessibility layer is composed; the AXObjectCache it replaced never was.
        if (CheckedPtr sink = document.ensureAXSink()) {
            if (document.isTopDocument())
                sink->onTopDocumentLoaded(*renderViewOf(document));
            else
                sink->onNonTopDocumentLoaded(*renderViewOf(document));
        }
    }
#endif

    if (CheckedPtr svgExtensions = document.svgExtensionsIfExists())
        svgExtensions->startAnimations();
}

bool LocalFrameServices::isInitialAboutBlank() const
{
    return m_frame.loader().stateMachine().isDisplayingInitialEmptyDocument();
}

String LocalFrameServices::referrer() const
{
    return m_frame.loader().referrer();
}

String LocalFrameServices::userAgent(const URL& arg0) const
{
    return m_frame.loader().userAgent(arg0);
}

const ResourceResponse* LocalFrameServices::currentDocumentResponse(const Document& document) const
{
    auto* loader = m_frame.document() == &document ? m_frame.loader().documentLoader() : nullptr;
    return loader ? &loader->response() : nullptr;
}

const ResourceResponse* LocalFrameServices::frameDocumentLoaderResponse() const
{
    RefPtr loader = m_frame.loader().documentLoader();
    return loader ? &loader->response() : nullptr;
}


BrowsingContext& LocalFrameServices::mainFrameContext() const
{
    return m_frame.mainFrame();
}

bool LocalFrameServices::usesPerDocumentAutoplayBehavior() const
{
#if PLATFORM(MAC)
    RefPtr loader = m_frame.loader().documentLoader();
    return loader && loader->allowedAutoplayQuirks().contains(AutoplayQuirk::PerDocumentAutoplayBehavior);
#else
    return false;
#endif
}


String LocalFrameServices::responseMIMEType() const
{
    auto* loader = m_frame.loader().activeDocumentLoader();
    return loader ? loader->response().mimeType() : String { };
}


CachePolicy LocalFrameServices::subresourceCachePolicy(const URL& arg0) const
{
    return m_frame.loader().subresourceCachePolicy(arg0);
}

bool LocalFrameServices::shouldTreatURLAsSrcdocDocument(const URL& arg0) const
{
    return m_frame.loader().shouldTreatURLAsSrcdocDocument(arg0);
}

bool LocalFrameServices::mainFrameShouldSuppressTextInputFromEditing() const
{
    RefPtr page = m_frame.page();
    RefPtr mainFrame = page ? page->localMainFrame() : nullptr;
    return mainFrame && mainFrame->loader().shouldSuppressTextInputFromEditing();
}



void LocalFrameServices::setTitle(const StringWithDirection& arg0)
{
    if (RefPtr loader = m_frame.loader().documentLoader())
        loader->setTitle(arg0);
}


void LocalFrameServices::loadApplicationManifest()
{
#if ENABLE(APPLICATION_MANIFEST)
    if (RefPtr loader = m_frame.loader().documentLoader())
        loader->loadApplicationManifest([](const auto&) { });
#endif
}

OptionSet<AdvancedPrivacyProtections> LocalFrameServices::advancedPrivacyProtections() const
{
    auto* loader = m_frame.loader().documentLoader(); return loader ? loader->advancedPrivacyProtections() : OptionSet<AdvancedPrivacyProtections> { };
}


void LocalFrameServices::changeLocation(const URL& arg0, const AtomString& arg1, Event* arg2, const ReferrerPolicy& arg3, ShouldOpenExternalURLsPolicy arg4, std::optional<NewFrameOpenerPolicy> arg5, const AtomString& arg6)
{
    m_frame.loader().changeLocation(arg0, arg1, arg2, arg3, arg4, arg5, arg6);
}


void LocalFrameServices::scheduleRefreshIfNeeded(Document& arg0, const String& arg1, IsMetaRefresh arg2)
{
    m_frame.loader().scheduleRefreshIfNeeded(arg0, arg1, arg2);
}

void LocalFrameServices::prefetch(const URL& arg0, const Vector<String>& arg1, std::optional<ReferrerPolicy> arg2, bool arg3)
{
    m_frame.loader().prefetch(arg0, arg1, arg2, arg3);
}

URL LocalFrameServices::applyLinkDecorationFiltering(const URL& arg0, LinkDecorationFilteringTrigger arg1) const
{
    RefPtr page = m_frame.page();
    return page->applyLinkDecorationFiltering(arg0, arg1);
}


FloatBoxExtent LocalFrameServices::unobscuredSafeAreaInsets() const
{
    auto* page = m_frame.page();
    return page ? page->unobscuredSafeAreaInsets() : FloatBoxExtent { };
}

FloatBoxExtent LocalFrameServices::fullscreenInsets() const
{
    auto* page = m_frame.page();
    return page ? page->fullscreenInsets() : FloatBoxExtent { };
}

Seconds LocalFrameServices::fullscreenAutoHideDuration() const
{
    auto* page = m_frame.page();
    return page ? page->fullscreenAutoHideDuration() : 0_s;
}

String LocalFrameServices::userStyleSheet() const
{
    auto* page = m_frame.page();
    return page ? page->userStyleSheet() : String { };
}

bool LocalFrameServices::isLinkVisited(SharedStringHash hash, const URL& baseURL, const AtomString& attribute) const
{
    RefPtr page = m_frame.page();
    return page && protect(page->visitedLinkStore())->isLinkVisited(*page, hash, baseURL, attribute);
}

void LocalFrameServices::forEachAncestorDocument(NOESCAPE const Function<void(Document&)>& function) const
{
    Ref protectedFrame = m_frame;
    for (RefPtr ancestor = m_frame.tree().parent(); ancestor; ancestor = ancestor->tree().parent()) {
        if (RefPtr localAncestor = dynamicDowncast<LocalFrame>(ancestor)) {
            if (RefPtr document = localAncestor->document())
                function(*document);
        }
    }
}

void LocalFrameServices::forEachDocumentInPage(NOESCAPE const Function<void(Document&)>& function) const
{
    Ref protectedFrame = m_frame;
    for (RefPtr frame = m_frame.tree().top(); frame; frame = frame->tree().traverseNext()) {
        if (RefPtr localFrame = dynamicDowncast<LocalFrame>(frame)) {
            if (RefPtr document = localFrame->document())
                function(*document);
        }
    }
}

void LocalFrameServices::recordUserInteractionInAncestors(MonotonicTime time)
{
    if (m_frame.hasHadUserInteraction())
        return;
    for (RefPtr<Frame> ancestor = &m_frame; ancestor; ancestor = ancestor->tree().parent()) {
        if (RefPtr localAncestor = dynamicDowncast<LocalFrame>(ancestor)) {
            localAncestor->setHasHadUserInteraction();
            if (RefPtr document = localAncestor->document())
                document->updateLastHandledUserGestureTimestamp(time);
        }
    }
}

void LocalFrameServices::setUserDidInteractWithPageExcludingForcedUserGestures(bool didInteract)
{
    if (auto* page = m_frame.page())
        page->setUserDidInteractWithPageExcludingForcedUserGestures(didInteract);
}

void LocalFrameServices::didSetVisibilityAdjustment()
{
    if (auto* page = m_frame.page())
        page->didSetVisibilityAdjustment();
}

// As FrameViewServices::hasEverSetVisibilityAdjustment() answers for the frame view.
bool LocalFrameServices::hasEverSetVisibilityAdjustment() const
{
    RefPtr page = m_frame.page();
    return page && page->hasEverSetVisibilityAdjustment();
}


bool LocalFrameServices::updateIntersectionObservations(IntersectionObserver& observer)
{
    return observer.updateObservations(m_frame) == IntersectionObserver::NeedNotify::Yes;
}


static bool isCompatibilityMouseEvent(const MouseEvent& mouseEvent)
{
    // https://www.w3.org/TR/pointerevents/#compatibility-mapping-with-mouse-events
    const auto& type = mouseEvent.type();
    auto& eventNames = WebCore::eventNames();
    return !isAnyClick(mouseEvent) && type != eventNames.mouseoverEvent && type != eventNames.mouseoutEvent && type != eventNames.mouseenterEvent && type != eventNames.mouseleaveEvent;
}

bool LocalFrameServices::dispatchPointerEventIfNeeded(Element& element, const MouseEvent& mouseEvent, const PlatformMouseEvent& platformEvent, bool& didNotSwallowEvent)
{
    if (RefPtr page = m_frame.page()) {
        auto& pointerCaptureController = page->pointerCaptureController();
#if ENABLE(TOUCH_EVENTS)
        if (platformEvent.pointerId() != mousePointerID && !isAnyClick(mouseEvent) && pointerCaptureController.preventsCompatibilityMouseEventsForIdentifier(platformEvent.pointerId()))
            return true;
#else
        UNUSED_PARAM(platformEvent);
#endif

        // FIXME: <https://webkit.org/b/314881> This early-return is using synthetic click type
        // and input source to approximate "pointer events for this interaction have already been
        // dispatched upstream by other compat paths."
        // That state should live in PointerCaptureController, not be inferred from event tags.
        // Migrating there would make this short circuit unnecessary.
        if (platformEvent.syntheticClickType() != SyntheticClickType::NoTap && !isAnyClick(mouseEvent) && mouseEvent.type() != eventNames().contextmenuEvent && platformEvent.inputSource() != MouseEventInputSource::Automation)
            return false;

        if (RefPtr pointerEvent = pointerCaptureController.pointerEventForMouseEvent(mouseEvent, platformEvent.pointerId(), platformEvent.pointerType())) {
            pointerCaptureController.dispatchEvent(*pointerEvent, &element);
            if (isCompatibilityMouseEvent(mouseEvent) && pointerCaptureController.preventsCompatibilityMouseEventsForIdentifier(pointerEvent->pointerId()))
                return true;

            if (pointerEvent->defaultPrevented() || pointerEvent->defaultHandled()) {
                didNotSwallowEvent = false;
                if (pointerEvent->type() == eventNames().pointerdownEvent)
                    return true;
            }
        }
    }

    return false;
}

Element* LocalFrameServices::focusedFrameOwnerElement() const
{
    auto* page = m_frame.page();
    if (!page)
        return nullptr;
    for (RefPtr frame = page->focusController().focusedFrame(); frame; frame = frame->tree().parent()) {
        if (frame->tree().parent() == &m_frame)
            return frame->ownerElement();
    }
    return nullptr;
}

PAL::SessionID LocalFrameServices::sessionID() const
{
    RefPtr page = m_frame.page();
    return page->sessionID();
}

bool LocalFrameServices::usesEphemeralSession() const
{
    RefPtr page = m_frame.page();
    return page->usesEphemeralSession();
}

bool LocalFrameServices::canUseCredentialStorage() const
{
    RefPtr page = m_frame.page();
    return page->canUseCredentialStorage();
}

CookieJar* LocalFrameServices::cookieJar() const
{
    RefPtr page = m_frame.page();
    return page ? &page->cookieJar() : nullptr;
}

void LocalFrameServices::deleteCookie(const Document& document, const URL& url, const String& name, CompletionHandler<void()>&& completion) const
{
    RefPtr page = m_frame.page();
    if (!page) {
        completion();
        return;
    }
    page->cookieJar().deleteCookie(document, url, name, WTF::move(completion));
}

const URL& LocalFrameServices::mainFrameURL() const
{
    RefPtr page = m_frame.page();
    return page->mainFrameURL();
}

bool LocalFrameServices::isVisible() const
{
    RefPtr page = m_frame.page();
    return page->isVisible();
}

VisibilityState LocalFrameServices::visibilityState() const
{
    RefPtr page = m_frame.page();
    return page->visibilityState();
}

bool LocalFrameServices::isEditablePage() const
{
    RefPtr page = m_frame.page();
    return page && page->isEditable();
}

bool LocalFrameServices::autofocusProcessed() const
{
    RefPtr page = m_frame.page();
    return page->autofocusProcessed();
}

void LocalFrameServices::setAutofocusProcessed()
{
    RefPtr page = m_frame.page();
    if (page)
        page->setAutofocusProcessed();
}

Function<void()> LocalFrameServices::autofocusProcessedCallback()
{
    RefPtr page = m_frame.page();
    if (!page)
        return { };
    return [page = WTF::move(page)] {
        if (page)
            page->setAutofocusProcessed();
    };
}

void LocalFrameServices::setUserDidInteractWithPage(bool arg0)
{
    RefPtr page = m_frame.page();
    page->setUserDidInteractWithPage(arg0);
}

bool LocalFrameServices::hasHadUserInteraction() const
{
    return m_frame.hasHadUserInteraction();
}


const ViewportArguments* LocalFrameServices::overrideViewportArguments() const
{
    RefPtr page = m_frame.page();
    return page->overrideViewportArguments();
}

UserInterfaceLayoutDirection LocalFrameServices::userInterfaceLayoutDirection() const
{
    RefPtr page = m_frame.page();
    return page->userInterfaceLayoutDirection();
}

std::optional<Seconds> LocalFrameServices::customHTMLTokenizerTimeDelay() const
{
    RefPtr page = m_frame.page();
    return page ? std::optional<Seconds> { Seconds { page->customHTMLTokenizerTimeDelay() } } : std::nullopt;
}

Function<void()> LocalFrameServices::suspendMemoryCacheClientCalls()
{
    RefPtr page = m_frame.page();
    if (!page || !page->areMemoryCacheClientCallsEnabled())
        return { };

    page->setMemoryCacheClientCallsEnabled(false);
    Ref mainFrame = page->mainFrame();
    return [mainFrame = WTF::move(mainFrame)] {
        if (RefPtr page = mainFrame->page())
            page->setMemoryCacheClientCallsEnabled(true);
    };
}

void LocalFrameServices::timelineControllerMaximumAnimationFrameRateDidChange(AnimationTimelinesController& controller)
{
    if (RefPtr page = m_frame.page())
        page->timelineControllerMaximumAnimationFrameRateDidChange(controller);
}

void LocalFrameServices::animationDidFinishForElement(Element& element)
{
    if (RefPtr page = m_frame.page())
        page->chrome().client().animationDidFinishForElement(element);
}

void LocalFrameServices::scheduleRenderingUpdate(OptionSet<RenderingUpdateStep> arg0)
{
    RefPtr page = m_frame.page();
    page->scheduleRenderingUpdate(arg0);
}

void LocalFrameServices::invalidateContentEventRegionsIfNeeded(InvalidateContentEventRegionsReason arg0)
{
    m_frame.invalidateContentEventRegionsIfNeeded(arg0);
}

void LocalFrameServices::didFinishLoadingImageForElement(HTMLImageElement& arg0)
{
    RefPtr page = m_frame.page();
    page->didFinishLoadingImageForElement(arg0);
}

void LocalFrameServices::didFinishLoadingImageForSVGImage(SVGImageElement& arg0)
{
    RefPtr page = m_frame.page();
    page->didFinishLoadingImageForSVGImage(arg0);
}

void LocalFrameServices::updateIsPlayingMedia()
{
    RefPtr page = m_frame.page();
    page->updateIsPlayingMedia();
}


void LocalFrameServices::addConsoleMessage(MessageSource arg0, MessageLevel arg1, const String& arg2)
{
    if (RefPtr document = m_frame.document()) document->addConsoleMessage(arg0, arg1, arg2);
}

float LocalFrameServices::pageZoomFactor() const
{
    return m_frame.pageZoomFactor();
}

float LocalFrameServices::textZoomFactor() const
{
    return m_frame.textZoomFactor();
}

float LocalFrameServices::frameScaleFactor() const
{
    return m_frame.frameScaleFactor();
}

float LocalFrameServices::deviceScaleFactor() const
{
    RefPtr page = m_frame.page();
    return page->deviceScaleFactor();
}

float LocalFrameServices::initialScaleIgnoringContentSize() const
{
    RefPtr page = m_frame.page();
    return page->initialScaleIgnoringContentSize();
}

bool LocalFrameServices::useDarkAppearance() const
{
    RefPtr page = m_frame.page();
    return page->useDarkAppearance();
}

bool LocalFrameServices::ownerElementAncestorsUseDarkAppearance() const
{
    RefPtr page = m_frame.page();
    RefPtr<const Frame> child = &m_frame;
    for (RefPtr<const Frame> parent = child->parent(); parent; child = parent, parent = child->parent()) {
        auto appearance = parent->virtualView()->appearanceOfOwnerElementOfChildFrame(*child);
        if (appearance.contains(FrameOwnerElementAppearance::ExplicitlySet))
            return appearance.contains(FrameOwnerElementAppearance::IsDark);
    }
    return page->useDarkAppearance();
}

OptionSet<StyleColorOptions> LocalFrameServices::styleColorOptions() const
{
    return m_frame.view() ? m_frame.view()->styleColorOptions() : OptionSet<StyleColorOptions> { };
}

AtomString LocalFrameServices::mediaType() const
{
    return m_frame.view() ? m_frame.view()->mediaType() : screenAtom();
}

IntSize LocalFrameServices::layoutSizeForMediaQueries() const
{
    return m_frame.view() ? IntSize { m_frame.view()->layoutWidth(), m_frame.view()->layoutHeight() } : IntSize { };
}

Widget* LocalFrameServices::screenQueryWidget() const
{
    return m_frame.mainFrame().virtualView();
}

std::optional<Widget*> LocalFrameServices::localMainFrameScreenQueryWidget() const
{
    if (auto* frame = dynamicDowncast<LocalFrame>(m_frame.mainFrame()))
        return frame->view();
    return std::nullopt;
}

FloatSize LocalFrameServices::screenSize() const
{
    return m_frame.screenSize();
}

std::optional<PointerCharacteristics> LocalFrameServices::primaryPointingDevice() const
{
    RefPtr page = m_frame.page();
    return page->chrome().client().pointerCharacteristicsOfPrimaryPointingDevice();
}

OptionSet<PointerCharacteristics> LocalFrameServices::allPointingDevices() const
{
    RefPtr page = m_frame.page();
    return page->chrome().client().pointerCharacteristicsOfAllAvailablePointingDevices();
}

bool LocalFrameServices::hoverSupportedByPrimaryPointingDevice() const
{
    RefPtr page = m_frame.page();
    return page->chrome().client().hoverSupportedByPrimaryPointingDevice();
}

bool LocalFrameServices::hoverSupportedByAnyAvailablePointingDevice() const
{
    RefPtr page = m_frame.page();
    return page->chrome().client().hoverSupportedByAnyAvailablePointingDevice();
}

Headroom LocalFrameServices::displayEDRHeadroom() const
{
    RefPtr page = m_frame.page();
    #if HAVE(SUPPORT_HDR_DISPLAY)
    return page->displayEDRHeadroom();
#else
    return Headroom::None;
#endif
}

bool LocalFrameServices::isPrinting() const
{
    // Document::printing() forwards here; answer from the frame directly.
    return m_frame.isPrinting();
}

FloatSize LocalFrameServices::sizeForCSSSmallViewportUnits() const
{
    return m_frame.view() ? m_frame.view()->sizeForCSSSmallViewportUnits() : FloatSize { };
}

FloatSize LocalFrameServices::sizeForCSSLargeViewportUnits() const
{
    return m_frame.view() ? m_frame.view()->sizeForCSSLargeViewportUnits() : FloatSize { };
}

FloatSize LocalFrameServices::sizeForCSSDynamicViewportUnits() const
{
    return m_frame.view() ? m_frame.view()->sizeForCSSDynamicViewportUnits() : FloatSize { };
}

FloatSize LocalFrameServices::sizeForCSSDefaultViewportUnits() const
{
    return m_frame.view() ? m_frame.view()->sizeForCSSDefaultViewportUnits() : FloatSize { };
}

const Pagination& LocalFrameServices::viewPagination() const
{
    static NeverDestroyed<Pagination> empty; return m_frame.view() ? m_frame.view()->pagination() : empty.get();
}

bool LocalFrameServices::shouldBuildInteractionRegions() const
{
    RefPtr page = m_frame.page();
#if ENABLE(INTERACTION_REGIONS_IN_EVENT_REGION)
    return page->shouldBuildInteractionRegions();
#else
    return false;
#endif
}

std::optional<FramesPerSecond> LocalFrameServices::displayNominalFramesPerSecond() const
{
    RefPtr page = m_frame.page();
    return page->displayNominalFramesPerSecond();
}

std::optional<FramesPerSecond> LocalFrameServices::preferredRenderingUpdateFramesPerSecond() const
{
    RefPtr page = m_frame.page();
    return page->preferredRenderingUpdateFramesPerSecond();
}

std::optional<FramesPerSecond> LocalFrameServices::preferredRenderingUpdateFramesPerSecond(OptionSet<PreferredRenderingUpdateOption> options) const
{
    RefPtr page = m_frame.page();
    return page->preferredRenderingUpdateFramesPerSecond(options);
}

Seconds LocalFrameServices::preferredRenderingUpdateInterval() const
{
    RefPtr page = m_frame.page();
    return page->preferredRenderingUpdateInterval();
}

bool LocalFrameServices::imageAnimationEnabled() const
{
    RefPtr page = m_frame.page();
    return page->imageAnimationEnabled();
}

RefPtr<PopupMenu> LocalFrameServices::createPopupMenu(PopupMenuClient& arg0) const
{
    RefPtr page = m_frame.page();
    return page->chrome().createPopupMenu(arg0);
}

RefPtr<SearchPopupMenu> LocalFrameServices::createSearchPopupMenu(PopupMenuClient& arg0) const
{
    RefPtr page = m_frame.page();
    return page->chrome().createSearchPopupMenu(arg0);
}

RefPtr<DataListSuggestionPicker> LocalFrameServices::createDataListSuggestionPicker(DataListSuggestionsClient& arg0)
{
    RefPtr page = m_frame.page();
    return page->chrome().createDataListSuggestionPicker(arg0);
}

RefPtr<ColorChooser> LocalFrameServices::createColorChooser(ColorChooserClient& arg0, const Color& arg1)
{
    RefPtr page = m_frame.page();
    return page->chrome().createColorChooser(arg0, arg1);
}

RefPtr<DateTimeChooser> LocalFrameServices::createDateTimeChooser(DateTimeChooserClient& arg0)
{
    RefPtr page = m_frame.page();
    return page->chrome().createDateTimeChooser(arg0);
}

void LocalFrameServices::runOpenPanel(FileChooser& arg0)
{
    Ref frame { m_frame };
    RefPtr page = frame->page();
    page->chrome().runOpenPanel(frame.get(), arg0);
}

void LocalFrameServices::loadIconForFiles(const Vector<String>& arg0, FileIconLoader& arg1)
{
    RefPtr page = m_frame.page();
    page->chrome().loadIconForFiles(arg0, arg1);
}

void LocalFrameServices::registerPopupOpeningObserver(PopupOpeningObserver& arg0)
{
    RefPtr page = m_frame.page();
    page->chrome().registerPopupOpeningObserver(arg0);
}

void LocalFrameServices::unregisterPopupOpeningObserver(PopupOpeningObserver& arg0)
{
    RefPtr page = m_frame.page();
    page->chrome().unregisterPopupOpeningObserver(arg0);
}

bool LocalFrameServices::canShowDataListSuggestionLabels() const
{
    RefPtr page = m_frame.page();
    return page->chrome().client().canShowDataListSuggestionLabels();
}


Function<void(HTMLInputElement&)> LocalFrameServices::autoFillButtonClickCallback()
{
    RefPtr page = m_frame.page();
    if (!page)
        return { };
    return [page = WTF::move(page)] (HTMLInputElement& element) {
        if (page)
            page->chrome().client().handleAutoFillButtonClick(element);
    };
}

void LocalFrameServices::didProgrammaticallyClearTextFormControl(const HTMLTextFormControlElement& arg0)
{
    RefPtr page = m_frame.page();
    page->chrome().client().didProgrammaticallyClearTextFormControl(arg0);
}

void LocalFrameServices::inputElementDidResignStrongPasswordAppearance(HTMLInputElement& arg0)
{
    RefPtr page = m_frame.page();
    page->chrome().client().inputElementDidResignStrongPasswordAppearance(arg0);
}

void LocalFrameServices::performSwitchHapticFeedback()
{
    RefPtr page = m_frame.page();
    page->chrome().client().performSwitchHapticFeedback();
}

bool LocalFrameServices::showDataDetectorsUIForElement(const Element& arg0, const Event& arg1)
{
    RefPtr page = m_frame.page();
    #if PLATFORM(IOS_FAMILY)
    return page->chrome().client().showDataDetectorsUIForElement(arg0, arg1);
#else
    UNUSED_PARAM(arg0);
    UNUSED_PARAM(arg1);
    return false;
#endif
}

void LocalFrameServices::showValidationMessage(const Element& arg0, const String& arg1)
{
    RefPtr page = m_frame.page();
    if (auto* client = page->validationMessageClient()) client->showValidationMessage(arg0, String { arg1 });
}

void LocalFrameServices::hideValidationMessage(const Element& arg0)
{
    RefPtr page = m_frame.page();
    if (auto* client = page->validationMessageClient()) client->hideValidationMessage(arg0);
}

bool LocalFrameServices::isValidationMessageVisible(const Element& arg0) const
{
    RefPtr page = m_frame.page();
    auto* client = page->validationMessageClient(); return client && client->isValidationMessageVisible(arg0);
}

void LocalFrameServices::scheduleValidationMessageUpdate(ValidatedFormListedElement& arg0, HTMLElement& arg1)
{
    RefPtr page = m_frame.page();
    page->scheduleValidationMessageUpdate(arg0, arg1);
}

void LocalFrameServices::focusedElementChanged(Element* arg0, const FocusOptions& arg1, BroadcastFocusedElement arg2)
{
    RefPtr page = m_frame.page();
    page->chrome().focusedElementChanged(arg0, page->focusController().localFocusedFrame(), arg1, arg2);
}

void LocalFrameServices::elementDidFocus(Element& arg0, const FocusOptions& arg1)
{
    RefPtr page = m_frame.page();
    page->chrome().client().elementDidFocus(arg0, arg1);
}

void LocalFrameServices::elementDidRefocus(Element& arg0, const FocusOptions& arg1)
{
    RefPtr page = m_frame.page();
    page->chrome().client().elementDidRefocus(arg0, arg1);
}

void LocalFrameServices::elementDidBlur(Element& arg0)
{
    RefPtr page = m_frame.page();
    page->chrome().client().elementDidBlur(arg0);
}

void LocalFrameServices::focusedSelectElementDidChangeOptions(const HTMLSelectElement& arg0)
{
    RefPtr page = m_frame.page();
    page->chrome().client().focusedSelectElementDidChangeOptions(arg0);
}

void LocalFrameServices::focusedElementDidChangeReadOnly(Element& arg0)
{
    RefPtr page = m_frame.page();
    page->chrome().client().focusedElementDidChangeReadOnly(arg0);
}

void LocalFrameServices::focusedElementDidChangeInputMode(Element& arg0, InputMode arg1)
{
    RefPtr page = m_frame.page();
    page->chrome().client().focusedElementDidChangeInputMode(arg0, arg1);
}

bool LocalFrameServices::shouldNotifyOnFormChanges()
{
    RefPtr page = m_frame.page();
    return page->chrome().client().shouldNotifyOnFormChanges();
}

void LocalFrameServices::didAssociateFormControls(const Vector<Ref<Element>>& arg0)
{
    RefPtr page = m_frame.page();
    page->chrome().client().didAssociateFormControls(arg0, m_frame);
}

void LocalFrameServices::didReceiveDocType()
{
    RefPtr page = m_frame.page();
    page->chrome().didReceiveDocType(m_frame);
}

void LocalFrameServices::dispatchViewportPropertiesDidChange(const ViewportArguments& arg0) const
{
    RefPtr page = m_frame.page();
    page->chrome().dispatchViewportPropertiesDidChange(arg0);
}

void LocalFrameServices::dispatchDisabledAdaptationsDidChange(const OptionSet<DisabledAdaptations>& arg0) const
{
    RefPtr page = m_frame.page();
    page->chrome().dispatchDisabledAdaptationsDidChange(arg0);
}

void LocalFrameServices::themeColorChanged() const
{
    RefPtr page = m_frame.page();
    page->chrome().client().themeColorChanged();
}

void LocalFrameServices::wheelEventHandlersChanged(bool arg0)
{
    RefPtr page = m_frame.page();
    page->chrome().client().wheelEventHandlersChanged(arg0);
}

void LocalFrameServices::didInvalidateDocumentMarkerRects()
{
    RefPtr page = m_frame.page();
    page->chrome().client().didInvalidateDocumentMarkerRects();
}

void LocalFrameServices::imageOrMediaDocumentSizeChanged(const IntSize& arg0)
{
    RefPtr page = m_frame.page();
    page->chrome().client().imageOrMediaDocumentSizeChanged(arg0);
}

#if ENABLE(CONTEXT_MENUS)
void LocalFrameServices::handleContextMenuEvent(Event& event)
{
    if (RefPtr page = m_frame.page())
        page->contextMenuController().handleContextMenuEvent(event);
}
#endif

bool LocalFrameServices::isPageActive() const
{
    RefPtr page = m_frame.page();
    return page->focusController().isActive();
}

bool LocalFrameServices::isPageFocused() const
{
    RefPtr page = m_frame.page();
    return page->focusController().isFocused();
}


bool LocalFrameServices::setFocusedElement(Element* arg0, const FocusOptions& arg1, BroadcastFocusedElement arg2)
{
    RefPtr page = m_frame.page();
    return page->focusController().setFocusedElement(arg0, &m_frame, arg1, arg2);
}

bool LocalFrameServices::advanceFocus(FocusDirection arg0, KeyboardEvent* arg1, bool arg2)
{
    RefPtr page = m_frame.page();
    return page->focusController().advanceFocus(arg0, arg1, arg2);
}

bool LocalFrameServices::tabsToLinks(KeyboardEvent* arg0) const
{
    return m_frame.eventHandler().tabsToLinks(arg0);
}

bool LocalFrameServices::tabsToLinks(const FocusEventData& arg0) const
{
    return m_frame.eventHandler().tabsToLinks(arg0);
}

bool LocalFrameServices::tabsToAllFormControls(KeyboardEvent* arg0) const
{
    return m_frame.eventHandler().tabsToAllFormControls(arg0);
}

void LocalFrameServices::setCapturingMouseEventsElement(RefPtr<Element>&& arg0)
{
    m_frame.eventHandler().setCapturingMouseEventsElement(WTF::move(arg0));
}

DoublePoint LocalFrameServices::lastKnownMousePosition() const
{
    return m_frame.eventHandler().lastKnownMousePosition();
}

DoublePoint LocalFrameServices::lastKnownMouseGlobalPosition() const
{
    return m_frame.eventHandler().lastKnownMouseGlobalPosition();
}

bool LocalFrameServices::mousePressed() const
{
    return m_frame.eventHandler().mousePressed();
}

bool LocalFrameServices::isHandlingWheelEvent() const
{
    return m_frame.eventHandler().isHandlingWheelEvent();
}

void LocalFrameServices::scheduleHoverStateUpdate()
{
    m_frame.eventHandler().scheduleHoverStateUpdate();
}

void LocalFrameServices::scheduleCursorUpdate()
{
    m_frame.eventHandler().scheduleCursorUpdate();
}

void LocalFrameServices::dispatchFakeMouseMoveEventSoonInQuad(const FloatQuad& arg0)
{
    m_frame.eventHandler().dispatchFakeMouseMoveEventSoonInQuad(arg0);
}

void LocalFrameServices::nodeWillBeRemoved(Node& arg0)
{
    m_frame.eventHandler().nodeWillBeRemoved(arg0);
}

RenderBox* LocalFrameServices::autoscrollRenderer() const
{
    return m_frame.eventHandler().autoscrollRenderer();
}

bool LocalFrameServices::autoscrollInProgress() const
{
    return m_frame.eventHandler().autoscrollInProgress();
}

void LocalFrameServices::updateAutoscrollRenderer()
{
    m_frame.eventHandler().updateAutoscrollRenderer();
}

void LocalFrameServices::stopAutoscrollTimer(bool arg0)
{
    m_frame.eventHandler().stopAutoscrollTimer(arg0);
}

void LocalFrameServices::startPanScrolling(RenderElement& arg0)
{
#if ENABLE(PAN_SCROLLING)
    m_frame.eventHandler().startPanScrolling(arg0);
#else
    UNUSED_PARAM(arg0);
#endif
}

void LocalFrameServices::setMouseDownMayStartAutoscroll()
{
    m_frame.eventHandler().setMouseDownMayStartAutoscroll();
}

void LocalFrameServices::resizeLayerDestroyed()
{
    m_frame.eventHandler().resizeLayerDestroyed();
}

void LocalFrameServices::defaultKeyboardEventHandler(KeyboardEvent& arg0)
{
    m_frame.eventHandler().defaultKeyboardEventHandler(arg0);
}

void LocalFrameServices::defaultTextInputEventHandler(TextEvent& arg0)
{
    m_frame.eventHandler().defaultTextInputEventHandler(arg0);
}

void LocalFrameServices::defaultWheelEventHandler(Node* arg0, WheelEvent& arg1)
{
    m_frame.eventHandler().defaultWheelEventHandler(arg0, arg1);
}

bool LocalFrameServices::accessibilityPreventsEventPropagation(KeyboardEvent& arg0)
{
    return m_frame.eventHandler().accessibilityPreventsEventPropagation(arg0);
}

bool LocalFrameServices::needsKeyboardEventDisambiguationQuirks() const
{
    return m_frame.eventHandler().needsKeyboardEventDisambiguationQuirks();
}

OptionSet<PlatformEventModifier> LocalFrameServices::accessKeyModifiers() const
{
    return EventHandler::accessKeyModifiers();
}

ExceptionOr<void> LocalFrameServices::setPointerCapture(Element& arg0, PointerID arg1)
{
    RefPtr page = m_frame.page();
    return page->pointerCaptureController().setPointerCapture(&arg0, arg1);
}

ExceptionOr<void> LocalFrameServices::releasePointerCapture(Element& arg0, PointerID arg1)
{
    RefPtr page = m_frame.page();
    return page->pointerCaptureController().releasePointerCapture(&arg0, arg1);
}

bool LocalFrameServices::hasPointerCapture(Element& arg0, PointerID arg1)
{
    RefPtr page = m_frame.page();
    return page->pointerCaptureController().hasPointerCapture(&arg0, arg1);
}

void LocalFrameServices::elementWasRemoved(Element& arg0)
{
    RefPtr page = m_frame.page();
    page->pointerCaptureController().elementWasRemoved(arg0);
#if ENABLE(WHEEL_EVENT_LATCHING)
    if (auto* controller = page->scrollLatchingControllerIfExists())
        controller->removeLatchingStateForTarget(arg0);
#endif
}

bool LocalFrameServices::scrollRectToVisible(const LayoutRect& arg0, const RenderObject& arg1, bool arg2, const ScrollRectToVisibleOptions& arg3)
{
    return LocalFrameView::scrollRectToVisible(arg0, arg1, arg2, arg3);
}


bool LocalFrameServices::synthesizesAutoplayPauseEvents() const
{
    auto* loader = m_frame.loader().documentLoader();
    return loader && loader->allowedAutoplayQuirks().contains(AutoplayQuirk::SynthesizedPauseEvents);
}

bool LocalFrameServices::requiresConsistentPrivacyQuirkForDomain(const URL& url) const
{
    RefPtr page = m_frame.page();
    return page && page->requiresConsistentPrivacyQuirkForDomain(url);
}

FloatRect LocalFrameServices::screenAvailableRect() const
{
    return WebCore::screenAvailableRect(m_frame.view());
}

unsigned LocalFrameServices::screenColorDepth() const
{
    return static_cast<unsigned>(screenDepth(m_frame.view()));
}

int LocalFrameServices::screenDepthPerComponent(Widget* widget) const
{
    return WebCore::screenDepthPerComponent(widget);
}

bool LocalFrameServices::screenIsMonochrome(Widget* widget) const
{
    return WebCore::screenIsMonochrome(widget);
}

bool LocalFrameServices::screenSupportsExtendedColor(Widget* widget) const
{
    return WebCore::screenSupportsExtendedColor(widget);
}

bool LocalFrameServices::screenHasInvertedColors() const
{
    return WebCore::screenHasInvertedColors();
}

FloatRect LocalFrameServices::visualViewportRect() const
{
    RefPtr view = m_frame.view();
    return view ? FloatRect { view->visualViewportRect() } : FloatRect { };
}

FloatRect LocalFrameServices::layoutViewportRect() const
{
    RefPtr view = m_frame.view();
    return view ? FloatRect { view->layoutViewportRect() } : FloatRect { };
}

double LocalFrameServices::visualViewportScale() const
{
    RefPtr page = m_frame.page();
    return page ? page->pageScaleFactor() / page->chrome().client().baseViewportLayoutSizeScaleFactor() : 1;
}

bool LocalFrameServices::webAPIStatisticsEnabled() const
{
    return m_frame.settings().webAPIStatisticsEnabled();
}

void LocalFrameServices::logScreenPropertyAccess(Document& document, ScreenProperty property) const
{
    ScreenAPIsAccessed api;
    switch (property) {
    case ScreenProperty::Height:
        api = ScreenAPIsAccessed::Height;
        break;
    case ScreenProperty::Width:
        api = ScreenAPIsAccessed::Width;
        break;
    case ScreenProperty::ColorDepth:
        api = ScreenAPIsAccessed::ColorDepth;
        break;
    case ScreenProperty::AvailLeft:
        api = ScreenAPIsAccessed::AvailLeft;
        break;
    case ScreenProperty::AvailTop:
        api = ScreenAPIsAccessed::AvailTop;
        break;
    case ScreenProperty::AvailHeight:
        api = ScreenAPIsAccessed::AvailHeight;
        break;
    case ScreenProperty::AvailWidth:
        api = ScreenAPIsAccessed::AvailWidth;
        break;
    }
    ResourceLoadObserver::singleton().logScreenAPIAccessed(document, api);
}

bool LocalFrameServices::shouldApplyScreenFingerprintingProtections(Document& document) const
{
    RefPtr page = m_frame.page();
    return page && page->shouldApplyScreenFingerprintingProtections(document);
}

bool LocalFrameServices::isWithinResizeDebounceWindow() const
{
    RefPtr page = m_frame.page();
    return page && page->isWithinResizeDebounceWindow();
}

bool LocalFrameServices::hasDocumentLoader() const
{
    return m_frame.loader().documentLoader();
}

bool LocalFrameServices::pageIsBeingDismissed() const
{
    return m_frame.loader().pageDismissalEventBeingDispatched() != FrameLoader::PageDismissalType::None;
}

void LocalFrameServices::prefetchDNSIfNeeded(const URL& url)
{
    m_frame.loader().prefetchDNSIfNeeded(url);
}

void LocalFrameServices::preconnect(ResourceRequest&& request, StoredCredentialsPolicy credentials, Function<void(const ResourceError&)>&& completion, bool shouldPreconnectAsFirstParty)
{
    ASSERT(m_frame.loader().networkingContext());
    platformStrategies()->loaderStrategy()->preconnectTo(m_frame.loader(), WTF::move(request), credentials, shouldPreconnectAsFirstParty ? LoaderStrategy::ShouldPreconnectAsFirstParty::Yes : LoaderStrategy::ShouldPreconnectAsFirstParty::No, WTF::move(completion));
}

#if ENABLE(ORIENTATION_EVENTS)
IntDegrees LocalFrameServices::orientation() const
{
    return m_frame.orientation();
}
#endif

#if PLATFORM(IOS_FAMILY) && ENABLE(DEVICE_ORIENTATION)
DeviceOrientationUpdateProvider* LocalFrameServices::deviceOrientationUpdateProvider() const
{
    return m_frame.page() ? m_frame.page()->deviceOrientationUpdateProvider() : nullptr;
}
#endif

#if ENABLE(FULLSCREEN_API)
Document* LocalFrameServices::outermostFullscreenDocument() const
{
    return m_frame.page() ? m_frame.page()->outermostFullscreenDocument() : nullptr;
}
#endif

#if ENABLE(APP_HIGHLIGHTS)
HighlightVisibility LocalFrameServices::appHighlightsVisibility() const
{
    return m_frame.page()->chrome().client().appHighlightsVisiblility();
}
#endif

#if ENABLE(MEDIA_STREAM) && PLATFORM(IOS_FAMILY)
bool LocalFrameServices::shouldUpdateCaptureAfterVisibilityChange() const
{
    RefPtr manager = m_frame.page()->mediaSessionManagerIfExists();
    return manager && !manager->isInterrupted();
}
#endif

#if ENABLE(MEDIA_STREAM)
void LocalFrameServices::checkDocumentForVoiceActivity(Document& document)
{
    if (auto* controller = UserMediaController::from(m_frame.page()))
        controller->checkDocumentForVoiceActivity(&document);
}
#endif


RenderWidget* LocalFrameServices::ownerRenderer() const
{
    return m_frame.ownerRenderer();
}

void LocalFrameServices::setPageZoomFactor(float scale)
{
    m_frame.setPageZoomFactor(scale);
}

bool LocalFrameServices::topDocumentHasDocumentClass(DocumentClass documentClass) const
{
    RefPtr page = m_frame.page();
    return page && page->topDocumentHasDocumentClass(documentClass);
}

bool LocalFrameServices::isSVGImageDocument() const
{
    RefPtr page = m_frame.page();
    return page && page->chrome().client().isSVGImageChromeClient();
}

bool LocalFrameServices::shouldThrottleSVGAnimations() const
{
    RefPtr page = m_frame.page();
    return page && (page->isLowPowerModeEnabled() || page->isAggressiveThermalMitigationEnabled());
}

// Z3: committed load facts and document security. Each body is the original Document member's
// frame/page access, moved behind the host; the Document member keeps the guard.
DocumentLoadFacts LocalFrameServices::committedLoadFacts(const Document& document) const
{
    DocumentLoadFacts facts;
    if (RefPtr documentLoader = m_frame.loader().documentLoader()) {
        facts.hasDocumentLoader = true;
        facts.tainting = documentLoader->response().tainting();
        facts.httpStatusCode = documentLoader->response().httpStatusCode();
    }
    if (RefPtr activeDocumentLoader = m_frame.loader().activeDocumentLoader()) {
        facts.activeResponseIsHTTP09 = activeDocumentLoader->response().isHTTP09();
        facts.activeResponseIsAttachment = activeDocumentLoader->response().isAttachment();
        if (auto* mainResourceLoader = activeDocumentLoader->mainResourceLoader()) {
            std::optional<ResourceLoaderIdentifier> requestIdentifier = mainResourceLoader->identifier();
            facts.activeMainResourceLoaderIdentifier = requestIdentifier ? requestIdentifier->toUInt64() : 0;
        }
    }
    // Document::loader(): the committed loader, only for the frame's current document.
    if (m_frame.document() == &document) {
        if (RefPtr documentLoader = m_frame.loader().documentLoader()) {
            facts.hasCurrentDocumentLoader = true;
            facts.shouldOpenExternalURLsPolicy = documentLoader->shouldOpenExternalURLsPolicyToPropagate();
            facts.currentContentType = documentLoader->currentContentType();
            facts.currentResponseMIMEType = documentLoader->responseMIMEType();
            facts.advancedPrivacyProtections = documentLoader->advancedPrivacyProtections();
        }
    }
    return facts;
}

SandboxFlags LocalFrameServices::sandboxFlagsFromSandboxAttributeNotCSP() const
{
    return m_frame.sandboxFlagsFromSandboxAttributeNotCSP();
}

ReferrerPolicy LocalFrameServices::effectiveReferrerPolicy() const
{
    return m_frame.effectiveReferrerPolicy();
}

ContentSecurityPolicyOverride LocalFrameServices::overrideContentSecurityPolicy() const
{
    // The original initSecurityContext retained the committed loader, called the client, and read
    // that loader's status afterwards. Nothing between initSecurityContext's committedLoadFacts()
    // and this call touches the frame loader, so this is the same loader.
    RefPtr documentLoader = m_frame.loader().documentLoader();
    ContentSecurityPolicyOverride result;
    result.policy = m_frame.loader().client().overrideContentSecurityPolicy();
    if (!result.policy.isNull())
        result.committedHTTPStatusCode = documentLoader ? documentLoader->response().httpStatusCode() : 0;
    return result;
}

bool LocalFrameServices::shouldForceUniversalAccessFromLocalURL(const URL& url) const
{
    return m_frame.loader().client().shouldForceUniversalAccessFromLocalURL(url);
}

SecurityOrigin& LocalFrameServices::topOrigin() const
{
    return m_frame.topOrigin();
}

bool LocalFrameServices::cookieEnabledSetting() const
{
    RefPtr page = m_frame.page();
    return page && page->settings().cookieEnabled();
}

void LocalFrameServices::remoteCookiesEnabled(const Document& document, CompletionHandler<void(bool)>&& completion) const
{
    RefPtr page = m_frame.page();
    if (!page) {
        completion(false);
        return;
    }
    page->cookieJar().remoteCookiesEnabled(document, WTF::move(completion));
}

void LocalFrameServices::clearCookieCacheForHost(const String& host)
{
    if (RefPtr page = m_frame.page())
        page->cookieJar().clearCacheForHost(host);
}

std::optional<uint64_t> LocalFrameServices::noiseInjectionHashSalt(const RegistrableDomain& domain) const
{
    RefPtr page = m_frame.page();
    if (!page)
        return std::nullopt;
    return page->noiseInjectionHashSaltForDomain(domain);
}

std::optional<CrossOriginOpenerPolicy> LocalFrameServices::mainFrameCrossOriginOpenerPolicy() const
{
    RefPtr page = m_frame.page();
    if (!page)
        return std::nullopt;
    if (auto policy = protect(page->mainFrame())->frameDocumentSecurityPolicy())
        return policy->crossOriginOpenerPolicy;
    return std::nullopt;
}

bool LocalFrameServices::isMaskedURLScheme(StringView protocol) const
{
    RefPtr page = m_frame.page();
    if (!page)
        return false;
    auto& maskedURLSchemes = page->maskedURLSchemes();
    if (maskedURLSchemes.isEmpty())
        return false;
    return maskedURLSchemes.contains<StringViewHashTranslator>(protocol);
}

uint64_t LocalFrameServices::browsingContextGroupID() const
{
    RefPtr page = m_frame.page();
    return page && page->browsingContextGroupIdentifier() ? page->browsingContextGroupIdentifier()->toUInt64() : 0;
}

GraphicsClient* LocalFrameServices::graphicsClient() const
{
    if (auto* page = m_frame.page())
        return &page->chrome();
    return nullptr;
}

bool LocalFrameServices::allowsContentJavaScriptFromMostRecentNavigation() const
{
    return m_frame.loader().client().allowsContentJavaScriptFromMostRecentNavigation() == AllowsContentJavaScript::Yes;
}

void LocalFrameServices::broadcastFrameDocumentIsSandboxedOrigin(bool isSandboxedOrigin)
{
    m_frame.loader().client().broadcastFrameDocumentIsSandboxedOriginToOtherProcesses(isSandboxedOrigin);
}

bool LocalFrameServices::isFullyActive(const Document& document) const
{
    Ref frame = m_frame;
    if (frame->document() != &document)
        return false;

    // Walk the ancestor chain: the document is fully active only if it reaches the main
    // frame. A RemoteFrame ancestor lives in another process, but if it became parentless
    // without being the main frame, its iframe was removed in the parent process and the
    // chain was severed. (The local chain may briefly lag that removal until this process
    // receives the IPC; we treat it as up to date.)
    for (RefPtr ancestor = frame->tree().parent(); ancestor; ancestor = ancestor->tree().parent()) {
        if (RefPtr localAncestor = dynamicDowncast<LocalFrame>(ancestor.get())) {
            if (!localAncestor->document() || localAncestor->document()->frame() != localAncestor)
                return false;
        }

        if (!ancestor->tree().parent())
            return ancestor->isMainFrame();
    }
    return frame->isMainFrame();
}

bool LocalFrameServices::ancestorsAreSecureContexts(NOESCAPE const Function<bool(const Document&)>& isDocumentSecure) const
{
    for (RefPtr frame = m_frame.tree().parent(); frame; frame = frame->tree().parent()) {
        if (RefPtr localFrame = dynamicDowncast<LocalFrame>(frame)) {
            Ref<Document> ancestorDocument = *localFrame->document();
            if (!isDocumentSecure(ancestorDocument))
                return false;
        } else if (RefPtr securityOrigin = frame->frameDocumentSecurityOrigin()) {
            if (!securityOrigin->isPotentiallyTrustworthy())
                return false;
        }
    }
    return true;
}

Document* LocalFrameServices::topLevelAncestorDocument() const
{
    RefPtr<Frame> topLevelAncestorFrame = &m_frame;
    for (RefPtr<Frame> parent = topLevelAncestorFrame->tree().parent(); parent; parent = parent->tree().parent())
        topLevelAncestorFrame = parent;

    RefPtr localTopAncestor = dynamicDowncast<LocalFrame>(topLevelAncestorFrame);
    return localTopAncestor ? localTopAncestor->document() : nullptr;
}

}
