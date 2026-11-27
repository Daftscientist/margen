// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "ResourceLoadObserver.h"
#include "LocalFrameServices.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "LocalFrameView.h"
#include "LocalFrameViewBase.h"
#include "LocalFrameViewInlines.h"
#include "FrameTree.h"
#include "FrameInlines.h"
#include "Page.h"
#include "Chrome.h"
#include "ChromeClient.h"
#include "Document.h"
#include "DocumentView.h"
#include "DocumentPage.h"
#include "DocumentLoader.h"
#include "DebugPageOverlays.h"
#include "ScrollingCoordinator.h"
#include "FrameLoader.h"
#include "FrameLoaderStateMachine.h"
#include "LocalFrameLoaderClient.h"
#include "PolicyChecker.h"
#include "NavigationScheduler.h"
#include "FocusController.h"
#include "FocusControllerTypes.h"
#include "EventHandler.h"
#include "PointerCaptureController.h"
#include "ColorChooser.h"
#include "DateTimeChooser.h"
#include "DataListSuggestionPicker.h"
#include "FileChooser.h"
#include "FileIconLoader.h"
#include "PopupMenu.h"
#include "SearchPopupMenu.h"
#include "ValidationMessageClient.h"
#include "ValidatedFormListedElement.h"
#include "HTMLFormElement.h"
#include "FormSubmission.h"
#include "HTMLFrameOwnerElement.h"
#include "HTMLImageElement.h"
#include "SVGImageElement.h"
#include "CookieJar.h"
#include "ResourceResponse.h"
#include "ViewportArguments.h"
#include "Settings.h"
#include "ScrollRectToVisibleOptions.h"
#include "Logging.h"
#include "StyleColorOptions.h"
#include "CommonAtomStrings.h"
#include "Screen.h"
#include "PlatformScreen.h"
#include "PlatformStrategies.h"
#include "LoaderStrategy.h"

#if ENABLE(MEDIA_STREAM)
#include "UserMediaController.h"
#endif
#if ENABLE(MEDIA_STREAM) && PLATFORM(IOS_FAMILY)
#include "MediaSessionManagerInterface.h"
#endif

namespace WebCore {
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

Document* LocalFrameServices::document() const
{
    return m_frame.document();
}

LocalFrame* LocalFrameServices::localFrame() const
{
    return &m_frame;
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

BrowsingContext* LocalFrameServices::findFrameForNavigation(const AtomString& arg0, Document* arg1)
{
    return m_frame.loader().findFrameForNavigation(arg0, arg1);
}

unsigned LocalFrameServices::connectedSubframeCount() const
{
    return m_frame.document() ? m_frame.document()->connectedSubframeCount() : 0;
}

SandboxFlags LocalFrameServices::effectiveSandboxFlags() const
{
    return m_frame.effectiveSandboxFlags();
}

bool LocalFrameServices::documentIsBeingReplaced() const
{
    return m_frame.documentIsBeingReplaced();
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

void LocalFrameServices::checkCallImplicitClose()
{
    m_frame.loader().checkCallImplicitClose();
}

void LocalFrameServices::dispatchOnloadEvents()
{
    m_frame.loader().dispatchOnloadEvents();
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

void LocalFrameServices::stopAllLoaders()
{
    m_frame.loader().stopAllLoaders();
}

FrameLoadState LocalFrameServices::loadState() const
{
    return m_frame.loader().state();
}

bool LocalFrameServices::isLoadingMultipartContent() const
{
    auto* loader = m_frame.loader().activeDocumentLoader(); return loader && loader->isLoadingMultipartContent();
}

RefPtr<FragmentedSharedBuffer> LocalFrameServices::mainResourceData() const
{
    auto* loader = m_frame.loader().activeDocumentLoader(); return loader ? loader->mainResourceData() : nullptr;
}

void LocalFrameServices::didExplicitOpen()
{
    m_frame.loader().didExplicitOpen();
}

void LocalFrameServices::advanceStatePastInitialEmptyDocument()
{
    m_frame.loader().stateMachine().advanceTo(FrameLoaderStateMachine::DisplayingInitialEmptyDocumentPostCommit);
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

const ResourceResponse* LocalFrameServices::mainResourceResponse() const
{
    auto* loader = m_frame.loader().activeDocumentLoader(); return loader ? &loader->response() : nullptr;
}

String LocalFrameServices::responseMIMEType() const
{
    auto* response = mainResourceResponse(); return response ? response->mimeType() : String { };
}

URL LocalFrameServices::responseURL() const
{
    auto* response = mainResourceResponse(); return response ? response->url() : URL { };
}

CachePolicy LocalFrameServices::subresourceCachePolicy(const URL& arg0) const
{
    return m_frame.loader().subresourceCachePolicy(arg0);
}

bool LocalFrameServices::shouldTreatURLAsSrcdocDocument(const URL& arg0) const
{
    return m_frame.loader().shouldTreatURLAsSrcdocDocument(arg0);
}

bool LocalFrameServices::shouldSuppressTextInputFromEditing() const
{
    return m_frame.loader().shouldSuppressTextInputFromEditing();
}

void LocalFrameServices::setOutgoingReferrer(const URL& arg0)
{
    m_frame.loader().setOutgoingReferrer(arg0);
}

void LocalFrameServices::setTitle(const StringWithDirection& arg0)
{
    if (RefPtr loader = m_frame.loader().documentLoader())
        loader->setTitle(arg0);
}

void LocalFrameServices::startIconLoading()
{
    if (RefPtr loader = m_frame.loader().documentLoader())
        loader->startIconLoading();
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

AutoplayPolicy LocalFrameServices::autoplayPolicy() const
{
    return m_frame.autoplayPolicy();
}

void LocalFrameServices::changeLocation(const URL& arg0, const AtomString& arg1, Event* arg2, const ReferrerPolicy& arg3, ShouldOpenExternalURLsPolicy arg4, std::optional<NewFrameOpenerPolicy> arg5, const AtomString& arg6)
{
    m_frame.loader().changeLocation(arg0, arg1, arg2, arg3, arg4, arg5, arg6);
}

void LocalFrameServices::submitForm(Ref<FormSubmission>&& arg0)
{
    m_frame.loader().submitForm(WTF::move(arg0));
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
    page->setAutofocusProcessed();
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

void LocalFrameServices::setHasHadUserInteraction()
{
    m_frame.setHasHadUserInteraction();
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

MediaProducerMutedStateFlags LocalFrameServices::mutedState() const
{
    RefPtr page = m_frame.page();
    return page->mutedState();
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
    RefPtr page = m_frame.page();
    page->chrome().runOpenPanel(m_frame, arg0);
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

void LocalFrameServices::handleAutoFillButtonClick(HTMLInputElement& arg0)
{
    RefPtr page = m_frame.page();
    page->chrome().client().handleAutoFillButtonClick(arg0);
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

bool LocalFrameServices::isFocusedDocument(const Document& arg0) const
{
    RefPtr page = m_frame.page();
    return page->focusController().focusedFrame() == &m_frame && m_frame.document() == &arg0;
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

void LocalFrameServices::preconnect(ResourceRequest&& request, StoredCredentialsPolicy credentials, Function<void(const ResourceError&)>&& completion)
{
    ASSERT(m_frame.loader().networkingContext());
    platformStrategies()->loaderStrategy()->preconnectTo(m_frame.loader(), WTF::move(request), credentials, LoaderStrategy::ShouldPreconnectAsFirstParty::No, WTF::move(completion));
}

bool LocalFrameServices::belongsToPage(const Page* page) const
{
    return m_frame.page() == page;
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


}
