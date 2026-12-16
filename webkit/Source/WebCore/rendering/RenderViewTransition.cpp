/*
 * Copyright (C) 2023 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "RenderViewTransition.h"
#include "RenderDOMServices.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "DOMAnimationLayer.h"

#include "CSSCustomIdentValue.h"
#include "CSSFunctionValue.h"
#include "CSSKeyframeRule.h"
#include "CSSKeyframesRule.h"
#include "CSSTransformListValue.h"
#include "CSSValuePool.h"
#include "CheckVisibilityOptions.h"
#include "ContainerNodeInlines.h"
#include "ContextDestructionObserverInlines.h"
#include "DocumentEventLoop.h"
#include "DocumentTimeline.h"
#include "ElementInlines.h"
#include "HostWindow.h"
#include "LayoutRect.h"
#include "Logging.h"
#include "MutableStyleProperties.h"
#include "PlatformScreen.h"
#include "PseudoElementRequest.h"
#include "RenderBoxInlines.h"
#include "RenderElementInlines.h"
#include "RenderFragmentedFlow.h"
#include "RenderInline.h"
#include "RenderLayer.h"
#include "RenderLayerModelObject.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "RenderViewTransitionCapture.h"
#include "SecurityOrigin.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleDocumentScope.h"
#include "StyleResolver.h"
#include "StyleTransformFunction.h"
#include "StyleRenderValueOverloads.h"
#include "Styleable.h"
#include "StyleableRenderAdapter.h"
#include "TransformState.h"
#include "ViewTransitionTypeSet.h"
#include "WebAnimation.h"
#include <wtf/OrderedHashSet.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/TextStream.h>

namespace WebCore {
WTF_MAKE_TZONE_ALLOCATED_IMPL(CapturedElement);

namespace {
class ViewTransitionCaptureState final : public DocumentExtension {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(ViewTransitionCaptureState);
public:
    OrderedNamedElementsMap namedElements;
};
}

OrderedNamedElementsMap& RenderViewTransition::namedElements(ViewTransition& transition)
{
    if (!transition.m_renderState)
        transition.m_renderState = makeUnique<ViewTransitionCaptureState>();
    return static_cast<ViewTransitionCaptureState&>(*transition.m_renderState).namedElements;
}

RenderViewTransition::RenderViewTransition(ViewTransition& transition)
    : m_transition(transition)
    , m_namedElements(namedElements(transition))
{
}

static AtomString effectiveViewTransitionName(RenderLayerModelObject& renderer, Element& originatingElement, Style::Scope& documentScope, bool isCrossDocument)
{
    if (renderer.isSkippedContent())
        return nullAtom();

    auto& transitionName = renderer.style().viewTransitionName();

    auto computeScope = [&] -> Style::Scope* {
        SUPPRESS_UNCHECKED_LOCAL auto scope = Style::Scope::forOrdinal(originatingElement, transitionName.scopeOrdinal());
        if (!scope || scope != &documentScope)
            return nullptr;
        return scope;
    };

    return WTF::switchOn(transitionName,
        [&](const CSS::Keyword::None&) {
            return nullAtom();
        },
        [&](const CSS::Keyword::Auto&) {
            SUPPRESS_UNCHECKED_LOCAL auto scope = computeScope();
            if (!scope || !renderer.element())
                return nullAtom();

            Ref element = *renderer.element();
            if (scope == &Style::Scope::forNode(element) && element->hasID())
                return makeAtomString("-ua-id-"_s, renderer.element()->getIdAttribute());

            if (isCrossDocument)
                return nullAtom();

            return makeAtomString("-ua-auto-"_s, String::number(element->nodeIdentifier().toRawValue()));
        },
        [&](const CSS::Keyword::MatchElement&) {
            SUPPRESS_UNCHECKED_LOCAL auto scope = computeScope();
            if (!scope || isCrossDocument || !renderer.element())
                return nullAtom();

            Ref element = *renderer.element();
            return makeAtomString("-ua-auto-"_s, String::number(element->nodeIdentifier().toRawValue()));
        },
        [&](const Style::CustomIdent& customIdent) {
            SUPPRESS_UNCHECKED_LOCAL auto scope = computeScope();
            if (!scope)
                return nullAtom();

            return customIdent.value;
        }
    );
}

static ExceptionOr<void> checkDuplicateViewTransitionName(const AtomString& name, OrderedHashSet<AtomString>& usedTransitionNames)
{
    if (usedTransitionNames.contains(name))
        return Exception { ExceptionCode::InvalidStateError, makeString("Multiple elements found with view-transition-name: "_s, name) };
    usedTransitionNames.add(name);
    return { };
}

static Vector<AtomString> effectiveViewTransitionClassList(RenderLayerModelObject& renderer, Element& originatingElement, Style::Scope& documentScope)
{
    return WTF::switchOn(renderer.style().viewTransitionClasses(),
        [](const CSS::Keyword::None&) -> Vector<AtomString> {
            return { };
        },
        [&](const auto& list) -> Vector<AtomString> {
            auto scope = Style::Scope::forOrdinal(originatingElement, list[0].scopeOrdinal);
            if (!scope || scope != &documentScope)
                return { };

            return WTF::map(list, [&](auto& item) {
                return item.name;
            });
        }
    );
}

LayoutRect RenderViewTransition::captureOverflowRect(RenderLayerModelObject& renderer)
{
    if (!renderer.hasLayer())
        return { };

    if (renderer.isDocumentElementRenderer())
        return containingBlockRect();

    auto bounds = renderer.layer()->calculateLayerBounds(renderer.layer(), LayoutSize(), { RenderLayer::IncludeFilterOutsets, RenderLayer::ExcludeHiddenDescendants, RenderLayer::IncludeCompositedDescendants, RenderLayer::PreserveAncestorFlags, RenderLayer::ExcludeViewTransitionCapturedDescendants });
    return LayoutRect(encloseRectToDevicePixels(bounds, protect(renderer.document())->deviceScaleFactor()));
}

// The computed local-to-absolute transform, and layer bounds don't include the position
// of a RenderInline. Manually add an extra offset to adjust for it.
static LayoutPoint layerToLayoutOffset(const RenderLayerModelObject& renderer)
{
    if (const auto* renderInline = dynamicDowncast<RenderInline>(renderer)) {
        auto boundingBox = renderInline->linesBoundingBox();
        return LayoutPoint { boundingBox.x(), boundingBox.y() };
    }
    return { };
}

// This only iterates through elements with a RenderLayer, which is sufficient for View Transitions which force their creation.
static ExceptionOr<void> forEachRendererInPaintOrder(NOESCAPE const std::function<ExceptionOr<void>(RenderLayerModelObject&)>& function, RenderLayer& layer)
{
    auto result = function(layer.renderer());
    if (result.hasException())
        return result.releaseException();

    if (auto* renderBox = dynamicDowncast<RenderBox>(layer.renderer()); renderBox && isSkippedContentRoot(*renderBox))
        return { };

    layer.updateLayerListsIfNeeded();

#if ASSERT_ENABLED
    LayerListMutationDetector mutationChecker(layer);
#endif

    for (CheckedPtr child : layer.negativeZOrderLayers()) {
        auto result = forEachRendererInPaintOrder(function, *child);
        if (result.hasException())
            return result.releaseException();
    }

    for (CheckedPtr child : layer.normalFlowLayers()) {
        auto result = forEachRendererInPaintOrder(function, *child);
        if (result.hasException())
            return result.releaseException();
    }

    for (CheckedPtr child : layer.positiveZOrderLayers()) {
        auto result = forEachRendererInPaintOrder(function, *child);
        if (result.hasException())
            return result.releaseException();
    }
    return { };
};

static bool rendererIsFragmented(const RenderLayerModelObject& renderer)
{
    // https://drafts.csswg.org/css-view-transitions-1/#capture-old-state-algorithm
    // View transitions explicitly excludes splitting of inline boxes across lines.

    CheckedPtr box = dynamicDowncast<RenderBox>(renderer);
    if (!box)
        return false;

    CheckedPtr enclosingFragmentedFlow = renderer.enclosingFragmentedFlow();
    if (!enclosingFragmentedFlow)
        return false;

    return enclosingFragmentedFlow->boxIsFragmented(*box);
}

// https://drafts.csswg.org/css-view-transitions/#capture-old-state-algorithm
ExceptionOr<void> RenderViewTransition::captureOldState()
{
    if (!m_transition.document())
        return { };
    OrderedHashSet<AtomString> usedTransitionNames;
    Vector<CheckedRef<RenderLayerModelObject>> captureRenderers;

    // Ensure style & layout are up-to-date.
    protect(m_transition.document())->updateLayoutIgnorePendingStylesheets();

    if (CheckedPtr view = renderViewOf(*(m_transition.document()))) {
        RefPtr host = m_transition.document()->host();
        m_transition.m_initialLargeViewportSize = view->sizeForCSSLargeViewportUnits();
        m_transition.m_initialPageZoom = view->frameView().documentToAbsoluteScaleFactor();

        auto result = forEachRendererInPaintOrder([&](RenderLayerModelObject& renderer) -> ExceptionOr<void> {
            auto styleable = StyleCompose::StyleableRenderAdapter::fromRenderer(renderer);
            if (!styleable)
                return { };

            if (rendererIsFragmented(renderer))
                return { };

            if (auto name = effectiveViewTransitionName(renderer, protect(styleable->element), Style::documentScope(*(m_transition.document())), m_transition.isCrossDocument()); !name.isNull()) {
                if (auto check = checkDuplicateViewTransitionName(name, usedTransitionNames); check.hasException())
                    return check.releaseException();

                renderer.setCapturedInViewTransition(true);
                captureRenderers.append(renderer);
            }
            return { };
        }, *view->layer());
        if (result.hasException()) {
            for (auto& renderer : captureRenderers)
                renderer->setCapturedInViewTransition(false);
            return result.releaseException();
        }
    }

    for (auto& renderer : captureRenderers) {
        CapturedElement capture;

        copyElementBaseProperties(renderer.get(), capture.oldState);
        if (RefPtr host = m_transition.document()->host())
            capture.oldImage = host->snapshotElementForViewTransition(renderer.get(), capture.oldState.overflowRect, capture.oldState.subpixelOffset);

        auto styleable = StyleCompose::StyleableRenderAdapter::fromRenderer(renderer);
        ASSERT(styleable);
        Ref element = styleable->element;
        capture.classList = effectiveViewTransitionClassList(renderer, element, Style::documentScope(*(m_transition.document())));

        auto transitionName = effectiveViewTransitionName(renderer, element, Style::documentScope(*(m_transition.document())), m_transition.isCrossDocument());
        m_namedElements.add(transitionName, capture);
    }

    for (auto& [name, capturedElement] : m_namedElements.map()) {
        if (capturedElement->oldState.intersectsViewport && capturedElement->oldImage) {
            if (RefPtr oldImage = *capturedElement->oldImage)
                oldImage->flushDrawingContextAsync();
        }
    }

    for (auto& renderer : captureRenderers)
        renderer->setCapturedInViewTransition(false);

    return { };
}

bool RenderViewTransition::updatePropertiesForGroupPseudo(CapturedElement& capturedElement, const AtomString& name)
{
    RefPtr properties = capturedElement.newState.properties ? capturedElement.newState.properties : capturedElement.oldState.properties;
    if (properties) {
        // group styles rule
        if (!capturedElement.groupStyleProperties) {
            capturedElement.groupStyleProperties = properties;
            protect(Style::documentScope(*(m_transition.document())).resolver())->setViewTransitionStyles(CSSSelector::PseudoElement::ViewTransitionGroup, name, *properties);
            return true;
        }
        return protect(*capturedElement.groupStyleProperties)->mergeAndOverrideOnConflict(*properties);
    }
    return false;
}

// https://drafts.csswg.org/css-view-transitions/#capture-new-state-algorithm
ExceptionOr<void> RenderViewTransition::captureNewState()
{
    if (!m_transition.document())
        return { };
    OrderedHashSet<AtomString> usedTransitionNames;
    if (CheckedPtr view = renderViewOf(*(m_transition.document()))) {
        auto result = forEachRendererInPaintOrder([&](RenderLayerModelObject& renderer) -> ExceptionOr<void> {
            auto styleable = StyleCompose::StyleableRenderAdapter::fromRenderer(renderer);
            if (!styleable)
                return { };

            if (rendererIsFragmented(renderer))
                return { };

            Ref element = styleable->element;
            if (auto name = effectiveViewTransitionName(renderer, element, Style::documentScope(*(m_transition.document())), m_transition.isCrossDocument()); !name.isNull()) {
                if (auto check = checkDuplicateViewTransitionName(name, usedTransitionNames); check.hasException())
                    return check.releaseException();

                if (!m_namedElements.contains(name)) {
                    CapturedElement capturedElement;
                    m_namedElements.add(name, capturedElement);
                }
                auto namedElement = m_namedElements.find(name);
                namedElement->classList = effectiveViewTransitionClassList(renderer, element, Style::documentScope(*(m_transition.document())));
                namedElement->newElement = *styleable;

                // Do the work on updatePseudoElementStylesRead now
                // to avoid needing an extra iteration later on.
                if (CheckedPtr box = dynamicDowncast<RenderBoxModelObject>(renderer))
                    copyElementBaseProperties(*box, namedElement->newState);
            }
            return { };
        }, *view->layer());
        if (result.hasException())
            return result.releaseException();
    }
    return { };
}

void RenderViewTransition::setupDynamicStyleSheet(const AtomString& name, const CapturedElement& capturedElement)
{
    Ref resolver = Style::documentScope(*(m_transition.document())).resolver();

    // image animation name rule
    if (capturedElement.oldImage) {
        CSSValueListBuilder list;
        list.append(CSSCustomIdentValue::create(CSS::CustomIdent { "-ua-view-transition-fade-out"_s }));
        if (capturedElement.newElement)
            list.append(CSSCustomIdentValue::create(CSS::CustomIdent { "-ua-mix-blend-mode-plus-lighter"_s }));
        Ref valueList = CSSValueList::createCommaSeparated(WTF::move(list));
        Ref props = MutableStyleProperties::create();
        props->setProperty(CSSPropertyAnimationName, WTF::move(valueList));

        resolver->setViewTransitionStyles(CSSSelector::PseudoElement::ViewTransitionOld, name, props);
    }

    if (capturedElement.newElement) {
        CSSValueListBuilder list;
        list.append(CSSCustomIdentValue::create(CSS::CustomIdent { "-ua-view-transition-fade-in"_s }));
        if (capturedElement.oldImage)
            list.append(CSSCustomIdentValue::create(CSS::CustomIdent { "-ua-mix-blend-mode-plus-lighter"_s }));
        Ref valueList = CSSValueList::createCommaSeparated(WTF::move(list));
        Ref props = MutableStyleProperties::create();
        props->setProperty(CSSPropertyAnimationName, WTF::move(valueList));

        resolver->setViewTransitionStyles(CSSSelector::PseudoElement::ViewTransitionNew, name, props);
    }

    if (!capturedElement.oldImage || !capturedElement.newElement)
        return;

    // group animation name rule
    {
        Ref list = CSSValueList::createCommaSeparated(CSSCustomIdentValue::create(CSS::CustomIdent { makeAtomString("-ua-view-transition-group-anim-"_s, name) }));
        Ref props = MutableStyleProperties::create();
        props->setProperty(CSSPropertyAnimationName, WTF::move(list));

        resolver->setViewTransitionStyles(CSSSelector::PseudoElement::ViewTransitionGroup, name, props);
    }

    // image pair isolation rule
    {
        Ref props = MutableStyleProperties::create();
        props->setProperty(CSSPropertyIsolation, CSSKeywordValue::create(CSSValueID::CSSValueIsolate));

        resolver->setViewTransitionStyles(CSSSelector::PseudoElement::ViewTransitionImagePair, name, props);
    }

    if (!capturedElement.oldState.properties)
        return;

    // group keyframes
    static constexpr auto keyframeProperties = WTF::toArray<CSSPropertyID>({
        CSSPropertyWidth,
        CSSPropertyHeight,
        CSSPropertyTransform,
        CSSPropertyBackdropFilter,
    });
    Ref keyframe = StyleRuleKeyframe::create(protect(capturedElement.oldState.properties)->copyProperties(keyframeProperties));
    keyframe->setKeyText("from"_s);

    Ref keyframes = StyleRuleKeyframes::create(AtomString(makeString("-ua-view-transition-group-anim-"_s, name)));
    keyframes->wrapperAppendKeyframe(WTF::move(keyframe));

    // Register through the document scope so the keyframes are re-established if the resolver
    // is recreated (e.g. by a stylesheet mutation) during the transition. The keyframes are
    // discarded when the transition ends and the view transition styles are cleared.
    Style::documentScope(*m_transition.document()).addViewTransitionKeyframes(WTF::move(keyframes));
}

// https://drafts.csswg.org/css-view-transitions/#setup-transition-pseudo-elements
void RenderViewTransition::setupTransitionPseudoElements()
{
    m_transition.document()->setHasViewTransitionPseudoElementTree(true);

    for (auto& [name, capturedElement] : m_namedElements.map())
        setupDynamicStyleSheet(name, capturedElement);
}

ExceptionOr<void> RenderViewTransition::checkForViewportSizeChange()
{
    CheckedPtr view = renderViewOf(*(m_transition.document()));
    if (!view)
        return Exception { ExceptionCode::InvalidStateError, "Skipping view transition because viewport size changed."_s };

    RefPtr host = m_transition.document()->host();
    if (view->sizeForCSSLargeViewportUnits() != m_transition.m_initialLargeViewportSize || m_transition.m_initialPageZoom != (view->frameView().documentToAbsoluteScaleFactor()))
        return Exception { ExceptionCode::InvalidStateError, "Skipping view transition because viewport size changed."_s };
    return { };
}

// https://drafts.csswg.org/css-view-transitions/#activate-view-transition
void RenderViewTransition::activateViewTransition()
{
    if (m_transition.m_phase == ViewTransitionPhase::Done)
        return;

    protect(m_transition.document())->clearRenderingIsSuppressedForViewTransition();

    // Ensure style & layout are up-to-date.
    protect(m_transition.document())->updateLayoutIgnorePendingStylesheets();

    auto checkSize = checkForViewportSizeChange();
    if (checkSize.hasException()) {
        m_transition.skipViewTransition(checkSize.releaseException());
        return;
    }

    auto checkFailure = captureNewState();
    if (checkFailure.hasException()) {
        m_transition.skipViewTransition(checkFailure.releaseException());
        return;
    }

    setupTransitionPseudoElements();

    for (auto& [name, capturedElement] : m_namedElements.map()) {
        if (auto newStyleable = capturedElement->newElement.styleable())
            StyleCompose::StyleableRenderAdapter::setCapturedInViewTransition(*newStyleable, name);
    }

    if (RefPtr documentElement = m_transition.document()->documentElement())
        documentElement->invalidateStyle();

    m_transition.m_phase = ViewTransitionPhase::Animating;

    // Don't read pseudo-element styles, since that happened
    // as part of captureNewState.
    updatePseudoElementStylesWrite();
    updatePseudoElementRenderers();
}

// https://drafts.csswg.org/css-view-transitions/#handle-transition-frame-algorithm
void RenderViewTransition::handleTransitionFrame()
{
    if (!m_transition.document())
        return;

    RefPtr documentElement = m_transition.document()->documentElement();
    if (!documentElement)
        return;

    auto checkForActiveAnimations = [&](const Style::PseudoElementIdentifier& pseudoElementIdentifier) {
        if (!documentElement->animations(pseudoElementIdentifier))
            return false;

        RefPtr timeline = DOMLayerRegistry::animation().timeline(*protect(m_transition.document()));
        RELEASE_ASSERT(timeline);
        for (auto& animation : *documentElement->animations(pseudoElementIdentifier)) {
            auto playState = animation->playState();
            if (playState == WebAnimation::PlayState::Paused || playState == WebAnimation::PlayState::Running)
                return true;
            if (timeline->hasPendingAnimationEventForAnimation(animation))
                return true;
        }
        return false;
    };

    bool hasActiveAnimations = checkForActiveAnimations({ PseudoElementType::ViewTransition });

    for (auto& name : m_namedElements.keys()) {
        if (hasActiveAnimations)
            break;
        hasActiveAnimations = checkForActiveAnimations({ PseudoElementType::ViewTransitionGroup, name })
            || checkForActiveAnimations({ PseudoElementType::ViewTransitionImagePair, name })
            || checkForActiveAnimations({ PseudoElementType::ViewTransitionNew, name })
            || checkForActiveAnimations({ PseudoElementType::ViewTransitionOld, name });
    }

    if (!hasActiveAnimations) {
        m_transition.m_phase = ViewTransitionPhase::Done;
        clearViewTransition();
        return;
    }

    auto checkSize = checkForViewportSizeChange();
    if (checkSize.hasException()) {
        m_transition.skipViewTransition(checkSize.releaseException());
        return;
    }

    auto checkPseudoStyles = updatePseudoElementStylesRead();
    if (checkPseudoStyles.hasException()) {
        m_transition.skipViewTransition(checkPseudoStyles.releaseException());
        return;
    }

    updatePseudoElementStylesWrite();
    updatePseudoElementRenderers();
}

// https://drafts.csswg.org/css-view-transitions/#clear-view-transition-algorithm
void RenderViewTransition::clearViewTransition()
{
    if (!m_transition.document())
        return;

    Ref document = *m_transition.document();
    ASSERT(document->activeViewTransition() == &m_transition);

    for (auto& [name, capturedElement] : m_namedElements.map()) {
        if (auto newStyleable = capturedElement->newElement.styleable())
            StyleCompose::StyleableRenderAdapter::setCapturedInViewTransition(*newStyleable, nullAtom());
    }

    document->setHasViewTransitionPseudoElementTree(false);
    Style::documentScope(document.get()).clearViewTransitionStyles();
    document->setActiveViewTransition(nullptr);

    if (RefPtr documentElement = document->documentElement())
        documentElement->invalidateStyle();
}

// https://drafts.csswg.org/css-view-transitions-1/#snapshot-containing-block
LayoutRect RenderViewTransition::containingBlockRect()
{
    RefPtr document = m_transition.document();
    if (!document)
        return { };
    RefPtr frameView = document->frameView();
    if (!frameView)
        return { };
    // FIXME: Bug 285400 - Correctly account for insets.
    return { LayoutPoint { }, frameView->visibleContentRectIncludingScrollbars().size() };
}


// Rounds the x/y translation components to the nearest pixel (for non-perspective)
// transforms, and returns the subpixel offset that was removed.
static LayoutSize snapTransformationTranslationToDevicePixels(TransformationMatrix& matrix, float deviceScaleFactor)
{
    if (matrix.hasPerspective())
        return { };

    LayoutSize oldTranslation(matrix.m41(), matrix.m42());
    matrix.setM41(std::round(matrix.m41() * deviceScaleFactor) / deviceScaleFactor);
    matrix.setM42(std::round(matrix.m42() * deviceScaleFactor) / deviceScaleFactor);
    return oldTranslation - LayoutSize(matrix.m41(), matrix.m42());
}


void RenderViewTransition::copyElementBaseProperties(RenderLayerModelObject& renderer, CapturedElement::State& output)
{
    std::optional<const Styleable> styleable = StyleCompose::StyleableRenderAdapter::fromRenderer(renderer);
    ASSERT(styleable);
    DOMStyleLayer::ComputedStyleTarget computedStyleTarget { styleable->element, false, styleable->pseudoElementIdentifier };

    static constexpr auto transitionProperties = WTF::toArray<CSSPropertyID>({
        CSSPropertyWritingMode,
        CSSPropertyDirection,
        CSSPropertyTextOrientation,
        CSSPropertyMixBlendMode,
        CSSPropertyBackdropFilter,
#if ENABLE(DARK_MODE_CSS)
        CSSPropertyColorScheme,
#endif
    });

    output.overflowRect = captureOverflowRect(renderer);
    // The resolved values (after a layout update) as getComputedStyle() reports them, through the style layer.
    output.properties = MutableStyleProperties::create(WTF::compactMap(transitionProperties, [&](auto property) -> std::optional<CSSProperty> {
        if (auto value = DOMLayerRegistry::style().computedPropertyValue(computedStyleTarget, property, DOMStyleLayer::ComputedStyleLayout::Yes, DOMStyleLayer::ComputedStyleValueType::Resolved))
            return CSSProperty(property, value.releaseNonNull());
        return std::nullopt;
    }));

    CheckedRef frameView = renderer.view().frameView();

    RefPtr documentElement = renderer.document().documentElement();
    if (!documentElement)
        return;
    CheckedPtr documentElementRenderer = documentElement->renderer();
    if (!documentElementRenderer)
        return;

    if (renderer.isDocumentElementRenderer()) {
        output.size.setWidth(containingBlockRect().width());
        output.size.setHeight(containingBlockRect().height());
        output.isRootElement = true;
    } else if (CheckedPtr renderBox = dynamicDowncast<RenderBoxModelObject>(&renderer)) {
        output.isRootElement = false;
        output.size = renderBox->borderBoundingBox().size();

        auto transformState = renderer.viewTransitionTransform();
        TransformationMatrix transform;
        if (transformState.accumulatedTransform()) {
            transform = *transformState.accumulatedTransform();
            output.subpixelOffset = { };
        } else {
            transform.translate(transformState.accumulatedOffset().width(), transformState.accumulatedOffset().height());
            output.subpixelOffset = snapTransformationTranslationToDevicePixels(transform, protect(renderer.document())->deviceScaleFactor());
        }

        output.layerToLayoutOffset = layerToLayoutOffset(renderer);
        transform.translate(output.layerToLayoutOffset.x(), output.layerToLayoutOffset.y());

        auto offset = -toFloatSize(frameView->visibleContentRect().location());
        transform.translateRight(offset.width(), offset.height());

        auto mapped = transform.mapRect(output.overflowRect);
        output.intersectsViewport = mapped.intersects(frameView->boundsRect());

        // Apply the inverse of what will be added by the default value of 'transform-origin',
        // since the computed transform has already included it.
        transform.translate(output.size.width() / 2, output.size.height() / 2);
        transform.translateRight(-output.size.width() / 2, -output.size.height() / 2);

        // Factor out the zoom from the nearest common ancestor of the captured element and the view transition
        // pseudo tree (the document element), so that it doesn't get applied a second time when rendering the
        // snapshots.
        transform.unzoom(documentElementRenderer->style().usedZoom());

        Ref transformListValue = CSSTransformListValue::create(Style::createCSSValue(CSSValuePool::singleton(), documentElementRenderer->style(), transform));
        protect(output.properties)->setProperty(CSSPropertyTransform, WTF::move(transformListValue));
    }

    // Factor out the zoom from the nearest common ancestor of the captured element and the view transition
    // pseudo tree (the document element), so that it doesn't get applied a second time when rendering the
    // snapshots.
    LayoutSize cssSize = Style::adjustLayoutSizeForAbsoluteZoom(output.size, documentElementRenderer->style());
    protect(output.properties)->setProperty(CSSPropertyWidth, CSSPrimitiveValue::create(cssSize.width(), CSSUnitType::CSS_PX));
    protect(output.properties)->setProperty(CSSPropertyHeight, CSSPrimitiveValue::create(cssSize.height(), CSSUnitType::CSS_PX));
}

// https://drafts.csswg.org/css-view-transitions-1/#update-pseudo-element-styles
// Perform all reads required without making any mutations
ExceptionOr<void> RenderViewTransition::updatePseudoElementStylesRead()
{
    RefPtr document = m_transition.document();
    if (!document)
        return { };

    document->updateLayoutIgnorePendingStylesheets();

    for (auto& [name, capturedElement] : m_namedElements.map()) {
        if (auto newStyleable = capturedElement->newElement.styleable()) {
            CheckedPtr renderer = dynamicDowncast<RenderBoxModelObject>(StyleCompose::StyleableRenderAdapter::renderer(*newStyleable));
            if (!renderer || rendererIsFragmented(*renderer))
                return Exception { ExceptionCode::InvalidStateError, "One of the transitioned elements is longer renderer or is fragmented."_s };

            copyElementBaseProperties(*renderer, capturedElement->newState);
        }
    }
    return { };
}

// https://drafts.csswg.org/css-view-transitions-1/#update-pseudo-element-styles
// Writes all the new styles using the data from the read pass.
void RenderViewTransition::updatePseudoElementStylesWrite()
{
    RefPtr document = m_transition.document();
    if (!document)
        return;

    bool changed = false;
    for (auto& [name, capturedElement] : m_namedElements.map())
        changed |= updatePropertiesForGroupPseudo(capturedElement, name);

    if (changed) {
        if (RefPtr documentElement = document->documentElement())
            documentElement->invalidateStyle();
    }
}

ExceptionOr<void> RenderViewTransition::updatePseudoElementRenderers()
{
    RefPtr document = m_transition.document();
    if (!document)
        return { };

    RefPtr documentElement = document->documentElement();
    if (!documentElement)
        return { };

    document->updateStyleIfNeededIgnoringPendingStylesheets();

    for (auto& [name, capturedElement] : m_namedElements.map()) {
        if (auto newStyleable = capturedElement->newElement.styleable()) {
            // FIXME: Also check fragmented content here.
            CheckedPtr renderer = dynamicDowncast<RenderBoxModelObject>(StyleCompose::StyleableRenderAdapter::renderer(*newStyleable));
            if (!renderer || renderer->isSkippedContent())
                return Exception { ExceptionCode::InvalidStateError, "One of the transitioned elements has become hidden."_s };

            Styleable styleable(*documentElement, Style::PseudoElementIdentifier { PseudoElementType::ViewTransitionNew, name });
            if (CheckedPtr viewTransitionCapture = dynamicDowncast<RenderViewTransitionCapture>(StyleCompose::StyleableRenderAdapter::renderer(styleable))) {
                if (viewTransitionCapture->setCapturedSize(capturedElement->newState.size, capturedElement->newState.overflowRect, capturedElement->newState.layerToLayoutOffset))
                    viewTransitionCapture->setNeedsLayout();

                RefPtr<ImageBuffer> image;
                if (!viewTransitionCapture->canUseExistingLayers()) {
                    document->updateLayoutIgnorePendingStylesheets();
                    if (RefPtr host = document->host())
                        image = host->snapshotElementForViewTransition(*renderer, capturedElement->newState.overflowRect, { });
                } else if (auto* layer = renderer->isDocumentElementRenderer() ? renderer->view().layer() : renderer->layer())
                    layer->setNeedsCompositingGeometryUpdate();
                viewTransitionCapture->setImage(image);
            }
        }
    }

    return { };
}

RenderViewTransitionCapture* ViewTransition::viewTransitionNewPseudoForCapturedElement(RenderLayerModelObject& renderer)
{
    auto styleable = StyleCompose::StyleableRenderAdapter::fromRenderer(renderer);
    if (!styleable)
        return nullptr;
    auto capturedName = styleable->element.viewTransitionCapturedName(styleable->pseudoElementIdentifier);
    if (capturedName.isNull())
        return nullptr;

    Styleable pseudoStyleable(*renderer.document().documentElement(), Style::PseudoElementIdentifier { PseudoElementType::ViewTransitionNew, capturedName });
    return dynamicDowncast<RenderViewTransitionCapture>(StyleCompose::StyleableRenderAdapter::renderer(pseudoStyleable));
}

bool RenderViewTransition::documentElementIsCaptured() const
{
    auto* document = m_transition.document();
    if (!document)
        return false;

    auto* documentElement = document->documentElement();
    if (!documentElement)
        return false;

    auto* renderer = documentElement->renderer();
    if (!renderer)
        return false;

    return renderer->capturedInViewTransition();
}


const OrderedNamedElementsMap& ViewTransition::namedElements() const
{
    return RenderViewTransition::namedElements(const_cast<ViewTransition&>(*this));
}

LayoutRect ViewTransition::containingBlockRect()
{
    return RenderViewTransition(*this).containingBlockRect();
}

ExceptionOr<void> RenderDOMServices::captureOldViewTransitionState(ViewTransition& transition)
{
    return RenderViewTransition(transition).captureOldState();
}
void RenderDOMServices::activateViewTransition(ViewTransition& transition)
{
    RenderViewTransition(transition).activateViewTransition();
}
void RenderDOMServices::handleViewTransitionFrame(ViewTransition& transition)
{
    RenderViewTransition(transition).handleTransitionFrame();
}
void RenderDOMServices::clearViewTransition(ViewTransition& transition)
{
    RenderViewTransition(transition).clearViewTransition();
}
bool RenderDOMServices::viewTransitionDocumentElementIsCaptured(const ViewTransition& transition)
{
    return RenderViewTransition(const_cast<ViewTransition&>(transition)).documentElementIsCaptured();
}
const OrderedHashSet<AtomString>& RenderDOMServices::viewTransitionCapturedNames(const ViewTransition& transition)
{
    return transition.namedElements().keys();
}

std::optional<ViewTransitionCapturedFacts> RenderDOMServices::viewTransitionCapturedElementFacts(const ViewTransition& transition, const AtomString& name)
{
    auto* captured = transition.namedElements().find(name);
    if (!captured)
        return std::nullopt;
    return ViewTransitionCapturedFacts { captured->classList.span(), !!captured->newElement, captured->oldImage.has_value() };
}

} // namespace WebCore
