/*
 * Copyright (C) 2004 Zack Rusin <zack@kde.org>
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2007 Alexey Proskuryakov <ap@webkit.org>
 * Copyright (C) 2007 Nicholas Shanks <webkit@nickshanks.com>
 * Copyright (C) 2011 Sencha, Inc. All rights reserved.
 * Copyright (C) 2013 Adobe Systems Incorporated. All rights reserved.
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA
 * 02110-1301  USA
 */

#include "config.h"
#include "StyleUsedValueExtractor.h"
#include "ComputedStyleSerializer.h"
#include "FontKeywordSizeInlines.h"
#include "StyleUsedValueExtractorCustom.h"

#include "AnimationTimelinesController.h"
#include "CSSProperty.h"
#include "CSSRegisteredCustomProperty.h"
#include "CSSSerializationContext.h"
#include "CSSValuePool.h"
#include "ComposedTreeAncestorIterator.h"
#include "ContainerNodeInlines.h"
#include "DeprecatedCSSOMValue.h"
#include "DocumentAnimationExtension.h"
#include "FontCascade.h"
#include "HTMLFrameOwnerElement.h"
#include "KeyframeEffectStack.h"
#include "NodeRenderStyle.h"
#include "PseudoElementIdentifier.h"
#include "RenderBoxInlines.h"
#include "RenderElementInlines.h"
#include "RenderObjectInlines.h"
#include "RenderStageServices.h"
#include "RenderView.h"
#include "RenderViewOf.h"
#include "RendererFreeDocumentUpdateDriver.h"
#include "SVGElement.h"
#include "ShorthandSerializer.h"
#include "StyleAnimationCoordinator.h"
#include "StyleCustomProperty.h"
#include "StyleCustomPropertyRegistry.h"
#include "StyleDOMServices.h"
#include "StyleDocumentScope.h"
#include "StyleExtractorGenerated.h"
#include "StyleInterpolation.h"
#include "StylePipeline.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePropertyShorthand.h"
#include "StyleResolver.h"
#include "StyleZoomPrimitivesInlines.h"
#include "Styleable.h"
#include "StyleableRenderAdapter.h"

namespace WebCore {
namespace StyleCompose {
using namespace Style;

// Define this to 1 to enable validation of direct serialization against serialization using CSSValue.
#define VALIDATE_DIRECT_COMPUTED_VALUE_SERIALIZATION 0

DEFINE_ALLOCATOR_WITH_HEAP_IDENTIFIER(StyleUsedValueExtractor);

enum class AdjustPixelValuesForComputedStyle : bool { No, Yes };
enum class ForcedLayout : uint8_t { No, Yes, ParentDocument };

using PhysicalDirection = BoxSide;
using FlowRelativeDirection = LogicalBoxSide;

static Element* NODELETE styleElementForNode(Node* node)
{
    if (!node)
        return nullptr;
    if (auto* element = dynamicDowncast<Element>(*node))
        return element;
    return composedTreeAncestors(*node).first();
}

StyleUsedValueExtractor::StyleUsedValueExtractor(Node* node, bool allowVisitedStyle, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
    : StyleUsedValueExtractor(styleElementForNode(node), allowVisitedStyle, pseudoElementIdentifier)
{
}

StyleUsedValueExtractor::StyleUsedValueExtractor(Node* node, bool allowVisitedStyle)
    : StyleUsedValueExtractor(node, allowVisitedStyle, std::nullopt)
{
}

StyleUsedValueExtractor::StyleUsedValueExtractor(Element* element, bool allowVisitedStyle, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
    : m_element(element)
    , m_pseudoElementIdentifier(pseudoElementIdentifier)
    , m_allowVisitedStyle(allowVisitedStyle)
{
}

StyleUsedValueExtractor::StyleUsedValueExtractor(Element* element, bool allowVisitedStyle)
    : StyleUsedValueExtractor(element, allowVisitedStyle, std::nullopt)
{
}

RefPtr<CSSValue> StyleUsedValueExtractor::getFontSizeCSSValuePreferringKeyword() const
{
    RefPtr element = m_element;
    if (!element)
        return nullptr;

    protect(element->document())->updateLayoutIgnorePendingStylesheets();

    auto* style = element->computedStyle(m_pseudoElementIdentifier);
    if (!style)
        return nullptr;

    if (auto sizeIdentifier = keywordSizeAsIdentifier(style->fontDescription()))
        return CSSKeywordValue::create(sizeIdentifier);

    return CSSPrimitiveValue::create(adjustFloatForAbsoluteZoom(style->fontDescription().computedSize(), *style), CSSUnitType::CSS_PX);
}

bool StyleUsedValueExtractor::useFixedFontDefaultSize() const
{
    RefPtr element = m_element;
    if (!element)
        return false;

    auto* style = element->computedStyle(m_pseudoElementIdentifier);
    if (!style)
        return false;

    return style->fontDescription().useFixedDefaultSize();
}

const RenderElement* StyleUsedValueExtractor::computeRenderer() const
{
    RefPtr element = m_element;
    if (!element)
        return nullptr;
    if (m_pseudoElementIdentifier)
        return StyleableRenderAdapter::renderer(Styleable(*element, m_pseudoElementIdentifier));
    if (element->hasDisplayContents())
        return nullptr;
    return element->renderer();
}

static inline bool hasValidStyleForProperty(Element& element, CSSPropertyID propertyID)
{
    if (element.styleValidity() != Style::Validity::Valid)
        return false;
    if (element.document().hasPendingFullStyleRebuild())
        return false;
    if (!element.document().childNeedsStyleRecalc())
        return true;

    if (auto* keyframeEffectStack = Styleable(element, { }).keyframeEffectStack()) {
        if (keyframeEffectStack->containsProperty(propertyID))
            return false;
    }

    auto isQueryContainer = [&](Element& element) {
        auto* style = element.renderStyle();
        return style && style->containerType().hasSizeContainment();
    };

    if (isQueryContainer(element))
        return false;

    const auto* currentElement = &element;
    for (auto& ancestor : composedTreeAncestors(element)) {
        if (ancestor.styleValidity() != Style::Validity::Valid)
            return false;

        if (isQueryContainer(ancestor))
            return false;

        if (ancestor.directChildNeedsStyleRecalc() && currentElement->styleIsAffectedByPreviousSibling())
            return false;

        currentElement = &ancestor;
    }

    return true;
}

// Whether nothing lays the document out, so that no box has a size: a document that is not composed, in a program that composes
// others, or one composed without a layout engine. It gets the answers of the style layer
// (StyleDOMServices::computedPropertyValue()): computed values.
static bool hasNoUsedValues(const Document& document)
{
    if (isRendererFree(document))
        return true;
    CheckedPtr view = renderViewOf(document);
    return view && layoutServiceNeverInstalled(*view);
}

// Resolves the computed style of an element of such a document, if it is missing or out of date.
static void updateComputedStyle(Element& element)
{
    if (element.isConnected())
        StyleDOMServices::singleton().resolveComputedStyle(element, ResolveComputedStyleMode::Normal);
}

bool StyleUsedValueExtractor::updateStyleIfNeededForProperty(Element& element, CSSPropertyID propertyID)
{
    Ref document = element.document();

    if (hasNoUsedValues(document)) {
        updateComputedStyle(element);
        return true;
    }

    Style::documentScope(document.get()).flushPendingUpdate();

    auto hasValidStyle = [&] {
        auto shorthand = shorthandForProperty(propertyID);
        if (shorthand.length()) {
            for (auto longhand : shorthand) {
                if (!hasValidStyleForProperty(element, longhand))
                    return false;
            }
            return true;
        }
        return hasValidStyleForProperty(element, propertyID);
    }();

    // Where a program moves the time of the animations, the first style read after a change is a style change event for the whole
    // document, also when the style that is read did not change: the transitions of other elements start now (docs/DECISIONS.md,
    // "animtimeline: what it reads, and what it leaves to others"). A page has its events when it is rendered.
    auto readIsStyleChangeEvent = [&] {
        CheckedPtr controller = DocumentAnimationExtension::timelinesController(document);
        return controller && controller->isDrivenByHost();
    };
    if (hasValidStyle && !readIsStyleChangeEvent())
        return false;

    document->updateStyleIfNeeded();
    return true;
}

static inline const Style::ComputedStyle* computeRenderStyleForProperty(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, CSSPropertyID propertyID, std::unique_ptr<Style::ComputedStyle>& ownedStyle)
{
    if (Style::Interpolation::isAccelerated(propertyID, element.document().settings())) {
        Styleable styleable(element, pseudoElementIdentifier);
        if (StyleableRenderAdapter::renderer(styleable) && StyleAnimationCoordinator::isRunningAcceleratedAnimationOfProperty(styleable, propertyID)) {
            ownedStyle = StyleableRenderAdapter::renderer(styleable)->animatedStyle();
            return ownedStyle.get();
        }
    }

    return element.computedStyle(pseudoElementIdentifier);
}

const Style::ComputedStyle* StyleUsedValueExtractor::computeStyleForCustomProperty(std::unique_ptr<Style::ComputedStyle>& ownedStyle) const
{
    RefPtr element = m_element;
    if (!element)
        return nullptr;

    updateStyleIfNeededForProperty(*element, CSSPropertyCustom);

    auto* style = computeRenderStyleForProperty(*element, m_pseudoElementIdentifier, CSSPropertyCustom, ownedStyle);
    if (!style)
        return nullptr;

    Ref document = element->document();

    if (document->hasStyleWithViewportUnits()) {
        if (RefPtr owner = document->ownerElement()) {
            protect(owner->document())->updateLayout();
            style = computeRenderStyleForProperty(*element, m_pseudoElementIdentifier, CSSPropertyCustom, ownedStyle);
        }
    }

    return style;
}

RefPtr<CSSValue> StyleUsedValueExtractor::customPropertyValue(const AtomString& propertyName) const
{
    std::unique_ptr<Style::ComputedStyle> ownedStyle;
    auto* style = computeStyleForCustomProperty(ownedStyle);
    if (!style)
        return nullptr;

    return ComputedStyleSerializer::customPropertyValue(*style, propertyName, CSSValuePool::singleton());
}

RefPtr<DeprecatedCSSOMValue> StyleUsedValueExtractor::customPropertyValueDeprecatedCSSOMValue(const AtomString& propertyName, CSSStyleDeclaration& owner) const
{
    std::unique_ptr<Style::ComputedStyle> ownedStyle;
    auto* style = computeStyleForCustomProperty(ownedStyle);
    if (!style)
        return nullptr;

    RefPtr value = style->customPropertyValue(propertyName);
    if (!value)
        return nullptr;

    return value->propertyValueDeprecatedCSSOMWrapper(CSSValuePool::singleton(), owner, *style);
}

WTF::String StyleUsedValueExtractor::customPropertyValueSerialization(const AtomString& propertyName, const CSS::SerializationContext& serializationContext) const
{
    std::unique_ptr<Style::ComputedStyle> ownedStyle;
    if (auto* style = computeStyleForCustomProperty(ownedStyle))
        return customPropertyValueSerializationInStyle(*style, propertyName, serializationContext);
    return emptyString();
}

WTF::String StyleUsedValueExtractor::customPropertyValueSerializationInStyle(const Style::ComputedStyle& style, const AtomString& propertyName, const CSS::SerializationContext& serializationContext) const
{
    return ComputedStyleSerializer::customPropertyValueSerialization(style, propertyName, serializationContext);
}

static bool isLayoutDependent(CSSPropertyID propertyID, const Style::ComputedStyle* style, const RenderObject* renderer)
{
    auto isNonReplacedInline = [](auto& renderer) {
        return renderer.isInline() && !renderer.isBlockLevelReplacedOrAtomicInline();
    };

    auto formattingContextRootStyle = [](auto& renderer) -> const Style::ComputedStyle& {
        if (auto* ancestorToUse = (renderer.isFlexItem() || renderer.isGridItem()) ? renderer.parent() : renderer.containingBlock())
            return ancestorToUse->style();
        ASSERT_NOT_REACHED();
        return renderer.style();
    };

    auto mapLogicalToPhysicalPaddingProperty = [&](auto direction, auto& renderer) -> CSSPropertyID {
        switch (mapSideLogicalToPhysical(formattingContextRootStyle(renderer).writingMode(), direction)) {
        case PhysicalDirection::Top:
            return CSSPropertyPaddingTop;
        case PhysicalDirection::Right:
            return CSSPropertyPaddingRight;
        case PhysicalDirection::Bottom:
            return CSSPropertyPaddingBottom;
        case PhysicalDirection::Left:
            return CSSPropertyPaddingLeft;
        default:
            ASSERT_NOT_REACHED();
            return CSSPropertyInvalid;
        }
    };

    auto paddingIsLayoutDependent = []<auto lengthGetter>(auto* style, auto* renderer) -> bool {
        return renderer && style && renderer->isRenderBox() && !(style->*lengthGetter)().isFixed();
    };

    switch (propertyID) {
    case CSSPropertyTop:
    case CSSPropertyBottom:
    case CSSPropertyLeft:
    case CSSPropertyRight:
    case CSSPropertyInsetBlockStart:
    case CSSPropertyInsetBlockEnd:
    case CSSPropertyInsetInlineStart:
    case CSSPropertyInsetInlineEnd:
        return renderer && style && renderer->isRenderBox();
    case CSSPropertyWidth:
    case CSSPropertyHeight:
    case CSSPropertyInlineSize:
    case CSSPropertyBlockSize:
    case CSSPropertySize:
        if (!renderer)
            return false;
        if (renderer->isSVGRenderer()) {
            // In SVG, width/height are geometry properties that only apply to specific elements.
            return renderer->isRenderOrLegacyRenderSVGRoot()
                || renderer->isRenderOrLegacyRenderSVGImage()
                || renderer->isRenderOrLegacyRenderSVGForeignObject()
                || renderer->isRenderOrLegacyRenderSVGRect();
        }
        return !isNonReplacedInline(*renderer);
    case CSSPropertyMargin:
    case CSSPropertyMarginBlock:
    case CSSPropertyMarginBlockStart:
    case CSSPropertyMarginBlockEnd:
    case CSSPropertyMarginInline:
    case CSSPropertyMarginInlineStart:
    case CSSPropertyMarginInlineEnd:
    case CSSPropertyMarginTop:
    case CSSPropertyMarginRight:
    case CSSPropertyMarginBottom:
    case CSSPropertyMarginLeft:
        return renderer && renderer->isRenderBox();
    case CSSPropertyPerspectiveOrigin:
    case CSSPropertyTransformOrigin:
    case CSSPropertyTransform:
    case CSSPropertyFilter: // Why are filters layout-dependent?
    case CSSPropertyBackdropFilter: // Why are backdrop-filters layout-dependent?
    case CSSPropertyWebkitBackdropFilter: // Why are backdrop-filters layout-dependent?
        return true;
    case CSSPropertyPadding:
        return isLayoutDependent(CSSPropertyPaddingBlock, style, renderer) || isLayoutDependent(CSSPropertyPaddingInline, style, renderer);
    case CSSPropertyPaddingBlock:
        return isLayoutDependent(CSSPropertyPaddingBlockStart, style, renderer) || isLayoutDependent(CSSPropertyPaddingBlockEnd, style, renderer);
    case CSSPropertyPaddingInline:
        return isLayoutDependent(CSSPropertyPaddingInlineStart, style, renderer) || isLayoutDependent(CSSPropertyPaddingInlineEnd, style, renderer);
    case CSSPropertyPaddingBlockStart:
        if (auto* renderBox = dynamicDowncast<RenderBox>(renderer))
            return isLayoutDependent(mapLogicalToPhysicalPaddingProperty(FlowRelativeDirection::BlockStart, *renderBox), style, renderBox);
        return false;
    case CSSPropertyPaddingBlockEnd:
        if (auto* renderBox = dynamicDowncast<RenderBox>(renderer))
            return isLayoutDependent(mapLogicalToPhysicalPaddingProperty(FlowRelativeDirection::BlockEnd, *renderBox), style, renderBox);
        return false;
    case CSSPropertyPaddingInlineStart:
        if (auto* renderBox = dynamicDowncast<RenderBox>(renderer))
            return isLayoutDependent(mapLogicalToPhysicalPaddingProperty(FlowRelativeDirection::InlineStart, *renderBox), style, renderBox);
        return false;
    case CSSPropertyPaddingInlineEnd:
        if (auto* renderBox = dynamicDowncast<RenderBox>(renderer))
            return isLayoutDependent(mapLogicalToPhysicalPaddingProperty(FlowRelativeDirection::InlineEnd, *renderBox), style, renderBox);
        return false;
    case CSSPropertyPaddingTop:
        return paddingIsLayoutDependent.template operator()<&Style::ComputedStyle::paddingTop>(style, renderer);
    case CSSPropertyPaddingRight:
        return paddingIsLayoutDependent.template operator()<&Style::ComputedStyle::paddingRight>(style, renderer);
    case CSSPropertyPaddingBottom:
        return paddingIsLayoutDependent.template operator()<&Style::ComputedStyle::paddingBottom>(style, renderer);
    case CSSPropertyPaddingLeft:
        return paddingIsLayoutDependent.template operator()<&Style::ComputedStyle::paddingLeft>(style, renderer);
    case CSSPropertyGridTemplateColumns:
    case CSSPropertyGridTemplateRows:
    case CSSPropertyGridTemplate:
    case CSSPropertyGrid:
        return renderer && renderer->isRenderGrid();
    default:
        return false;
    }
}

const Style::ComputedStyle* StyleUsedValueExtractor::computeStyle(CSSPropertyID propertyID, UpdateLayout updateLayout, std::unique_ptr<Style::ComputedStyle>& ownedStyle) const
{
    RefPtr element = m_element.get();
    if (!element)
        return nullptr;

    if (!isExposed(propertyID, element->document().settings())) {
        // Exit quickly, and avoid us ever having to update layout in this case.
        return nullptr;
    }

    if (hasNoUsedValues(protect(element->document()))) {
        updateComputedStyle(*element);
        return element->computedStyle(m_pseudoElementIdentifier);
    }

    const Style::ComputedStyle* style = nullptr;
    auto forcedLayout = ForcedLayout::No;

    if (updateLayout == UpdateLayout::Yes) {
        Ref document = element->document();

        updateStyleIfNeededForProperty(*element, propertyID);
        auto renderer = computeRenderer();
        if (propertyID == CSSPropertyDisplay && !renderer) {
            RefPtr svgElement = dynamicDowncast<SVGElement>(*element);
            if (svgElement && !svgElement->isValid())
                return nullptr;
        }

        style = computeRenderStyleForProperty(*element, m_pseudoElementIdentifier, propertyID, ownedStyle);

        forcedLayout = [&] {
            // FIXME: Some of these cases could be narrowed down or optimized better.
            if (isLayoutDependent(propertyID, style, renderer))
                return ForcedLayout::Yes;
            // FIXME: Why?
            if (element->isInShadowTree())
                return ForcedLayout::Yes;
            if (!document->ownerElement())
                return ForcedLayout::No;
            if (!Style::documentScope(document.get()).resolverIfExists())
                return ForcedLayout::No;
            if (auto& ruleSets = Style::documentScope(document.get()).resolverIfExists()->ruleSets(); ruleSets.hasViewportDependentMediaQueries() || ruleSets.hasContainerQueries())
                return ForcedLayout::Yes;
            // FIXME: Can we limit this to properties whose computed length value derived from a viewport unit?
            if (document->hasStyleWithViewportUnits())
                return ForcedLayout::ParentDocument;
            return ForcedLayout::No;
        }();

        if (forcedLayout == ForcedLayout::Yes)
            document->updateLayoutIgnorePendingStylesheets({ LayoutOptions::TreatContentVisibilityHiddenAsVisible, LayoutOptions::TreatContentVisibilityAutoAsVisible }, element.get());
        else if (forcedLayout == ForcedLayout::ParentDocument) {
            if (RefPtr owner = document->ownerElement())
                protect(owner->document())->updateLayout();
            else
                forcedLayout = ForcedLayout::No;
        }
    }

    if (updateLayout == UpdateLayout::No || forcedLayout != ForcedLayout::No)
        style = computeRenderStyleForProperty(*element, m_pseudoElementIdentifier, propertyID, ownedStyle);

    return style;
}

RefPtr<CSSValue> StyleUsedValueExtractor::propertyValue(CSSPropertyID propertyID, UpdateLayout updateLayout, ExtractorState::PropertyValueType valueType) const
{
    std::unique_ptr<Style::ComputedStyle> ownedStyle;
    auto style = computeStyle(propertyID, updateLayout, ownedStyle);
    if (!style)
        return nullptr;

    if (hasNoUsedValues(protect(m_element->document())))
        return ComputedStyleSerializer::propertyValue(*style, propertyID, CSSValuePool::singleton(), m_allowVisitedStyle);

    return propertyValueInStyle(
        *style,
        propertyID,
        CSSValuePool::singleton(),
        valueType == ExtractorState::PropertyValueType::Resolved ? computeRenderer() : nullptr,
        valueType
    );
}

RefPtr<DeprecatedCSSOMValue> StyleUsedValueExtractor::propertyValueDeprecatedCSSOMValue(CSSPropertyID propertyID, CSSStyleDeclaration& owner, UpdateLayout updateLayout, ExtractorState::PropertyValueType valueType) const
{
    auto value = propertyValue(propertyID, updateLayout, valueType);
    if (!value)
        return nullptr;
    return value->createDeprecatedCSSOMWrapper(owner);
}

WTF::String StyleUsedValueExtractor::propertyValueSerialization(CSSPropertyID propertyID, const CSS::SerializationContext& serializationContext, UpdateLayout updateLayout, ExtractorState::PropertyValueType valueType) const
{
    std::unique_ptr<Style::ComputedStyle> ownedStyle;
    auto style = computeStyle(propertyID, updateLayout, ownedStyle);
    if (!style)
        return emptyString();

    if (hasNoUsedValues(protect(m_element->document())))
        return ComputedStyleSerializer::propertyValueSerialization(*style, propertyID, serializationContext, CSSValuePool::singleton(), m_allowVisitedStyle);

    auto canUseShorthandSerializerForPropertyValue = [&]() {
        switch (propertyID) {
        case CSSPropertyGap:
        case CSSPropertyGridArea:
        case CSSPropertyGridColumn:
        case CSSPropertyGridRow:
        case CSSPropertyGridTemplate:
            return true;
        default:
            return false;
        }
    };
    if (isShorthand(propertyID) && canUseShorthandSerializerForPropertyValue())
        return ShorthandSerializer(serializationContext, *this, propertyID).serialize();

    return propertyValueSerializationInStyle(
        *style,
        propertyID,
        serializationContext,
        CSSValuePool::singleton(),
        valueType == ExtractorState::PropertyValueType::Resolved ? computeRenderer() : nullptr,
        valueType
    );
}


static RefPtr<CSSValue> usedValue(UsedValueState& state, CSSPropertyID property)
{
    switch (property) {
    case CSSPropertyTop:
        return UsedPropertyAdaptor<CSSPropertyTop> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyRight:
        return UsedPropertyAdaptor<CSSPropertyRight> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyBottom:
        return UsedPropertyAdaptor<CSSPropertyBottom> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyLeft:
        return UsedPropertyAdaptor<CSSPropertyLeft> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyMarginTop:
        return UsedPropertyAdaptor<CSSPropertyMarginTop> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyMarginRight:
        return UsedPropertyAdaptor<CSSPropertyMarginRight> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyMarginBottom:
        return UsedPropertyAdaptor<CSSPropertyMarginBottom> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyMarginLeft:
        return UsedPropertyAdaptor<CSSPropertyMarginLeft> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyPaddingTop:
        return UsedPropertyAdaptor<CSSPropertyPaddingTop> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyPaddingRight:
        return UsedPropertyAdaptor<CSSPropertyPaddingRight> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyPaddingBottom:
        return UsedPropertyAdaptor<CSSPropertyPaddingBottom> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyPaddingLeft:
        return UsedPropertyAdaptor<CSSPropertyPaddingLeft> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyWidth:
        return UsedPropertyAdaptor<CSSPropertyWidth> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyHeight:
        return UsedPropertyAdaptor<CSSPropertyHeight> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyMinWidth:
        return UsedPropertyAdaptor<CSSPropertyMinWidth> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyMinHeight:
        return UsedPropertyAdaptor<CSSPropertyMinHeight> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyRotate:
        return UsedPropertyAdaptor<CSSPropertyRotate> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyScale:
        return UsedPropertyAdaptor<CSSPropertyScale> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyTranslate:
        return UsedPropertyAdaptor<CSSPropertyTranslate> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyPerspectiveOrigin:
        return UsedPropertyAdaptor<CSSPropertyPerspectiveOrigin> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyTransformOrigin:
        return UsedPropertyAdaptor<CSSPropertyTransformOrigin> { }.computedValue(state, [&](auto&& value) { return createCSSValue(state.pool, state.style, value); });
    case CSSPropertyTransform:
        return UsedValueCustom::extractTransform(state);
    case CSSPropertyGridTemplateColumns:
        return extractGridTemplateValue<GridTrackSizingDirection::Columns>(state);
    case CSSPropertyGridTemplateRows:
        return extractGridTemplateValue<GridTrackSizingDirection::Rows>(state);
    default:
        return nullptr;
    }
}

template<typename F> static decltype(auto) withUsedValues(const ComputedStyle& usedStyle, CSSPropertyID property, CSSValuePool& pool, const RenderElement* renderer, ExtractorState::PropertyValueType valueType, Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudo, bool allowVisited, F&& consume)
{
    // The root's style has the writing mode of the page, which can be the body's.
    std::unique_ptr<ComputedStyle> documentElementStyle;
    if (property == CSSPropertyWritingMode && !pseudo && &element == element.document().documentElement())
        documentElementStyle = StylePipeline::computedDocumentElementStyle(protect(element.document()), usedStyle);
    auto& style = documentElementStyle ? *documentElementStyle : usedStyle;

    HashMap<CSSPropertyID, Ref<CSSValue>> values;
    ExtractorState lower { .valueType = valueType, .style = style, .usedValues = &values, .isDocumentElement = &element == element.document().documentElement(), .allowVisitedStyle = allowVisited, .pool = pool };
    UsedValueState state { lower, renderer, element };
    auto collect = [&](auto&& collect, CSSPropertyID id) -> void {
        id = CSSProperty::resolveDirectionAwareProperty(id, style.writingMode());
        if (auto value = usedValue(state, id))
            values.set(id, value.releaseNonNull());
        else {
            for (auto longhand : shorthandForProperty(id))
                collect(collect, longhand);
        }
    };
    collect(collect, property);

    // Preserve the original background/mask layer sampling, including its pseudo-style cache.
    std::unique_ptr<ComputedStyle> ownedFillStyle;
    if (property == CSSPropertyBackground || property == CSSPropertyMask) {
        if (auto* box = element.renderer(); box && box->isComposited() && Interpolation::isAccelerated(property, element.document().settings())) {
            ownedFillStyle = box->animatedStyle();
            lower.fillLayerStyle = pseudo ? ownedFillStyle->pseudoElementStyle(*pseudo) : ownedFillStyle.get();
        } else
            lower.fillLayerStyle = element.computedStyle(pseudo);
    }
    return consume(lower);
}

RefPtr<CSSValue> StyleUsedValueExtractor::propertyValueInStyle(const Style::ComputedStyle& style, CSSPropertyID propertyID, CSSValuePool& cssValuePool, const RenderElement* renderer, ExtractorState::PropertyValueType valueType) const
{
    ASSERT(isExposed(propertyID, m_element->document().settings()));

    return withUsedValues(style, propertyID, cssValuePool, renderer, valueType, *m_element, m_pseudoElementIdentifier, m_allowVisitedStyle, [&](auto& state) {
        return ComputedStyleSerializer::propertyValue(state, propertyID);
    });
}

WTF::String StyleUsedValueExtractor::propertyValueSerializationInStyle(const Style::ComputedStyle& style, CSSPropertyID propertyID, const CSS::SerializationContext& serializationContext, CSSValuePool& cssValuePool, const RenderElement* renderer, ExtractorState::PropertyValueType valueType) const
{
    ASSERT(isExposed(propertyID, m_element->document().settings()));
    return withUsedValues(style, propertyID, cssValuePool, renderer, valueType, *m_element, m_pseudoElementIdentifier, m_allowVisitedStyle, [&](auto& state) {
        return ComputedStyleSerializer::propertyValueSerialization(state, propertyID, serializationContext);
    });
}

bool StyleUsedValueExtractor::propertyMatches(CSSPropertyID propertyID, const CSSValue* value) const
{
    if (!m_element)
        return false;
    if (propertyID == CSSPropertyFontSize) {
        if (auto* keywordValue = dynamicDowncast<CSSKeywordValue>(*value)) {
            protect(m_element->document())->updateLayoutIgnorePendingStylesheets();
            if (auto* style = protect(m_element)->computedStyle(m_pseudoElementIdentifier)) {
                if (CSSValueID sizeIdentifier = keywordSizeAsIdentifier(style->fontDescription())) {
                    if (keywordValue->valueID() == sizeIdentifier)
                        return true;
                }
            }
        }
    }
    RefPtr computedValue = propertyValue(propertyID);
    return computedValue && value && computedValue->equals(*value);
}

Ref<MutableStyleProperties> StyleUsedValueExtractor::copyProperties(std::span<const CSSPropertyID> properties) const
{
    auto vector = WTF::compactMap(properties, [&](auto& property) -> std::optional<CSSProperty> {
        if (auto value = propertyValue(property))
            return CSSProperty(property, value.releaseNonNull());
        return std::nullopt;
    });
    return MutableStyleProperties::create(WTF::move(vector));
}

Ref<MutableStyleProperties> StyleUsedValueExtractor::copyProperties() const
{
    return MutableStyleProperties::create(WTF::compactMap(allLonghandCSSProperties(), [this] (auto property) -> std::optional<CSSProperty> {
        auto value = propertyValue(property);
        if (!value)
            return std::nullopt;
        return { { property, value.releaseNonNull() } };
    }).span());
}

} // namespace Style
} // namespace WebCore
