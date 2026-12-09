/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2001 Dirk Mueller (mueller@kde.org)
 *           (C) 2006 Alexey Proskuryakov (ap@webkit.org)
 * Copyright (C) 2004-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2008, 2009 Torch Mobile Inc. All rights reserved. (http://www.torchmobile.com/)
 * Copyright (C) 2008-2014 Google Inc. All rights reserved.
 * Copyright (C) 2010 Nokia Corporation and/or its subsidiary(-ies)
 * Copyright (C) Research In Motion Limited 2010-2011. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "config.h"
#include "Document.h"
#include "NodeRendererInlines.h"
#include "StylePipeline.h"
#include "StyleScopeInvalidationAdapter.h"
#include "StyleScopeInvalidationServices.h"
#include "StyleChangeInvalidation.h"
#include "DocumentExtension.h"
#include "TreeScopeStyleSheets.h"
#include "FontSelector.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "DOMRenderLayer.h"
#include "DOMAnimationLayer.h"
#include "ElementNamespaceProvider.h"

#include "AXNotificationSink.h"
#include "ClearPreloadsMode.h"
#include "DocumentEditing.h"
#include "DocumentHost.h"
#include "DocumentInteraction.h"
#include "DocumentUIClient.h"
#include "LocalFrameViewBase.h"
#include "ResourceRequester.h"
#include "StyleEnvironment.h"
#include "StyleKeywordColor.h"
#include "VisibleSelection.h"
#include "WindowServices.h"
#include "AdvancedPrivacyProtections.h"
#include "DisabledAdaptations.h"
// Page/editing-layer data and model headers still needed by DOM code; candidates for reclassification (see P1 handback).
#include "FragmentDirective.h"
#include "MediaCanStartListener.h"
#include "MediaProducer.h"
#include "SecurityPolicy.h"
#include "WindowFeatures.h"
#include "DocumentServicesProvider.h"

#include "AnimationTimelinesController.h"
#include "AriaNotifyOptions.h"
#include "AsyncNodeDeletionQueueInlines.h"
#include "Attr.h"
#include "BeforeUnloadEvent.h"
#include "CDATASection.h"
#include "CSSAnimation.h"
#include "CSSCalcRandomCachingKeyMap.h"
#include "CSSFontSelector.h"
#include "CSSKeywordColor.h"
#include "CSSParserContextForDocument.h"
#include "CSSPropertyNames.h"
#include "CSSPropertyParserConsumer+ColorAdjust.h"
#include "CSSSerializationContext.h"
#include "CSSStyleProperties.h"
#include "CSSStyleSheet.h"
#include "CSSViewTransitionRule.h"
#include "CachedCSSStyleSheet.h"
#include "CachedFontLoadRequest.h"
#include "CaretPosition.h"
#include "CaretPositionFromPointOptions.h"
#include "Comment.h"
#include "CommonAtomStrings.h"
#include "ComposedTreeAncestorIterator.h"
#include "ComposedTreeIterator.h"
#include "CompositionEvent.h"
#include "ConstantPropertyMap.h"
#include "ContentVisibilityDocumentState.h"
#include "ContentfulPaintChecker.h"
#include "ContainerNodeInlines.h"
#include "CustomElementRegistry.h"
#include "CustomEvent.h"
#include "DOMImplementation.h"
#include "DOMRect.h"
#include "DateComponents.h"
#include "DeprecatedGlobalSettings.h"
#include "DocumentFontLoader.h"
#include "DocumentFragment.h"
#include "DocumentFullscreen.h"
#include "DocumentInlines.h"
#include "CrossOriginOpenerPolicy.h"
#include "DocumentLoadFacts.h"
#include "RegistrableDomain.h"
#include "ResourceResponse.h"
#include "DocumentMarkerController.h"
#include "DocumentQuirks.h"
#include "DocumentSecurityOrigin.h"
#include "DocumentSharedObjectPool.h"
#include "DocumentSyncData.h"
#include "DocumentTimeline.h"
#include "DocumentType.h"
#include "DragEvent.h"
#include "Editing.h"
#include "ElementAncestorIteratorInlines.h"
#include "ElementChildIteratorInlines.h"
#include "ElementCreationOptions.h"
#include "ElementIterator.h"
#include "ElementRareData.h"
#include "ElementTraversal.h"
#include "EmptyHTMLCollection.h"
#include "ExtensionStyleSheets.h"
#include "FocusEvent.h"
#include "FocusOptions.h"
#include "FontCascadeInlines.h"
#include "FontFaceSet.h"
#include "FormController.h"
#include "GCReachableRef.h"
#include "GenericCachedHTMLCollection.h"
#include "GraphicsTypes.h"
#include "HTMLAllCollection.h"
#include "HTMLAnchorElement.h"
#include "HTMLBaseElement.h"
#include "HTMLBodyElement.h"
#include "HTMLButtonElement.h"
#include "HTMLCollectionInlines.h"
#include "HTMLConstructionSite.h"
#include "HTMLDocument.h"
#include "HTMLDocumentParserFastPath.h"
#include "HTMLElementFactory.h"
#include "HTMLFormControlElement.h"
#include "HTMLFrameOwnerElement.h"
#include "HTMLHeadElement.h"
#include "HTMLHtmlElement.h"
#include "HTMLImageElement.h"
#include "HTMLInputElement.h"
#include "HTMLLinkElement.h"

#include "HTMLMetaElement.h"
#include "HTMLNameCollection.h"
#include "HTMLPictureElement.h"
#include "HTMLScriptElement.h"
#include "HTMLSelectElement.h"
#include "HTMLStyleElement.h"
#include "HTMLTitleElement.h"
#include "HTMLUnknownElement.h"
#include "HTTPHeaderNames.h"
#include "HTTPParsers.h"
#include "HashChangeEvent.h"
#include <WebCore/HighlightRegistry.h>
#include "HitTestResult.h"
#include "ImageLoader.h"
#include "ImportNodeOptions.h"
#include "IntDegrees.h"
#include "IntersectionObserver.h"
#include "KeyboardEvent.h"
#include "KeyframeEffect.h"
#include "LayoutDisallowedScope.h"
#include "LazyLoadImageObserver.h"
#include "LegacySchemeRegistry.h"
#include "FrameViewHost.h"
#include "LocalFrameViewLayoutContext.h"
#include "Logging.h"
#include "MediaQueryList.h"
#include "MediaQueryMatcher.h"
#include "MutationEvent.h"
#include "NameNodeList.h"
#include "NameValidation.h"
#include "NestingLevelIncrementer.h"
#include "NodeIterator.h"
#include "NodeRareData.h"
#include "NodeWithIndex.h"
#include "NoiseInjectionPolicy.h"
#include "OrientationNotifier.h"
#include "OwnerPermissionsPolicyData.h"
#include "PageRevealEvent.h"
#include "PageSwapEvent.h"
#include "PageTransitionEvent.h"
#include "PlatformLocale.h"
#include "PlatformScreen.h"
#include "PointerEvent.h"
#include "Position.h"
#include "ProcessingInstruction.h"
#include "PseudoClassChangeInvalidation.h"
#include "PublicSuffixStore.h"
#include "Quirks.h"
#include "RFC8941.h"
#include "Range.h"
#include "RenderBoxInlines.h"
#include "RenderChildIterator.h"
#include "RenderDescendantIterator.h"
#include "RenderElementInlines.h"
#include "RenderInline.h"
#include "RenderLayerCompositor.h"
#include "RenderLayerModelObject.h"
#include "RenderLayoutState.h"
#include "RenderLineBreak.h"
#include "RenderObjectInlines.h"
#include "RenderTreeUpdater.h"
#include "RenderView.h"
#include "RenderWidgetInlines.h"
#include "ResizeObserver.h"
#include "ResizeObserverEntry.h"
#include "ResolvedStyle.h"
#include "SVGDocument.h"
#include "SVGDocumentExtensions.h"
#include "SVGElementFactory.h"
#include "SVGElementTypeHelpers.h"
#include "SVGNames.h"
#include "SVGSVGElement.h"
#include "SVGTitleElement.h"
#include "SVGUseElement.h"
#include "ScopedEventQueue.h"
#include "ScriptDisallowedScope.h"
#include "ScriptExecutionContextInlines.h"
#include "ScrollAnimator.h"
#include "ScrollbarTheme.h"
#include "SecurityOrigin.h"
#include "SecurityOriginData.h"
#include "SecurityOriginPolicy.h"
#include "SegmentedString.h"
#include "SelectPopoverElement.h"
#include "SelectorQuery.h"
#include "SerializedNode.h"
#include "Settings.h"
#include "ShadowRoot.h"
#include "Site.h"
#include "SleepDisabler.h"

#include "StaticNodeList.h"
#include "StringCallback.h"
#include "StyleAdjuster.h"
#include "StyleColorOptions.h"
#include "StyleColorScheme.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleDocumentScope.h"
#include "StyleFontSizeFunctions.h"
#include "StyleOriginatedTimelinesController.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleProperties.h"
#include "StyleResolveForDocument.h"
#include "StyleResolver.h"
#include "StyleSheetContents.h"
#include "StyleSheetList.h"
#include "StyleTreeResolverInlines.h"
#include "StyleUpdate.h"
#include "StyleZoomPrimitivesInlines.h"
#include "TextAutoSizing.h"
#include "TextEvent.h"
#include "TextIterator.h"
#include "TextNodeTraversal.h"
#include "TouchAction.h"
#include "TransformSource.h"
#include "TreeScopeInlines.h"
#include "TreeWalker.h"
#include "TypedElementDescendantIteratorInlines.h"
#include "UserGestureIndicator.h"
#include "ValidationMessage.h"
#include "ViewTransition.h"
#include "VisibilityChangeClient.h"
#include "VisibilityState.h"
#include "VisitedLinkState.h"
#include "VisualViewport.h"
#include "WebAnimation.h"
#include "WebAnimationUtilities.h"
#include "WheelEvent.h"
#include "WindowEventLoop.h"
#include "XMLDocument.h"
#include "XMLDocumentParser.h"
#include "XMLNSNames.h"
#include "XMLNames.h"
#include <algorithm>
#include <ctime>
#include <ranges>
#include <wtf/ASCIICType.h>
#include <wtf/Assertions.h>
#include <wtf/Borrow.h>
#include <wtf/CryptographicallyRandomNumber.h>
#include <wtf/HexNumber.h>
#include <wtf/Language.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/RuntimeApplicationChecks.h>
#include <wtf/SetForScope.h>
#include <wtf/SystemTracing.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/UUID.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/StringBuffer.h>
#include <wtf/text/TextPosition.h>
#include <wtf/text/TextStream.h>

#if ENABLE(APP_HIGHLIGHTS)
#include <WebCore/AppHighlightStorage.h>
#endif

#if ENABLE(DEVICE_ORIENTATION)
#include "DeviceMotionData.h"
#include "DeviceMotionEvent.h"
#include "DeviceOrientationData.h"
#include "DeviceOrientationEvent.h"
#endif

#if ENABLE(CONTENT_CHANGE_OBSERVER)
#include "ContentChangeObserver.h"
#endif

#if PLATFORM(IOS_FAMILY)
#include "DeviceMotionClientIOS.h"
#include "DeviceMotionController.h"
#include "DeviceOrientationClientIOS.h"
#include "DeviceOrientationController.h"
#endif

#if ENABLE(IOS_GESTURE_EVENTS)
#include "GestureEvent.h"
#endif

#if ENABLE(MATHML)
#include "MathMLElementFactory.h"
#include "MathMLNames.h"
#endif

#if USE(QUICK_LOOK)
#include "QuickLook.h"
#endif

#if ENABLE(TOUCH_EVENTS)
#include "TouchEvent.h"
#endif

#if ENABLE(MODEL_ELEMENT_IMMERSIVE)
#include "DocumentImmersive.h"
#endif

#if ENABLE(THREADED_ANIMATIONS)
#include "AcceleratedEffectStackUpdater.h"
#endif

#define DOCUMENT_RELEASE_LOG(channel, fmt, ...) RELEASE_LOG(channel, "%p - [pageID=%" PRIu64 ", frameID=%" PRIu64 ", isMainFrame=%d] Document::" fmt, this, pageID() ? pageID()->toUInt64() : 0, frameID() ? frameID()->toUInt64() : 0, this->isTopDocument(), ##__VA_ARGS__)
#define DOCUMENT_RELEASE_LOG_ERROR(channel, fmt, ...) RELEASE_LOG_ERROR(channel, "%p - [pageID=%" PRIu64 ", frameID=%" PRIu64 ", isMainFrame=%d] Document::" fmt, this, pageID() ? pageID()->toUInt64() : 0, frameID() ? frameID()->toUInt64() : 0, this->isTopDocument(), ##__VA_ARGS__)


#include "RenderDocumentExtension.h"
#include "StyleDocumentExtension.h"
#include "StyleDOMServices.h"
#include <WebCore/DocumentUpdateDriver.h>
#include <wtf/HashMap.h>

namespace WebCore {
static bool serviceScrollAnimationForScrollableArea(const ScrollableArea* scrollableArea, MonotonicTime time)
{
    if (!scrollableArea)
        return false;

    if (auto* animator = scrollableArea->existingScrollAnimator())
        return animator->serviceScrollAnimation(time) == ScrollAnimationStatus::Animating;

    return false;
}
static Widget* NODELETE widgetForElement(Element* focusedElement)
{
    auto* renderer = focusedElement ? dynamicDowncast<RenderWidget>(focusedElement->renderer()) : nullptr;
    return renderer ? renderer->widget() : nullptr;
}
class RenderDocumentUpdateDriver final : public DocumentUpdateDriver {
public:
    explicit RenderDocumentUpdateDriver(Document& document) : m_document(document) { }
    using ResolveStyleType = Document::ResolveStyleType;
    using UpdateLayoutResult = Document::UpdateLayoutResult;
    void scheduleFullStyleRebuild() final;
    void updateRenderTree(std::unique_ptr<Style::Update>&& styleUpdate) final;
    void applyRenderTreeUpdate(std::unique_ptr<Style::Update>&&, Style::StyleInvalidationClient&);
    void resolveStyle(Document::ResolveStyleType type = Document::ResolveStyleType::Normal) final;
    void updateTextRenderer(Text& text, unsigned offsetOfReplacedText, unsigned lengthOfReplacedText) final;
    void updateSVGRenderer(Element& svgElement, SVGRendererUpdateType kind) final;
    bool updateStyleIfNeeded() final;
    bool updateStyleIfNeededIgnoringPendingStylesheets() final;
    auto updateLayoutIgnorePendingStylesheets(OptionSet<LayoutOptions> layoutOptions, const Element* context) -> Document::UpdateLayoutResult final;
    auto updateLayout(OptionSet<LayoutOptions> layoutOptions, const Element* context) -> Document::UpdateLayoutResult final;
    ComputedStyleHandle styleForElementIgnoringPendingStylesheets(Element& element, const Style::ComputedStyle* parentStyleArg, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier) final;
    bool updateLayoutIfDimensionsOutOfDate(Element& element, OptionSet<DimensionsCheck> dimensionsCheck, OptionSet<LayoutOptions> layoutOptions) final;
    void createRenderTree() final;
    void destroyRenderTree() final;
    bool isPageBoxVisible(int pageIndex) final;
    void pageSizeAndMarginsInPixels(int pageIndex, IntSize& pageSize, int& marginTop, int& marginRight, int& marginBottom, int& marginLeft) final;
    bool isLayoutPending() const final;
    bool usesStyleBasedEditability() const final;

    void invalidateScrollbars() final;
    void updateEventRegions() final;
    void updateAccessibilityObjectRegions() final;
    void invalidateEventRegionsForFrame(HTMLFrameOwnerElement& element) final;
    void convertAbsoluteToClientQuads(Vector<FloatQuad>& quads, const Style::ComputedStyle& style) final;
    void convertAbsoluteToClientRects(Vector<FloatRect>& rects, const Style::ComputedStyle& style) final;
    void convertAbsoluteToClientRect(FloatRect& rect, const Style::ComputedStyle& style) final;
    CompositeOperator compositeOperatorForBackgroundColor(const Color& color, const RenderElement& renderer) const final;
    void updateMainArticleElementAfterLayout() final;
    bool hitTest(const HitTestRequest& request, const HitTestLocation& location, HitTestResult& result) final;
    Document::RegionFixedPair absoluteRegionForWheelEventTargets() final;
    RefPtr<CaretPosition> caretPositionFromPoint(double x, double y, CaretPositionFromPointOptions options) final;
    void containIntrinsicSizeChanged(const Vector<Ref<ResizeObserverEntry>>& entries, ResizeObserver& observer) final
    {
    for (auto& entry : entries) {
        if (RefPtr target = entry->target()) {
            if (!target->isConnected()) {
                observer.unobserve(*target);
                target->clearLastRememberedLogicalWidth();
                target->clearLastRememberedLogicalHeight();
                continue;
            }

            CheckedPtr box = target->renderBox();
            if (!box) {
                observer.unobserve(*target);
                continue;
            }
            ASSERT(!isSkippedContentRoot(*box));
            ASSERT(box->style().containIntrinsicWidth().hasAuto() || box->style().containIntrinsicHeight().hasAuto());

            auto contentBoxSize = entry->contentBoxSize().at(0);
            if (box->style().logicalContainIntrinsicWidth().hasAuto()) {
                auto adjustedWidth = LayoutUnit { Style::applyZoom(contentBoxSize->inlineSize(), box->style()) };
                target->setLastRememberedLogicalWidth(adjustedWidth);
            }

            if (box->style().logicalContainIntrinsicHeight().hasAuto()) {
                auto adjustedHeight = LayoutUnit { Style::applyZoom(contentBoxSize->blockSize(), box->style()) };
                target->setLastRememberedLogicalHeight(adjustedHeight);
            }
        }
    }
    }
    void freezeActiveChain(Element& element) final;
    bool hitTest(const HitTestRequest& request, HitTestResult& result) final;
    Variant<Document::SkipTransition, Vector<AtomString>> resolveViewTransitionRule() final;
    void setVisuallyOrdered() final
    {
if (auto* view = renderViewOf(m_document)) view->mutableStyle().setRTLOrdering(Order::Visual);
    }
    void parsingDidFinish() final
    {
if (RefPtr view = m_document.frameView(); view && !view->needsLayout()) view->host().fireLayoutRelatedMilestonesIfNeeded();
    }
    bool isVisuallyNonEmpty() const final
    {
auto* view = m_document.frameView(); return !view || view->isVisuallyNonEmpty();
    }
    bool hasEverPainted() const final
    {
auto* view = m_document.frameView(); return view && view->hasEverPainted();
    }
    void setElementFocus(Element* element, bool focused) final
    {
if (RefPtr view = m_document.frameView()) {
    RefPtr widget = widgetForElement(element);
    if (focused && widget) { m_document.updateLayout(); widget = widgetForElement(element); }
    if (widget) widget->setFocus(focused);
    else if (!focused) view->setFocus(false);
    else if (RefPtr currentView = m_document.frameView()) currentView->setFocus(true);
}
    }
    void documentWillBecomeInactive() final
    {
ASSERT_IMPLIES(m_document.renderView(), m_document.frameView());
if (RefPtr view = m_document.frameView()) view->host().setIsInWindow(false);
    }
    void viewTransitionStateChanged(bool active) final
    {
if (CheckedPtr view = renderViewOf(m_document)) {
    if (active) view->compositor().enableCompositingMode();
    else view->layer()->setNeedsCompositingConfigurationUpdate();
}
    }
    void suppressRenderingForViewTransition(bool suppressed) final
    {
if (CheckedPtr view = renderViewOf(m_document)) view->compositor().setRenderingIsSuppressed(suppressed);
    }
    void serviceScrollAnimations() final
    {
    // Service user scroll animations before scroll event dispatch.
    if (RefPtr frameView = m_document.frameView()) {
        MonotonicTime now = MonotonicTime::now();
        bool scrollAnimationsInProgress = serviceScrollAnimationForScrollableArea(frameView.get(), now);
        HashSet<CheckedPtr<ScrollableArea>> scrollableAreasToUpdate;
        if (auto userScrollableAreas = frameView->scrollableAreas()) {
            for (CheckedRef area : *userScrollableAreas)
                scrollableAreasToUpdate.add(CheckedPtr<ScrollableArea>(area));
        }

        if (auto nonUserScrollableAreas = frameView->scrollableAreasForAnimatedScroll()) {
            for (CheckedRef area : *nonUserScrollableAreas)
                scrollableAreasToUpdate.add(CheckedPtr<ScrollableArea>(area));
        }
        for (auto& scrollableArea : scrollableAreasToUpdate) {
            if (serviceScrollAnimationForScrollableArea(scrollableArea.get(), now))
                scrollAnimationsInProgress = true;
        }
        if (scrollAnimationsInProgress)
            protect(m_document.pageHost())->scheduleRenderingUpdate({ RenderingUpdateStep::Scroll });

        frameView->adjustScrollAnchoringPositionForScrollableAreas();
    }

    }
    uint32_t willDispatchScrollEvent(Node& target) final
    {
WeakPtr<ScrollableArea> area;
if (RefPtr view = m_document.frameView()) area = view->scrollableAreaForNode(downcast<ContainerNode>(target));
if (!area) return 0;
area->willDispatchScrollEvent();
auto token = ++m_nextScrollToken;
m_scrollEvents.add(token, WTF::move(area));
return token;
    }
    void didDispatchScrollEvent(uint32_t token) final
    {
if (!token) return;
auto area = m_scrollEvents.take(token);
if (area) area->didDispatchScrollEvent();
    }
    void updateQuirksMode() final
    {
        if (CheckedPtr view = renderViewOf(m_document))
            view->updateQuirksMode();
    }
    void repaintView() final
    {
        if (CheckedPtr view = renderViewOf(m_document))
            view->repaintViewAndCompositedLayers();
    }
    LayoutRect absoluteEventHandlerBounds(bool& fixed) final
    {
        fixed = false;
        if (CheckedPtr view = renderViewOf(m_document))
            return view->documentRect();
        return { };
    }
    bool needsLayout() const final
    {
        return m_document.frameView() && m_document.frameView()->needsLayout();
    }
    void invalidateEventListenerRegions() final;
    void resetPendingRenderTreeUpdate() final { RenderDocumentExtension::ensure(m_document).pendingRenderTreeUpdate = { }; }
    bool hasPendingRenderTreeUpdate() const final { return RenderDocumentExtension::ensure(m_document).pendingRenderTreeUpdate != nullptr; }
    bool postResolutionCallbacksAreSuspended() const final { return Style::postResolutionCallbacksAreSuspended(); }
    PostResolutionToken suspendPostResolutionCallbacks(bool drain) final
    {
        auto token = ++m_nextToken;
        m_callbacks.add(token, makeUniqueWithoutFastMallocCheck<Style::PostResolutionCallbackDisabler>(m_document, drain ? Style::PostResolutionCallbackDisabler::DrainCallbacks::Yes : Style::PostResolutionCallbackDisabler::DrainCallbacks::No));
        return token;
    }
    void resumePostResolutionCallbacks(PostResolutionToken token) final { m_callbacks.remove(token); }
    void deprecatedQueuePostResolutionCallback(Function<void()>&& callback) final { Style::deprecatedQueuePostResolutionCallback(WTF::move(callback)); }
private:
    Style::Update& ensurePendingRenderTreeUpdate();
    Document& m_document;
    uint32_t m_nextScrollToken { 0 };
    HashMap<uint32_t, WeakPtr<ScrollableArea>> m_scrollEvents;
    PostResolutionToken m_nextToken { 0 };
    HashMap<PostResolutionToken, std::unique_ptr<Style::PostResolutionCallbackDisabler>> m_callbacks;
};
static RenderElement* rootForSkippedLayout(RenderElement& rootCandidate)
{
    auto skippedSubtreeRoot = [&] (auto& skippedRootOrSkippedContent) -> RenderElement* {
        if (auto* renderBox = dynamicDowncast<RenderBox>(skippedRootOrSkippedContent); renderBox && isSkippedContentRoot(*renderBox))
            return renderBox;
        for (auto* ancestor = skippedRootOrSkippedContent.containingBlock(); ancestor; ancestor = ancestor->containingBlock()) {
            if (isSkippedContentRoot(*ancestor))
                return ancestor;
        }
        return &skippedRootOrSkippedContent.view();
    };
    return skippedSubtreeRoot(rootCandidate);
}
void RenderDocumentUpdateDriver::scheduleFullStyleRebuild()
{
    auto& document = m_document;
    document.m_needsFullStyleRebuild = true;
    document.scheduleStyleRecalc();
}

void RenderDocumentUpdateDriver::updateRenderTree(std::unique_ptr<Style::Update>&& styleUpdate)
{
    // Outside a resolution session the update's actions go through the document's own services.
    applyRenderTreeUpdate(WTF::move(styleUpdate), Style::documentStyleServices(m_document));
}

void RenderDocumentUpdateDriver::applyRenderTreeUpdate(std::unique_ptr<Style::Update>&& styleUpdate, Style::StyleInvalidationClient& client)
{
    auto& document = m_document;
    ASSERT(!document.inRenderTreeUpdate());

    Style::PostResolutionCallbackDisabler callbackDisabler(document);
    {
        SetForScope inRenderTreeUpdate(document.m_inRenderTreeUpdate, true);
        {
            RenderTreeUpdater updater(document, callbackDisabler, client);
            updater.commit(WTF::move(styleUpdate));
        }
    }
}

void RenderDocumentUpdateDriver::resolveStyle(Document::ResolveStyleType type)
{
    auto& document = m_document;
    auto& renderState = RenderDocumentExtension::ensure(document);
    auto& styleState = StyleDocumentExtension::ensure(document);
    ScriptDisallowedScope::InMainThread scriptDisallowedScope;

    ASSERT(!document.frameView() || !document.frameView()->isPainting());

    // NOTE: XSL code seems to be the only client stumbling in here without a RenderView.
    if (!renderState.renderView)
        return;

    Ref frameView = *document.frameView();

    if (isInWebProcess()) {
        RELEASE_ASSERT(!frameView->isPainting());
        RELEASE_ASSERT(!document.m_inStyleRecalc);
    } else {
        if (frameView->isPainting())
            return;
        if (document.m_inStyleRecalc)
            return;
    }

    TraceScope tracingScope(StyleRecalcStart, StyleRecalcEnd);

    RenderView::RepaintRegionAccumulator repaintRegionAccumulator(renderViewOf(document));

    // FIXME: We should update style on our ancestor chain before proceeding, however doing so at
    // the time this comment was originally written caused several tests to crash.

    // FIXME: Do this user agent shadow tree update per tree scope.
    for (auto& element : copyToVectorOf<Ref<Element>>(document.m_elementsWithPendingUserAgentShadowTreeUpdates))
        element->updateUserAgentShadowTree();

    Style::documentScope(document).flushPendingUpdate();
    frameView->willRecalcStyle();

    bool updatedCompositingLayers = false;
    {
        Style::PostResolutionCallbackDisabler disabler(document);
        WidgetHierarchyUpdatesSuspensionScope suspendWidgetHierarchyUpdates;

        document.m_inStyleRecalc = true;

        if (document.m_needsFullStyleRebuild)
            type = Document::ResolveStyleType::Rebuild;

        if (type == Document::ResolveStyleType::Rebuild) {
            // This may get set again during style resolve.
            document.m_hasNodesWithMissingStyle = false;

            auto newStyle = StyleCompose::StylePipeline::resolveDocumentStyle(document);

            auto documentChanges = styleState.initialContainingBlockStyle ? Style::determineChanges(newStyle, *styleState.initialContainingBlockStyle.get()) : Style::Change::Renderer;
            if (documentChanges) {
                styleState.initialContainingBlockStyle = ComputedStyleHandle(Style::ComputedStyle::clonePtr(newStyle).release());
                // The used style may end up differing from the computed style due to propagation of properties from elements.
                renderViewOf(document)->setStyle(WTF::move(newStyle));
            }

            if (RefPtr documentElement = document.documentElement())
                documentElement->invalidateStyleForSubtree();
        }

        // Size media queries are affected by zoom which is read from root style set in resolveDocumentStyle above.
        Style::documentScope(document).evaluateMediaQueriesForViewportChange();

        {
            // The interleaving of resolution, render tree application and layout is the compose pipeline's; this
            // driver supplies the steps that touch the document's private lifecycle state.
            struct Host final : StyleCompose::StylePipeline::Host {
                Host(RenderDocumentUpdateDriver& driver, Document& document, LocalFrameViewBase& frameView)
                    : driver(driver)
                    , document(document)
                    , frameView(frameView)
                {
                }

                void applyInterleavedUpdate(std::unique_ptr<Style::Update>&& styleUpdate, Style::StyleInvalidationClient& client) final
                {
                    SetForScope interleavedLayoutScope(document.m_isInStyleInterleavedLayout, true);

                    driver.applyRenderTreeUpdate(WTF::move(styleUpdate), client);

                    if (frameView.layoutContext().needsLayout())
                        frameView.layoutContext().interleavedLayout();
                }

                void styleResolutionDidComplete(unsigned updateSize) final
                {
                    document.m_lastStyleUpdateSizeForTesting = updateSize;

                    document.setHasValidStyle();
                    document.clearChildNeedsStyleRecalc();
                    document.unscheduleStyleRecalc();

                    document.m_inStyleRecalc = false;

                    if (RefPtr fontLoader = document.m_fontLoader.get())
                        fontLoader->loadPendingFonts();
                }

                void applyFinalUpdate(std::unique_ptr<Style::Update>&& styleUpdate, Style::StyleInvalidationClient& client) final
                {
                    driver.applyRenderTreeUpdate(WTF::move(styleUpdate), client);
                    frameView.styleAndRenderTreeDidChange();
                }

                RenderDocumentUpdateDriver& driver;
                Document& document;
                LocalFrameViewBase& frameView;
            } host(*this, document, frameView.get());

            StyleCompose::StylePipeline::resolveTree(document, WTF::move(renderState.pendingRenderTreeUpdate), host);
        }

        updatedCompositingLayers = frameView->layoutContext().updateCompositingLayersAfterStyleChange();

        if (renderState.renderView->needsLayout())
            frameView->layoutContext().scheduleLayout();

        ++document.m_styleRecalcCount;
        // FIXME: Assert ASSERT(!needsStyleRecalc()) here. fast/events/media-element-focus-tab.html hits this assertion.
    }

    // Some animated images may now be inside the viewport due to style recalc,
    // resume them if necessary if there is no layout pending. Otherwise, we'll
    // check if they need to be resumed after layout.
    if (updatedCompositingLayers && !frameView->needsLayout())
        frameView->viewportContentsChanged();

#if ENABLE(DARK_MODE_CSS)
    frameView->updateBaseBackgroundColorIfNecessary();
#endif

    DOMLayerRegistry::animation().documentDidResolveStyle(document);
}

void RenderDocumentUpdateDriver::updateTextRenderer(Text& text, unsigned offsetOfReplacedText, unsigned lengthOfReplacedText)
{
    auto& document = m_document;
    if (!document.hasLivingRenderTree())
        return;

    ensurePendingRenderTreeUpdate().addText(text, { offsetOfReplacedText, lengthOfReplacedText, std::nullopt });
}

void RenderDocumentUpdateDriver::updateSVGRenderer(Element& svgElement, SVGRendererUpdateType kind)
{
    auto& element = downcast<SVGElement>(svgElement);
    auto& document = m_document;
    if (!document.hasLivingRenderTree())
        return;

    // TransformAttributeOnly bypasses Style::Update so it does not flip needsStyleRecalc()
    // true and force a resolveStyle pass every animation frame.
    if (kind == SVGRendererUpdateType::TransformAttributeOnly) {
        if (CheckedPtr layerRenderer = dynamicDowncast<RenderLayerModelObject>(element.renderer())) {
            // A transform attribute crossing the identity boundary flips requiresLayer() for a
            // transformable container, and layers are only created or destroyed in styleDidChange, so
            // route the crossing through a style recalc, but only when really necessary.
            if (layerRenderer->svgTransformAttributeChangeInducesLayerComposition()) {
                element.invalidateStyleAndLayerComposition();
                return;
            }
            if (RefPtr frameView = document.frameView())
                frameView->layoutContext().addPendingSVGTransformAttributeUpdate(*layerRenderer);
        }
        return;
    }

    ensurePendingRenderTreeUpdate().addSVGRendererUpdate(element);
}

bool RenderDocumentUpdateDriver::updateStyleIfNeeded()
{
    auto& document = m_document;
    ScriptDisallowedScope::InMainThread scriptDisallowedScope;

    if (document.isInStyleInterleavedLayoutForSelfOrAncestor())
        return false;

    RefPtr frameView = document.frameView();
    {
        ASSERT(document.isMainThread());
        ASSERT(!frameView || !frameView->isPainting());

        if (!frameView || frameView->layoutContext().isInRenderTreeLayout())
            return false;

        Style::documentScope(document).flushPendingUpdate();

        if (!document.needsStyleRecalc())
            return false;
    }

#if ENABLE(CONTENT_CHANGE_OBSERVER)
    ContentChangeObserver::StyleRecalcScope observingScope(document);
#endif
    resolveStyle();
    return true;
}

bool RenderDocumentUpdateDriver::updateStyleIfNeededIgnoringPendingStylesheets()
{
    auto& document = m_document;
    bool oldIgnore = document.m_ignorePendingStylesheets;
    document.m_ignorePendingStylesheets = true;
    // FIXME: This should just invalidate elements with missing styles.
    if (document.m_hasNodesWithMissingStyle)
        scheduleFullStyleRebuild();

    document.updateRelevancyOfContentVisibilityElements();

    bool result = updateStyleIfNeeded();

    document.m_ignorePendingStylesheets = oldIgnore;
    return result;
}

auto RenderDocumentUpdateDriver::updateLayoutIgnorePendingStylesheets(OptionSet<LayoutOptions> layoutOptions, const Element* context) -> Document::UpdateLayoutResult
{
    auto& document = m_document;
    layoutOptions.add(LayoutOptions::IgnorePendingStylesheets);
    return updateLayout(layoutOptions, context);
}

auto RenderDocumentUpdateDriver::updateLayout(OptionSet<LayoutOptions> layoutOptions, const Element* context) -> Document::UpdateLayoutResult
{
    auto& document = m_document;
    bool oldIgnore = document.m_ignorePendingStylesheets;

    if (layoutOptions.contains(LayoutOptions::IgnorePendingStylesheets)) {
        if (!document.haveStylesheetsLoaded()) {
            document.m_ignorePendingStylesheets = true;
            // FIXME: This should just invalidate elements with missing styles.
            if (document.m_hasNodesWithMissingStyle)
                scheduleFullStyleRebuild();
        }

        if (!layoutOptions.containsAny({ LayoutOptions::TreatContentVisibilityAutoAsVisible, LayoutOptions::TreatRevealedWhenFoundAsVisible })
            && document.updateRelevancyOfContentVisibilityElements(Document::UpdateLayoutIfContentVisibilityChanged::No) == DidUpdateAnyContentRelevancy::Yes) {
            document.m_ignorePendingStylesheets = oldIgnore;
            return updateLayout(layoutOptions, context);
        }
    }

    ASSERT(document.isMainThread());

    RefPtr frameView = document.frameView();
    if (frameView && frameView->layoutContext().isInRenderTreeLayout()) {
        // View layout should not be re-entrant.
        ASSERT_NOT_REACHED();
        return Document::UpdateLayoutResult::NoChange;
    }

    Document::UpdateLayoutResult result = Document::UpdateLayoutResult::NoChange;

    {
        RenderView::RepaintRegionAccumulator repaintRegionAccumulator(renderViewOf(document));
        ScriptDisallowedScope::InMainThread scriptDisallowedScope;

        if (!layoutOptions.contains(LayoutOptions::DoNotLayoutAncestorDocuments)) {
            if (document.ownerElement() && protect(document.ownerElement()->document())->updateLayout(layoutOptions, context) == Document::UpdateLayoutResult::ChangesDone)
                result = Document::UpdateLayoutResult::ChangesDone;
        }

        if (updateStyleIfNeeded())
            result = Document::UpdateLayoutResult::ChangesDone;

        // LBSE: drain queued transform-attribute updates after style recalc so updateLayerTransform
        // sees post-style geometry and re-enqueues from style callbacks land in this pass.
        if (frameView)
            frameView->layoutContext().flushPendingSVGTransformAttributeUpdatesIfNeeded();

        StackStats::LayoutCheckPoint layoutCheckPoint;

        if (frameView && renderViewOf(document)) {

            CheckedRef layoutContext = frameView->layoutContext();
            auto runForcedLayoutOnSkippedContentIfNeeded = [&] {
                if (!layoutOptions.containsAny({ LayoutOptions::TreatContentVisibilityHiddenAsVisible, LayoutOptions::TreatContentVisibilityAutoAsVisible, LayoutOptions::TreatRevealedWhenFoundAsVisible }))
                    return false;

                if (context && (!context->renderer() || !context->renderer()->style().isSkippedRootOrSkippedContent()))
                    return false;

                if (CheckedPtr rootForLayout = rootForSkippedLayout(context ? *context->renderer() : *renderViewOf(document))) {

                    auto markRendererDirtyIfNeeded = [&](auto& renderer) {
                        auto everhadLayoutAndWasSkippedDuringLast = renderer.wasSkippedDuringLastLayoutDueToContentVisibility();
                        // Never had layout or was skipped at the last one (or marked dirty since the last layout, but not self needs layout which is required to "refresh" stale content).
                        if (!everhadLayoutAndWasSkippedDuringLast || *everhadLayoutAndWasSkippedDuringLast || (renderer.needsLayout() && !renderer.selfNeedsLayout()))
                            renderer.setNeedsLayout();
                        return renderer.needsLayout();
                    };

                    auto isSkippedContentStale = markRendererDirtyIfNeeded(*rootForLayout);
                    if (layoutOptions.contains(LayoutOptions::TreatContentVisibilityHiddenAsVisible)) {
                        for (CheckedRef descendant : descendantsOfType<RenderObject>(*rootForLayout))
                            isSkippedContentStale |= markRendererDirtyIfNeeded(descendant.get());
                    } else if (layoutOptions.contains(LayoutOptions::TreatContentVisibilityAutoAsVisible) || layoutOptions.contains(LayoutOptions::TreatRevealedWhenFoundAsVisible)) {
                        for (CheckedRef descendant : descendantsOfType<RenderObject>(*rootForLayout)) {
                            // FIXME: While 'c-v: auto' is used 'hidden' inside 'c-v: hidden' we could entirly skip hidden subtrees here.
                            auto shouldLayoutSkippedContent = (layoutOptions.contains(LayoutOptions::TreatContentVisibilityAutoAsVisible) && descendant->style().usedContentVisibility() == ContentVisibility::Auto)
                                || (layoutOptions.contains(LayoutOptions::TreatRevealedWhenFoundAsVisible) && descendant->style().autoRevealsWhenFound());

                            if (shouldLayoutSkippedContent)
                                isSkippedContentStale |= markRendererDirtyIfNeeded(descendant.get());
                        }
                    }

                    if (!isSkippedContentStale)
                        return false;
                } else {
                    ASSERT_NOT_REACHED();
                    return false;
                }

                auto overrideTypes = [&] {
                    auto types = OptionSet<ContentVisibilityOverrideScope::OverrideType> { };

                    if (layoutOptions.contains(LayoutOptions::TreatContentVisibilityHiddenAsVisible))
                        types.add(ContentVisibilityOverrideScope::OverrideType::Hidden);
                    if (layoutOptions.contains(LayoutOptions::TreatContentVisibilityAutoAsVisible))
                        types.add(ContentVisibilityOverrideScope::OverrideType::Auto);
                    if (layoutOptions.contains(LayoutOptions::TreatRevealedWhenFoundAsVisible))
                        types.add(ContentVisibilityOverrideScope::OverrideType::RevealedWhenFound);
                    return types;
                };
                auto contentVisibilityOverrideScope = ContentVisibilityOverrideScope { layoutContext, overrideTypes() };
                layoutContext->layout(layoutOptions.contains(LayoutOptions::CanDeferUpdateLayerPositions));
                return true;
            };

            auto didRunLayout = runForcedLayoutOnSkippedContentIfNeeded();
            if (!didRunLayout && layoutContext->needsLayout(layoutOptions)) {
                layoutContext->layout(layoutOptions.contains(LayoutOptions::CanDeferUpdateLayerPositions));
                didRunLayout = true;
            }

            result = didRunLayout ? Document::UpdateLayoutResult::ChangesDone : result;

            if (layoutOptions.contains(LayoutOptions::UpdateCompositingLayers) && layoutContext->updateCompositingLayersAfterLayoutIfNeeded())
                result = Document::UpdateLayoutResult::ChangesDone;
        }
    }

    if (layoutOptions.contains(LayoutOptions::RunPostLayoutTasksSynchronously) && document.frameView())
        protect(document.frameView())->flushAnyPendingPostLayoutTasks();

    document.m_ignorePendingStylesheets = oldIgnore;
    return result;
}

ComputedStyleHandle RenderDocumentUpdateDriver::styleForElementIgnoringPendingStylesheets(Element& element, const Style::ComputedStyle* parentStyleArg, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    auto& document = m_document;
    ASSERT(&element.document() == &document);
    ASSERT(!element.isPseudoElement() || !pseudoElementIdentifier);
    ASSERT(!pseudoElementIdentifier || parentStyleArg);
    ASSERT(Style::postResolutionCallbacksAreSuspended());

    std::optional<Style::ComputedStyle> updatedDocumentStyle;
    CheckedPtr parentStyle = parentStyleArg;
    if (!parentStyle && document.m_needsFullStyleRebuild && document.hasLivingRenderTree()) {
        updatedDocumentStyle.emplace(StyleCompose::StylePipeline::resolveDocumentStyle(document));
        parentStyle = &*updatedDocumentStyle;
    }

    SetForScope change(document.m_ignorePendingStylesheets, true);
    Ref resolver = element.styleResolver();

    auto elementStyle = resolver->styleForElement(element, { parentStyle.get() });
    if (pseudoElementIdentifier) {
        auto type = pseudoElementIdentifier->type;
        if ((type == PseudoElementType::FirstLetter || type == PseudoElementType::FirstLine) && elementStyle.style && !Style::supportsFirstLineAndLetterPseudoElement(*elementStyle.style))
            return { };

        auto style = resolver->styleForPseudoElement(element, { *pseudoElementIdentifier }, { parentStyle.get() });
        if (!style)
            return { };
        return ComputedStyleHandle(style->style.release());
    }

    if (elementStyle.relations) {
        Style::Update emptyUpdate(document);
        Style::commitRelations(WTF::move(elementStyle.relations), [&emptyUpdate](Element& target) { return emptyUpdate.elementStyle(target); });
    }

    return ComputedStyleHandle(elementStyle.style.release());
}

bool RenderDocumentUpdateDriver::updateLayoutIfDimensionsOutOfDate(Element& element, OptionSet<DimensionsCheck> dimensionsCheck, OptionSet<LayoutOptions> layoutOptions)
{
    auto& document = m_document;
    ASSERT(document.isMainThread());

    // If the stylesheets haven't loaded, just give up and do a full layout ignoring pending stylesheets.
    if (!document.haveStylesheetsLoaded()) {
        updateLayoutIgnorePendingStylesheets(layoutOptions, &element);
        return true;
    }

    // Check for re-entrancy and assert (same code that is in updateLayout()).
    RefPtr frameView = document.frameView();

    // LBSE: drain before the re-entrancy early-return so re-entrant geometry queries see
    // the fresh layer transform.
    if (frameView)
        frameView->layoutContext().flushPendingSVGTransformAttributeUpdatesIfNeeded();

    if (frameView && frameView->layoutContext().isInRenderTreeLayout()) {
        // View layout should not be re-entrant.
        ASSERT_NOT_REACHED();
        return true;
    }

    RenderView::RepaintRegionAccumulator repaintRegionAccumulator(renderViewOf(document));

    // Mimic the structure of updateLayout(), but at each step, see if we have been forced into doing a full layout.
    if (RefPtr owner = document.ownerElement()) {
        if (protect(owner->document())->updateLayoutIfDimensionsOutOfDate(*owner)) {
            updateLayout(layoutOptions, &element);
            return true;
        }
    }

    document.updateRelevancyOfContentVisibilityElements();

    updateStyleIfNeeded();

    // LBSE: drain queued transform-attribute updates after style recalc so updateLayerTransform
    // sees post-style geometry, and re-enqueues from style callbacks land here.
    if (frameView)
        frameView->layoutContext().flushPendingSVGTransformAttributeUpdatesIfNeeded();

    if (layoutOptions.containsAll({ LayoutOptions::TreatContentVisibilityHiddenAsVisible, LayoutOptions::TreatContentVisibilityAutoAsVisible })) {
        if (CheckedPtr renderer = element.renderer(); renderer &&  renderer->style().isSkippedRootOrSkippedContent()) {
            if (auto wasSkippedDuringLastLayout = renderer->wasSkippedDuringLastLayoutDueToContentVisibility()) {
                if (*wasSkippedDuringLastLayout)
                    renderer->setNeedsLayout();
            }
        }
    }

    if (!element.renderer() || !frameView->layoutContext().needsLayout()) {
        // Tree is clean, we don't need to walk the ancestor chain to figure out whether we have a sufficiently clean subtree.
        return false;
    }

    // If the renderer needs layout for any reason other than simplified (updating overflow), give up.
    // Also, turn off this optimization for input elements with shadow content.
    bool requireFullLayout = is<HTMLInputElement>(element);
    {
        CheckedPtr renderer = element.renderer();
        if (renderer->selfNeedsLayout() || renderer->normalChildNeedsLayout() || renderer->outOfFlowChildNeedsLayout() || renderer->needsOutOfFlowMovementLayout())
            requireFullLayout = true;
        if (renderer->needsSimplifiedNormalFlowLayout()) {
            if (!dimensionsCheck.contains(DimensionsCheck::IgnoreOverflow))
                requireFullLayout = true;
            else if (CheckedPtr block = dynamicDowncast<RenderBlock>(*renderer); !dimensionsCheck.contains(DimensionsCheck::IgnoreOverflow) || !block || !block->canPerformSimplifiedLayout())
                requireFullLayout = true;
        }
    }

    if (!requireFullLayout) {
        CheckedPtr<RenderBox> previousBox;
        CheckedPtr<RenderBox> currentBox;

        CheckedPtr renderer = element.renderer();

        bool isVertical = !renderer->isHorizontalWritingMode();
        bool checkingLogicalWidth = (dimensionsCheck.contains(DimensionsCheck::Width) && !isVertical) || (dimensionsCheck.contains(DimensionsCheck::Height) && isVertical);
        bool checkingLogicalHeight = (dimensionsCheck.contains(DimensionsCheck::Height) && !isVertical) || (dimensionsCheck.contains(DimensionsCheck::Width) && isVertical);

        // Check our containing block chain. If anything in the chain needs a layout, then require a full layout.
        for (CheckedPtr currentRenderer = renderer; currentRenderer && !currentRenderer->isRenderView(); currentRenderer = currentRenderer->container()) {

            if (currentRenderer->style().containerType().hasSizeContainment()) {
                requireFullLayout = true;
                break;
            }

            if (dimensionsCheck.containsAny({ DimensionsCheck::Left, DimensionsCheck::Top }) && currentRenderer->needsOutOfFlowMovementLayout()) {
                requireFullLayout = true;
                break;
            }

            // If a renderer needs layout for itself then require a full layout.
            if (currentRenderer->selfNeedsLayout()) {
                requireFullLayout = true;
                break;
            }

            // Require the entire container chain to be boxes or SVG or inline box in block-inline-inline case.
            if (is<RenderInline>(*currentRenderer) && currentBox && currentBox->isBlockLevelBox())
                continue;

            if (!currentRenderer->isSVGRenderer()) {
                CheckedPtr currentRendererBox = dynamicDowncast<RenderBox>(*currentRenderer);
                if (!currentRendererBox) {
                    requireFullLayout = true;
                    break;
                }

                previousBox = std::exchange(currentBox, WTF::move(currentRendererBox));

                if (dimensionsCheck.containsAny({ DimensionsCheck::Left, DimensionsCheck::Top }) && currentRenderer->normalChildNeedsLayout()) {
                    requireFullLayout = true;
                    break;
                }

                // If a box has changed children and sizes its width to
                // its content, then require a full layout.
                if (checkingLogicalWidth && currentBox->needsLayout() && currentBox->sizesLogicalWidthToFitContent()) {
                    requireFullLayout = true;
                    break;
                }

                // If a block contains floats and the child's height isn't specified, then
                // give up also, since our height could end up being influenced by the floats.
                if (checkingLogicalHeight) {
                    if (CheckedPtr currentBlockFlow = dynamicDowncast<RenderBlockFlow>(*currentBox)) {
                        if (currentBlockFlow->containsFloats() && previousBox && !previousBox->isFloatingOrOutOfFlowPositioned()) {
                            requireFullLayout = true;
                            break;
                        }
                    }
                }

                if (!currentBox->isRenderBlockFlow() || currentBox->enclosingFragmentedFlow() || currentBox->isWritingModeRoot()) {
                    // FIXME: For now require only block flows all the way back to the root. This limits the optimization
                    // for now, and we'll expand it in future patches to apply to more and more scenarios.
                    // Disallow columns from having the optimization.
                    // Give up if the writing mode changes at all in the containing block chain.
                    requireFullLayout = true;
                    break;
                }
            }

            if (currentRenderer == frameView->layoutContext().subtreeLayoutRoot())
                break;
        }
    }

    StackStats::LayoutCheckPoint layoutCheckPoint;

    // Only do a layout if changes have occurred that make it necessary.
    if (requireFullLayout)
        updateLayout(layoutOptions, &element);

    return requireFullLayout;
}

void RenderDocumentUpdateDriver::createRenderTree()
{
    auto& document = m_document;
    auto& renderState = RenderDocumentExtension::ensure(document);
    ASSERT(!document.renderView());
    ASSERT(document.m_backForwardCacheState != Document::InBackForwardCache);

    if (document.m_isNonRenderedPlaceholder)
        return;

    // FIXME: It would be better if we could pass the resolved document style directly here.
    renderState.renderView = createRenderer<RenderView>(document, Style::ComputedStyle::create());
    auto* renderView = renderState.renderView.get();
    document.Node::setRenderer(renderView);

    renderView->setIsInWindow(true);

    resolveStyle(Document::ResolveStyleType::Rebuild);

#if PLATFORM(MAC)
    if (CheckedPtr cache = document.axSink())
        cache->onDocumentRenderTreeCreation(document);
#endif // PLATFORM(MAC)
}

void RenderDocumentUpdateDriver::destroyRenderTree()
{
    auto& document = m_document;
    auto& renderState = RenderDocumentExtension::ensure(document);
    auto& styleState = StyleDocumentExtension::ensure(document);
    ASSERT(document.hasLivingRenderTree());
    ASSERT(document.boundHostIfCurrentDocument());
    ASSERT(document.host());

    // Prevent Widget tree changes from committing until the RenderView is dead and gone.
    WidgetHierarchyUpdatesSuspensionScope suspendWidgetHierarchyUpdates;

    SetForScope change(document.m_renderTreeBeingDestroyed, true);

    if (document.isTopDocument())
        document.clearAXObjectCache();

    document.documentWillBecomeInactive();

    if (RefPtr view = document.frameView())
        view->willDestroyRenderTree();

    renderState.pendingRenderTreeUpdate = { };
    styleState.initialContainingBlockStyle = { };

    if (RefPtr documentElement = document.m_documentElement)
        RenderTreeUpdater::tearDownRenderers(*documentElement);

    document.clearChildNeedsStyleRecalc();

    document.unscheduleStyleRecalc();

    // FIXME: RenderObject::frameView() uses m_renderView and we can't null it before destruction is completed
    {
        RenderTreeBuilder builder(*renderState.renderView);
        // FIXME: This is a workaround for leftover content (see webkit.org/b/182547).
        while (renderState.renderView->firstChild())
            builder.destroy(*renderState.renderView->firstChild());

        if (RefPtr view = document.frameView()) {
            view->layoutContext().deleteDetachedRenderersNow();
            view->layoutContext().deleteDetachedInlineContentNow();
        }

        renderState.renderView->destroy();
    }
    renderState.renderView.release();

    document.Node::setRenderer(nullptr);

#if ENABLE(TEXT_AUTOSIZING)
    document.m_textAutoSizing = nullptr;
#endif

    if (RefPtr view = document.frameView())
        view->didDestroyRenderTree();
}

bool RenderDocumentUpdateDriver::isPageBoxVisible(int pageIndex)
{
    auto& document = m_document;
    updateStyleIfNeeded();
    std::unique_ptr<Style::ComputedStyle> pageStyle(Style::documentScope(document).resolver().styleForPage(pageIndex));
    return pageStyle->usedVisibility() != Visibility::Hidden; // display property doesn't apply to @page.
}

void RenderDocumentUpdateDriver::pageSizeAndMarginsInPixels(int pageIndex, IntSize& pageSize, int& marginTop, int& marginRight, int& marginBottom, int& marginLeft)
{
    auto& document = m_document;
    updateStyleIfNeeded();
    auto style = Style::documentScope(document).resolver().styleForPage(pageIndex);
    const auto& zoomFactor = style->usedZoomForLength();

    pageSize = WTF::switchOn(style->pageSize(),
        [&](const CSS::Keyword::Auto&) {
            return pageSize;
        },
        [&](const CSS::Keyword::Landscape&) {
            if (pageSize.width() < pageSize.height())
                return pageSize.transposedSize();
            return pageSize;
        },
        [&](const CSS::Keyword::Portrait&) {
            if (pageSize.width() > pageSize.height())
                return pageSize.transposedSize();
            return pageSize;
        },
        [&](const Style::PageSize::Lengths& lengths) -> IntSize {
            // FIXME: Document why <length> `page-size` ignores `zoom`.
            return {
                Style::evaluate<int>(lengths.width(), Style::ZoomFactor::none()),
                Style::evaluate<int>(lengths.height(), Style::ZoomFactor::none()),
            };
        }
    );

    // The percentage is calculated with respect to the width even for margin top and bottom.
    // http://www.w3.org/TR/CSS2/box.html#margin-properties
    marginTop = style->marginTop().isAuto() ? marginTop : Style::evaluate<int>(style->marginTop(), pageSize.width(), zoomFactor);
    marginRight = style->marginRight().isAuto() ? marginRight : Style::evaluate<int>(style->marginRight(), pageSize.width(), zoomFactor);
    marginBottom = style->marginBottom().isAuto() ? marginBottom : Style::evaluate<int>(style->marginBottom(), pageSize.width(), zoomFactor);
    marginLeft = style->marginLeft().isAuto() ? marginLeft : Style::evaluate<int>(style->marginLeft(), pageSize.width(), zoomFactor);
}

bool RenderDocumentUpdateDriver::isLayoutPending() const
{
    auto& document = m_document;
    return document.frameView() && document.frameView()->layoutContext().isLayoutPending();
}

bool RenderDocumentUpdateDriver::usesStyleBasedEditability() const
{
    auto& document = m_document;
    auto& renderState = RenderDocumentExtension::ensure(document);
    if (document.m_hasElementUsingStyleBasedEditability)
        return true;

    ASSERT(!renderState.renderView || !document.frameView()->isPainting());
    ASSERT(!document.m_inStyleRecalc);

    auto& styleScope = const_cast<Style::DocumentScope&>(Style::documentScope(document));
    styleScope.flushPendingUpdate();
    return styleScope.usesStyleBasedEditability();
}

Style::Update& RenderDocumentUpdateDriver::ensurePendingRenderTreeUpdate()
{
    auto& document = m_document;
    auto& renderState = RenderDocumentExtension::ensure(document);
    ASSERT(document.hasLivingRenderTree());

    if (!renderState.pendingRenderTreeUpdate)
        renderState.pendingRenderTreeUpdate = makeUnique<Style::Update>(document);

    document.scheduleRenderingUpdate({ });

    return *renderState.pendingRenderTreeUpdate;
}

void RenderDocumentUpdateDriver::invalidateEventListenerRegions()
{
    if (!renderViewOf(m_document) || !m_document.documentElement())
        return;

    // We don't track style validity for Document and full rebuild is too big of a hammer.
    // Instead just mutate the style directly and trigger a minimal style update.
    CheckedPtr renderView = renderViewOf(m_document);
    CheckedRef rootStyle = renderView->mutableStyle();
    auto changed = Style::Adjuster::adjustEventListenerRegionTypesForRootStyle(rootStyle, m_document);

    if (changed)
        m_document.scheduleFullStyleRebuild();
    else
        protect(m_document.documentElement())->invalidateStyle();
}

void RenderDocumentUpdateDriver::invalidateScrollbars()
{
    auto& document = m_document;
    if (RefPtr frameView = document.frameView())
        frameView->invalidateScrollbarsForAllScrollableAreas();
}

void RenderDocumentUpdateDriver::updateEventRegions()
{
    auto& document = m_document;
    // FIXME: Move updateTouchEventRegions() here, but it should only happen for the top document.
    if (CheckedPtr view = renderViewOf(document)) {
        if (view->usesCompositing())
            view->compositor().updateEventRegions();
    }
}

void RenderDocumentUpdateDriver::updateAccessibilityObjectRegions()
{
    auto& document = m_document;
#if ENABLE(ACCESSIBILITY_ISOLATED_TREE)
    if (CheckedPtr cache = document.axSink())
        cache->willUpdateObjectRegions();

    if (CheckedPtr view = document.renderView())
        view->frameView().updateAccessibilityObjectRegions();
#endif
}

void RenderDocumentUpdateDriver::invalidateEventRegionsForFrame(HTMLFrameOwnerElement& element)
{
    auto& document = m_document;
    CheckedPtr renderer = element.renderer();
    if (!renderer)
        return;
    if (CheckedPtr layer = renderer->enclosingLayer()) {
        if (layer->invalidateEventRegion(RenderLayer::EventRegionInvalidationReason::NonCompositedFrame))
            return;
    }
    if (RefPtr ownerElement = document.ownerElement())
        protect(ownerElement->document())->invalidateEventRegionsForFrame(*ownerElement);
}

void RenderDocumentUpdateDriver::convertAbsoluteToClientQuads(Vector<FloatQuad>& quads, const Style::ComputedStyle& style)
{
    auto& document = m_document;
    RefPtr frameView = document.frameView();
    if (!frameView)
        return;

    float inverseFrameScale = frameView->absoluteToDocumentScaleFactor(document.zoomForClient(style));
    auto documentToClientOffset = frameView->documentToClientOffset();

    for (auto& quad : quads) {
        if (inverseFrameScale != 1)
            quad.scale(inverseFrameScale);

        quad.move(documentToClientOffset);
    }
}

void RenderDocumentUpdateDriver::convertAbsoluteToClientRects(Vector<FloatRect>& rects, const Style::ComputedStyle& style)
{
    auto& document = m_document;
    RefPtr frameView = document.frameView();
    if (!frameView)
        return;

    float inverseFrameScale = frameView->absoluteToDocumentScaleFactor(document.zoomForClient(style));
    auto documentToClientOffset = frameView->documentToClientOffset();

    for (auto& rect : rects) {
        if (inverseFrameScale != 1)
            rect.scale(inverseFrameScale);

        rect.move(documentToClientOffset);
    }
}

void RenderDocumentUpdateDriver::convertAbsoluteToClientRect(FloatRect& rect, const Style::ComputedStyle& style)
{
    auto& document = m_document;
    RefPtr frameView = document.frameView();
    if (!frameView)
        return;

    rect = frameView->absoluteToDocumentRect(rect, document.zoomForClient(style));
    rect = frameView->documentToClientRect(rect);
}

CompositeOperator RenderDocumentUpdateDriver::compositeOperatorForBackgroundColor(const Color& color, const RenderElement& renderer) const
{
    auto& document = m_document;
    if (!document.settings().punchOutWhiteBackgroundsInDarkMode() || !Color::isWhiteColor(color) || !renderer.useDarkAppearance()) [[likely]]
        return CompositeOperator::SourceOver;

    RefPtr frameView = document.frameView();
    if (!frameView)
        return CompositeOperator::SourceOver;

    // Mail on macOS uses a transparent view, and on iOS it is an opaque view. We need to
    // use different composite modes to get the right results in this case.
    return frameView->isTransparent() ? CompositeOperator::DestinationOut : CompositeOperator::DestinationIn;
}

void RenderDocumentUpdateDriver::updateMainArticleElementAfterLayout()
{
    auto& document = m_document;
    ASSERT(document.host() && document.host()->requestedLayoutMilestones().contains(LayoutMilestone::DidRenderSignificantAmountOfText));

    // If there are too many article elements on the page, don't consider any one of them to be "main content".
    const unsigned maxNumberOfArticlesBeforeIgnoringMainContentArticle = 10;

    // We consider an article to be main content if it is either:
    // 1. The only article element in the document.
    // 2. Much taller than the next tallest article, and also much larger than the viewport.
    const float minimumSecondTallestArticleHeightFactor = 4;
    const float minimumViewportAreaFactor = 5;

    document.m_mainArticleElement = nullptr;

    auto numberOfArticles = document.m_articleElements.size();
    if (!numberOfArticles || numberOfArticles > maxNumberOfArticlesBeforeIgnoringMainContentArticle)
        return;

    RefPtr<Element> tallestArticle;
    float tallestArticleHeight = 0;
    float tallestArticleWidth = 0;
    float secondTallestArticleHeight = 0;

    for (auto& article : document.m_articleElements) {
        auto* box = article->renderBox();
        float height = box ? box->borderBoxHeight().toFloat() : 0;
        if (height >= tallestArticleHeight) {
            secondTallestArticleHeight = tallestArticleHeight;
            tallestArticleHeight = height;
            tallestArticleWidth = box ? box->borderBoxWidth().toFloat() : 0;
            tallestArticle = article.ptr();
        } else if (height >= secondTallestArticleHeight)
            secondTallestArticleHeight = height;
    }

    if (numberOfArticles == 1) {
        document.m_mainArticleElement = tallestArticle.get();
        return;
    }

    if (tallestArticleHeight < minimumSecondTallestArticleHeightFactor * secondTallestArticleHeight)
        return;

    if (!document.frameView())
        return;

    auto viewportSize = document.frameView()->layoutViewportRect().size();
    if (tallestArticleWidth * tallestArticleHeight < minimumViewportAreaFactor * (viewportSize.width() * viewportSize.height()).toFloat())
        return;

    document.m_mainArticleElement = tallestArticle.get();
}

bool RenderDocumentUpdateDriver::hitTest(const HitTestRequest& request, HitTestResult& result)
{
    auto& document = m_document;
    return hitTest(request, result.hitTestLocation(), result);
}

Variant<Document::SkipTransition, Vector<AtomString>> RenderDocumentUpdateDriver::resolveViewTransitionRule()
{
    auto& document = m_document;
    if (document.hidden())
        return Document::SkipTransition { };

    RefPtr rule = protect(Style::documentScope(document).resolver())->viewTransitionRule();
    if (rule && rule->computedNavigation() == ViewTransitionNavigation::Auto)
        return rule->types();
    return Document::SkipTransition { };
}

bool RenderDocumentUpdateDriver::hitTest(const HitTestRequest& request, const HitTestLocation& location, HitTestResult& result)
{
    auto& document = m_document;
    Ref protectedThis { m_document };

    if (!renderViewOf(document))
        return false;

    Ref frameView = *document.frameView();

    // If hit testing can descend into child frames, then we should make sure those frames have an updated layout
    // before proceeding
    if (request.allowsAnyFrameContent())
        frameView->host().updateLayoutAndStyleIfNeededRecursive();
    else
        document.updateLayout();

#if ASSERT_ENABLED
    SetForScope hitTestRestorer { document.m_inHitTesting, true };
#endif

    bool resultLayer = renderViewOf(document)->layer()->hitTest(request, location, result);

    // ScrollView scrollbars are not the same as RenderLayer scrollbars tested by RenderLayer::hitTestOverflowControls,
    // so we need to test ScrollView scrollbars separately here. In case of using overlay scrollbars, the layer hit test
    // will always work so we need to check the ScrollView scrollbars in that case too.
    if (!resultLayer || ScrollbarTheme::theme().usesOverlayScrollbars()) {
        // FIXME: Consider if this test should be done unconditionally.
        if (request.allowsFrameScrollbars()) {
            IntPoint windowPoint = frameView->contentsToWindow(location.roundedPoint());
            if (RefPtr frameScrollbar = frameView->scrollbarAtPoint(windowPoint)) {
                result.setScrollbar(WTF::move(frameScrollbar));
                return true;
            }
        }
    }
    return resultLayer;
}

Document::RegionFixedPair RenderDocumentUpdateDriver::absoluteRegionForWheelEventTargets()
{
    auto& document = m_document;
    LayoutDisallowedScope layoutDisallowedScope(LayoutDisallowedScope::Reason::ReentrancyAvoidance);

    Region targetRegion;
    bool insideFixedPosition = false;

    for (auto keyValuePair : document.m_wheelEventTargets) {
        Ref node = keyValuePair.key;
        auto targetRegionFixedPair = document.absoluteEventRegionForNode(node);
        targetRegion.unite(targetRegionFixedPair.first);
        insideFixedPosition |= targetRegionFixedPair.second;
    }

    return Document::RegionFixedPair(targetRegion, insideFixedPosition);
}

RefPtr<CaretPosition> RenderDocumentUpdateDriver::caretPositionFromPoint(double x, double y, CaretPositionFromPointOptions options)
{
    auto& document = m_document;
    if (!document.hasLivingRenderTree())
        return nullptr;

    LayoutPoint localPoint;
    RefPtr node = document.nodeFromPoint(LayoutPoint { x, y }, &localPoint, HitTestSource::Script);
    if (!node)
        return nullptr;

    document.updateLayoutIgnorePendingStylesheets();

    CheckedPtr renderer = node->renderer();
    if (!renderer)
        return nullptr;

    if (CheckedPtr renderBox = dynamicDowncast<RenderBox>(*renderer); renderBox && isSkippedContentRoot(*renderBox))
        return CaretPosition::create(WTF::move(node), 0);

    auto position = renderer->positionForPoint(localPoint, HitTestSource::Script);
    if (position.isNull())
        return nullptr;

    RefPtr anchorNode = position.anchorNode();
    if (CheckedPtr textFormControl = dynamicDowncast<HTMLTextFormControlElement>(anchorNode->shadowHost())) {
        anchorNode = textFormControl.get();
        if ((!anchorNode->isInShadowTree() && !options.shadowRoots.size()) || (anchorNode->isInShadowTree() && options.shadowRoots.contains(Ref(anchorNode->treeScope().rootNode()))))
            return CaretPosition::create(WTF::move(anchorNode), position.offsetInContainerNode());
    }

    bool adjustPosition = false;
    while (anchorNode->isInShadowTree() && !(options.shadowRoots.size() && options.shadowRoots.contains(Ref(anchorNode->treeScope().rootNode())))) {
        anchorNode = anchorNode->shadowHost();
        adjustPosition = true;
    }
    if (adjustPosition)
        position = positionInParentBeforeNode(*anchorNode);

    position = position.parentAnchoredEquivalent();

    return CaretPosition::create(position.anchorNode(), position.offsetInContainerNode());
}

void RenderDocumentUpdateDriver::freezeActiveChain(Element& element)
{
            for (CheckedPtr curr = element.renderer(); curr; curr = curr->parent()) {
                RefPtr element = curr->element();
                if (!element || curr->isRenderTextOrLineBreak())
                    continue;
                m_document.m_userActionElements.setInActiveChain(*element, true);
                if (element->isInTopLayer())
                    break;
            }
}

void Document::reveal()
{
    if (m_hasBeenRevealed)
        return;

    // A navigation away from this document that will replace it is in progress, so this
    // document is being discarded before it was ever revealed. Do not reveal it (and do
    // not mark it revealed, so it can still reveal if the navigation is aborted).
    if (RefPtr host = boundHost(); host && host->hasProvisionalDocumentLoader())
        return;

    m_hasBeenRevealed = true;

    PageRevealEvent::Init init;

    RefPtr inboundTransition = ViewTransition::resolveInboundCrossDocumentViewTransition(*this, std::exchange(RenderDocumentExtension::ensure(*this).inboundViewTransitionParams, nullptr));
    if (inboundTransition)
        init.viewTransition = inboundTransition;

    dispatchWindowEvent(PageRevealEvent::create(eventNames().pagerevealEvent, WTF::move(init)), this);

    if (inboundTransition) {
        // FIXME: Prepare to run script given document.

        inboundTransition->activateViewTransition();

        // FIXME: Clean up after running script given document.
        eventLoop().performMicrotaskCheckpoint();
    }
}

void Document::transferViewTransitionParams(Document& newDocument)
{
    RenderDocumentExtension::ensure(newDocument).inboundViewTransitionParams = std::exchange(RenderDocumentExtension::ensure(*this).inboundViewTransitionParams, nullptr);
}

void Document::dispatchPageswapEvent(CanTriggerCrossDocumentViewTransition canTriggerCrossDocumentViewTransition)
{
    RefPtr<ViewTransition> oldViewTransition;

    auto startTime = MonotonicTime::now();
    PageSwapEvent::Init swapInit;
    if (canTriggerCrossDocumentViewTransition == CanTriggerCrossDocumentViewTransition::Yes) {
        oldViewTransition = ViewTransition::setupCrossDocumentViewTransition(*this);
        swapInit.viewTransition = oldViewTransition;
    }

    dispatchWindowEvent(PageSwapEvent::create(eventNames().pageswapEvent, WTF::move(swapInit)), this);

    // FIXME: This should actually defer the navigation, and run the setupViewTransition
    // (capture the old state) on the next rendering update.
    // https://html.spec.whatwg.org/multipage/browsing-the-web.html#deactivate-a-document-for-a-cross-document-navigation
    if (oldViewTransition && oldViewTransition->phase() != ViewTransitionPhase::Done) {
        oldViewTransition->setupViewTransition();

        // FIXME: This should set the params on the new Document, but it doesn't exist yet.
        // Store it on the old, and we'll call transferViewTransitionParams soon.
        RenderDocumentExtension::ensure(*this).inboundViewTransitionParams = oldViewTransition->takeViewTransitionParams().moveToUniquePtr();
        RenderDocumentExtension::ensure(*this).inboundViewTransitionParams->startTime = startTime;
        RenderDocumentExtension::ensure(*this).inboundViewTransitionParams->oldDocumentOrigin = &securityOrigin();
    }
}

ContentVisibilityDocumentState& Document::contentVisibilityDocumentState()
{
    if (!RenderDocumentExtension::ensure(*this).contentVisibilityDocumentState)
        RenderDocumentExtension::ensure(*this).contentVisibilityDocumentState = makeUnique<ContentVisibilityDocumentState>();
    return *RenderDocumentExtension::ensure(*this).contentVisibilityDocumentState;
}

bool Document::isObservingContentVisibilityTargets() const
{
    auto* extension = static_cast<RenderDocumentExtension*>(this->extension(DocumentExtensionSlot::Render));
    if (!extension)
        return false;

    return extension->contentVisibilityDocumentState && extension->contentVisibilityDocumentState->hasObservationTargets();
}

DidUpdateAnyContentRelevancy Document::updateRelevancyOfContentVisibilityElements(UpdateLayoutIfContentVisibilityChanged updateLayout)
{
    if (m_contentRelevancyUpdate.isEmpty() || !isObservingContentVisibilityTargets())
        return DidUpdateAnyContentRelevancy::No;
    const DidUpdateAnyContentRelevancy result = RenderDocumentExtension::ensure(*this).contentVisibilityDocumentState->updateRelevancyOfContentVisibilityElements(m_contentRelevancyUpdate);
    if (result == DidUpdateAnyContentRelevancy::Yes && updateLayout == UpdateLayoutIfContentVisibilityChanged::Yes)
        updateLayoutIgnorePendingStylesheets();

    m_contentRelevancyUpdate = { };
    return result;
}

void Document::updateContentRelevancyForScrollIfNeeded(const Element& scrollAnchor)
{
    auto* extension = static_cast<RenderDocumentExtension*>(this->extension(DocumentExtensionSlot::Render));
    if (!extension)
        return ;

    if (!extension->contentVisibilityDocumentState)
        return;
    return extension->contentVisibilityDocumentState->updateContentRelevancyForScrollIfNeeded(scrollAnchor);
}

ViewTransition* Document::activeViewTransition() const
{
    auto* extension = static_cast<RenderDocumentExtension*>(this->extension(DocumentExtensionSlot::Render));
    if (!extension)
        return nullptr;

    return extension->activeViewTransition.get();
}

bool Document::activeViewTransitionCapturedDocumentElement() const
{
    auto* extension = static_cast<RenderDocumentExtension*>(this->extension(DocumentExtensionSlot::Render));
    if (!extension)
        return false;

    if (RefPtr activeViewTransition = extension->activeViewTransition)
        return activeViewTransition->documentElementIsCaptured();
    return false;
}

void Document::setActiveViewTransition(RefPtr<ViewTransition>&& viewTransition)
{
    std::optional<PseudoClassChangeInvalidation> activeViewTransitionInvalidation;
    std::optional<PseudoClassChangeInvalidation> activeViewTransitionTypeInvalidation;
    if (RefPtr documentElement = this->documentElement()) {
        activeViewTransitionInvalidation.emplace(*documentElement, CSSSelector::PseudoClass::ActiveViewTransition, !!viewTransition);
        activeViewTransitionTypeInvalidation.emplace(*documentElement, CSSSelector::PseudoClass::ActiveViewTransitionType, PseudoClassChangeInvalidation::AnyValue);
    }

    clearRenderingIsSuppressedForViewTransition();
    bool hadViewTransition = !!RenderDocumentExtension::ensure(*this).activeViewTransition;
    RenderDocumentExtension::ensure(*this).activeViewTransition = WTF::move(viewTransition);
    bool hasViewTransition = !!RenderDocumentExtension::ensure(*this).activeViewTransition;
    if (hadViewTransition != hasViewTransition)
        DOMLayerRegistry::style().updateDriver(*this).viewTransitionStateChanged(hasViewTransition);
}

void Document::performPendingViewTransitions()
{
    auto* extension = static_cast<RenderDocumentExtension*>(this->extension(DocumentExtensionSlot::Render));
    RefPtr<ViewTransition> activeTransition = extension ? extension->activeViewTransition : nullptr;

    if (!activeTransition) {
        if (renderingIsSuppressedForViewTransition()) {
            clearRenderingIsSuppressedForViewTransition();
            DOCUMENT_RELEASE_LOG_ERROR(ViewTransitions, "Rendering suppressed enabled without active view transition");
        }
        return;
    }
    Ref activeViewTransition = *activeTransition;
    if (activeViewTransition->phase() == ViewTransitionPhase::PendingCapture)
        activeViewTransition->setupViewTransition();
    else if (activeViewTransition->phase() == ViewTransitionPhase::Animating)
        activeViewTransition->handleTransitionFrame();

    if (this->activeViewTransition())
        scheduleRenderingUpdate(RenderingUpdateStep::PerformPendingViewTransitions);
}

void Document::clearInboundViewTransitionParams()
{
    if (auto* extension = static_cast<RenderDocumentExtension*>(this->extension(DocumentExtensionSlot::Render)))
        extension->inboundViewTransitionParams = nullptr;
}

RenderDocumentExtension::RenderDocumentExtension(Document& document)
    : driver(makeUniqueWithoutFastMallocCheck<RenderDocumentUpdateDriver>(document))
{
    // A document with render state has the live style services (render facts, actions, scope invalidation).
    StyleCompose::bindDocumentStyleServices(document);
}
RenderDocumentExtension::~RenderDocumentExtension() = default;
RenderDocumentExtension& RenderDocumentExtension::ensure(Document& document)
{
    auto* value = document.ensureExtension(DocumentExtensionSlot::Render);
    RELEASE_ASSERT(value);
    return static_cast<RenderDocumentExtension&>(*value);
}
RenderView* renderViewOf(const Document& document)
{
    auto* state = static_cast<RenderDocumentExtension*>(document.extension(DocumentExtensionSlot::Render));
    return state ? state->renderView.get() : nullptr;
}
std::unique_ptr<Style::ComputedStyle> Document::styleForElementIgnoringPendingStylesheets(Element& element, const Style::ComputedStyle* parentStyle, const std::optional<Style::PseudoElementIdentifier>& pseudo)
{
    return std::unique_ptr<Style::ComputedStyle>(DOMLayerRegistry::style().updateDriver(*this).styleForElementIgnoringPendingStylesheets(element, parentStyle, pseudo).release());
}
void Document::updateRenderTree(std::unique_ptr<Style::Update> update)
{
    DOMLayerRegistry::style().updateDriver(*this).updateRenderTree(WTF::move(update));
}

void registerDocumentUpdateDriver()
{
    StyleDOMServices::singleton().setUpdateDriverProvider([](Document& document) -> DocumentUpdateDriver& {
        return *RenderDocumentExtension::ensure(document).driver;
    });
}
} // namespace WebCore
