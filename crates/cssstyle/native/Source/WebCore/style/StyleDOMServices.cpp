// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleDOMServices.h"
#include "CSSParserContext.h"
#include "CSSParserTokenRange.h"
#include "CSSPropertyParserConsumer+Background.h"
#include "CSSPropertyParserConsumer+LengthPercentageDefinitions.h"
#include "CSSPropertyParserConsumer+MetaConsumer.h"
#include "CSSTokenizer.h"
#include "FontKeywordSizeInlines.h"
#include "StyleKeywordColor.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "DocumentSettingsValues.h"
#include "MediaQueryEvaluator.h"
#include "SizesAttributeParser.h"
#include "StyleSVGDOMServices.h"
#include "ConstantPropertyMap.h"
#include "StyleEnvironment.h"
#include "MediaQueryMatcher.h"
#include "StyleFontSizeFunctions.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleCustomPropertyRegistry.h"

#include "CSSFontSelector.h"
#include "CSSSerializationContext.h"
#include "CSSKeywordValueInlines.h"
#include "CSSValue.h"
#include "DeprecatedCSSOMValue.h"
#include "MutableStyleProperties.h"
#include "ComputedStyleSerializer.h"
#include "CSSProperty.h"
#include "CSSPropertyNames.h"
#include "CSSValuePool.h"
#include "CSSStyleRule.h"
#include "RuleData.h"
#include "CSSFontFaceSet.h"
#include "DOMLayerRegistry.h"
#include "ComposedTreeAncestorIterator.h"
#include "ComposedTreeIterator.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "DocumentSettingsValues.h"
#include "DocumentUpdateDriver.h"
#include "Element.h"
#include "ElementInlines.h"
#include "ElementRareData.h"
#include "PseudoElementUtilities.h"
#include "ShadowRoot.h"
#include "StyleChange.h"
#include "StyleTransformResolver.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleDOMInvalidationClient.h"
#include "StyleDocumentScope.h"
#include "StyleScope.h"
#include "RendererFreeDocumentUpdateDriver.h"
#include <ranges>
#include <wtf/NeverDestroyed.h>
#include <wtf/Scope.h>
#include <wtf/TZoneMallocInlines.h>

#include "ConstantPropertyMap.h"
#include "StyleCustomProperty.h"

namespace WebCore {

static_assert(CSSStyleRule::maximumSelectorComponentCount == Style::RuleData::maximumSelectorComponentCount);


WTF_MAKE_TZONE_ALLOCATED_IMPL(StyleDocumentExtension);

StyleDOMServices& StyleDOMServices::singleton()
{
    static NeverDestroyed<StyleDOMServices> services;
    return services;
}

void StyleDOMServices::setUpdateDriverProvider(UpdateDriverProvider provider)
{
    ASSERT(provider);
    ASSERT(!m_updateDriverProvider || m_updateDriverProvider == provider);
    m_updateDriverProvider = provider;
}

void StyleDOMServices::setComputedValueProvider(StyleComputedValueProvider& provider)
{
    ASSERT(!m_computedValueProvider || m_computedValueProvider == &provider);
    m_computedValueProvider = &provider;
}

// The computed-value operations (getComputedStyle(), computedStyleMap()). In the integrated engine the style composer
// answers them (see StyleComputedValueProvider), because the resolved value of some properties is a used value that only
// the render tree knows. Without it, they answer from the computed styles alone, read with Style::ComputedStyleSerializer:
// a value that depends on layout is the computed value, and the resolved values that styles are enough for are given
// (RendererFreeValueReader).

namespace {

// The computed style a target names, resolved (with its ancestors) when it is missing or out of date; null for an
// element that is not connected. Pseudo-element styles are resolved on top of the element's own.
const Style::ComputedStyle* rendererFreeComputedStyle(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    if (!element.isConnected())
        return nullptr;
    if (!StyleDOMServices::singleton().resolveComputedStyle(element, ResolveComputedStyleMode::Normal))
        return nullptr;
    return element.computedStyle(pseudoElementIdentifier);
}

const Style::ComputedStyle* rendererFreeComputedStyle(const DOMStyleLayer::ComputedStyleTarget& target, CSSPropertyID propertyID)
{
    // A property the document's settings do not expose has no computed value.
    if (propertyID != CSSPropertyCustom && !isExposed(propertyID, target.element.document().settings()))
        return nullptr;
    return rendererFreeComputedStyle(target.element, target.pseudoElementIdentifier);
}

// Whether an automatic minimum size keeps the name `auto` when a script reads it. It does for the items of a flex or grid
// container and for a box with a preferred aspect ratio; elsewhere, and where there is no box, it is zero.
// https://drafts.csswg.org/css-sizing-3/#valdef-width-auto
bool automaticMinimumSizeStaysAuto(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, const Style::ComputedStyle& style)
{
    if (!style.display().doesGenerateBox())
        return false;

    // The first ancestor with a box is the parent of the element's own box, so the search goes past `display: contents`.
    // All of them are looked at, because `display: none` takes the box from everything below it.
    const Style::ComputedStyle* parentBoxStyle = nullptr;
    auto visitAncestor = [&](Element& ancestor) {
        auto* ancestorStyle = rendererFreeComputedStyle(ancestor, std::nullopt);
        if (!ancestorStyle || ancestorStyle->display() == Style::DisplayType::None)
            return false;
        if (!parentBoxStyle && ancestorStyle->display() != Style::DisplayType::Contents)
            parentBoxStyle = ancestorStyle;
        return true;
    };
    if (pseudoElementIdentifier && !visitAncestor(element))
        return false;
    for (Ref ancestor : composedTreeAncestors(element)) {
        if (!visitAncestor(ancestor))
            return false;
    }

    if (!style.aspectRatio().isAuto())
        return true;
    return parentBoxStyle && parentBoxStyle->display().isFlexibleOrGridFormattingContextBox() && !style.hasOutOfFlowPosition();
}

// Reads the values of one computed style without a render tree.
class RendererFreeValueReader {
public:
    RendererFreeValueReader(const DOMStyleLayer::ComputedStyleTarget& target, const Style::ComputedStyle& style, DOMStyleLayer::ComputedStyleValueType type)
        : m_target(target)
        , m_style(style)
        , m_type(type)
    {
    }

    RefPtr<CSSValue> value(CSSPropertyID propertyID)
    {
        propertyID = physicalProperty(propertyID);
        if (valueTypeOf(propertyID) == DOMStyleLayer::ComputedStyleValueType::Computed)
            return Style::ComputedStyleSerializer::propertyValue(m_style, propertyID, CSSValuePool::singleton(), m_target.allowVisitedStyle);
        auto state = resolvedState(propertyID);
        return Style::ComputedStyleSerializer::propertyValue(state, propertyID);
    }

    String serialization(CSSPropertyID propertyID, const CSS::SerializationContext& context)
    {
        propertyID = physicalProperty(propertyID);
        if (valueTypeOf(propertyID) == DOMStyleLayer::ComputedStyleValueType::Computed)
            return Style::ComputedStyleSerializer::propertyValueSerialization(m_style, propertyID, context, CSSValuePool::singleton(), m_target.allowVisitedStyle);
        auto state = resolvedState(propertyID);
        return Style::ComputedStyleSerializer::propertyValueSerialization(state, propertyID, context);
    }

private:
    CSSPropertyID physicalProperty(CSSPropertyID propertyID) const
    {
        return CSSProperty::resolveDirectionAwareProperty(propertyID, m_style.writingMode());
    }

    // The properties whose resolved value differs from the computed one and follows from styles. `transform` is not among
    // them: its resolved value is a matrix that needs the size of the box, so it keeps its computed value here.
    DOMStyleLayer::ComputedStyleValueType valueTypeOf(CSSPropertyID propertyID) const
    {
        switch (propertyID) {
        case CSSPropertyDisplay:
        case CSSPropertyFont:
        case CSSPropertyLineHeight:
        case CSSPropertyMinHeight:
        case CSSPropertyMinWidth:
        case CSSPropertyVerticalAlign:
            return m_type;
        default:
            return DOMStyleLayer::ComputedStyleValueType::Computed;
        }
    }

    Style::ExtractorState resolvedState(CSSPropertyID propertyID)
    {
        bool isAutomaticMinimumSize = (propertyID == CSSPropertyMinWidth && m_style.minWidth().isAuto())
            || (propertyID == CSSPropertyMinHeight && m_style.minHeight().isAuto());
        if (isAutomaticMinimumSize && automaticMinimumSizeStaysAuto(m_target.element, m_target.pseudoElementIdentifier, m_style))
            m_usedValues.set(propertyID, CSSKeywordValue::create(CSSValueAuto));
        return {
            .valueType = Style::ExtractorState::PropertyValueType::Resolved,
            .style = m_style,
            .usedValues = &m_usedValues,
            .allowVisitedStyle = m_target.allowVisitedStyle,
            .pool = CSSValuePool::singleton(),
        };
    }

    const DOMStyleLayer::ComputedStyleTarget& m_target;
    const Style::ComputedStyle& m_style;
    DOMStyleLayer::ComputedStyleValueType m_type;
    HashMap<CSSPropertyID, Ref<CSSValue>> m_usedValues;
};

} // namespace

RefPtr<CSSValue> StyleDOMServices::computedPropertyValue(const ComputedStyleTarget& target, CSSPropertyID propertyID, ComputedStyleLayout layout, ComputedStyleValueType type)
{
    if (m_computedValueProvider)
        return m_computedValueProvider->computedPropertyValue(target, propertyID, layout, type);
    auto* style = rendererFreeComputedStyle(target, propertyID);
    if (!style)
        return nullptr;
    return RendererFreeValueReader(target, *style, type).value(propertyID);
}

String StyleDOMServices::computedPropertyValueSerialization(const ComputedStyleTarget& target, CSSPropertyID propertyID, const CSS::SerializationContext& context, ComputedStyleLayout layout, ComputedStyleValueType type)
{
    if (m_computedValueProvider)
        return m_computedValueProvider->computedPropertyValueSerialization(target, propertyID, context, layout, type);
    auto* style = rendererFreeComputedStyle(target, propertyID);
    if (!style)
        return emptyString();
    return RendererFreeValueReader(target, *style, type).serialization(propertyID, context);
}

RefPtr<DeprecatedCSSOMValue> StyleDOMServices::computedPropertyDeprecatedCSSOMValue(const ComputedStyleTarget& target, CSSPropertyID propertyID, CSSStyleDeclaration& owner)
{
    if (m_computedValueProvider)
        return m_computedValueProvider->computedPropertyDeprecatedCSSOMValue(target, propertyID, owner);
    RefPtr value = computedPropertyValue(target, propertyID, ComputedStyleLayout::Yes, ComputedStyleValueType::Resolved);
    if (!value)
        return nullptr;
    return value->createDeprecatedCSSOMWrapper(owner);
}

RefPtr<CSSValue> StyleDOMServices::computedCustomPropertyValue(const ComputedStyleTarget& target, const AtomString& name)
{
    if (m_computedValueProvider)
        return m_computedValueProvider->computedCustomPropertyValue(target, name);
    auto* style = rendererFreeComputedStyle(target, CSSPropertyCustom);
    if (!style)
        return nullptr;
    return Style::ComputedStyleSerializer::customPropertyValue(*style, name, CSSValuePool::singleton());
}

String StyleDOMServices::computedCustomPropertyValueSerialization(const ComputedStyleTarget& target, const AtomString& name, const CSS::SerializationContext& context)
{
    if (m_computedValueProvider)
        return m_computedValueProvider->computedCustomPropertyValueSerialization(target, name, context);
    auto* style = rendererFreeComputedStyle(target, CSSPropertyCustom);
    if (!style)
        return emptyString();
    return Style::ComputedStyleSerializer::customPropertyValueSerialization(*style, name, context);
}

RefPtr<DeprecatedCSSOMValue> StyleDOMServices::computedCustomPropertyDeprecatedCSSOMValue(const ComputedStyleTarget& target, const AtomString& name, CSSStyleDeclaration& owner)
{
    if (m_computedValueProvider)
        return m_computedValueProvider->computedCustomPropertyDeprecatedCSSOMValue(target, name, owner);
    auto* style = rendererFreeComputedStyle(target, CSSPropertyCustom);
    if (!style)
        return nullptr;
    RefPtr value = style->customPropertyValue(name);
    if (!value)
        return nullptr;
    return value->propertyValueDeprecatedCSSOMWrapper(CSSValuePool::singleton(), owner, *style);
}

Ref<MutableStyleProperties> StyleDOMServices::computedCopyProperties(const ComputedStyleTarget& target)
{
    if (m_computedValueProvider)
        return m_computedValueProvider->computedCopyProperties(target);
    auto* style = rendererFreeComputedStyle(target.element, target.pseudoElementIdentifier);
    if (!style)
        return MutableStyleProperties::create();
    Ref document = target.element.document();
    // Every exposed longhand with the value that getComputedStyle() gives, as the composer's copy lists them.
    RendererFreeValueReader reader { target, *style, ComputedStyleValueType::Resolved };
    return MutableStyleProperties::create(WTF::compactMap(allLonghandCSSProperties(), [&](auto property) -> std::optional<CSSProperty> {
        if (!isExposed(property, document->settings()))
            return std::nullopt;
        RefPtr value = reader.value(property);
        if (!value)
            return std::nullopt;
        return { { property, value.releaseNonNull() } };
    }).span());
}

unsigned StyleDOMServices::computedCustomPropertyCount(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    if (m_computedValueProvider)
        return m_computedValueProvider->computedCustomPropertyCount(element, pseudoElementIdentifier);
    auto* style = rendererFreeComputedStyle(element, pseudoElementIdentifier);
    if (!style)
        return 0;
    return style->inheritedCustomProperties().size() + style->nonInheritedCustomProperties().size();
}

String StyleDOMServices::computedCustomPropertyKeyAt(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, unsigned index)
{
    if (m_computedValueProvider)
        return m_computedValueProvider->computedCustomPropertyKeyAt(element, pseudoElementIdentifier, index);
    // Called after computedCustomPropertyCount(), as the composer's version is: the style is already resolved.
    CheckedPtr style = element.computedStyle(pseudoElementIdentifier);
    if (!style)
        return String();
    Ref inheritedCustomProperties = style->inheritedCustomProperties();
    if (index < inheritedCustomProperties->size())
        return inheritedCustomProperties->findKeyAtIndex(index);
    Ref nonInheritedCustomProperties = style->nonInheritedCustomProperties();
    return nonInheritedCustomProperties->findKeyAtIndex(index - inheritedCustomProperties->size());
}

std::optional<Vector<DOMStyleLayer::ComputedCustomPropertyEntry>> StyleDOMServices::computedCustomPropertyEntries(Element& element)
{
    if (m_computedValueProvider)
        return m_computedValueProvider->computedCustomPropertyEntries(element);
    auto* style = rendererFreeComputedStyle(element, std::nullopt);
    if (!style)
        return std::nullopt;
    Ref inheritedCustomProperties = style->inheritedCustomProperties();
    Ref nonInheritedCustomProperties = style->nonInheritedCustomProperties();
    Vector<ComputedCustomPropertyEntry> entries;
    entries.reserveInitialCapacity(inheritedCustomProperties->size() + nonInheritedCustomProperties->size());
    for (const RefPtr map : { nonInheritedCustomProperties.ptr(), inheritedCustomProperties.ptr() }) {
        map->forEach([&](auto& it) {
            entries.append({ it.key, AtomString { it.value->name() } });
            return IterationStatus::Continue;
        });
    }
    return entries;
}

std::unique_ptr<DocumentExtension> StyleDOMServices::createDocumentExtension(Document& document)
{
    return makeUnique<StyleDocumentExtension>(document);
}

// As ShadowRoot creates its scope today.
std::unique_ptr<TreeScopeStyleSheets> StyleDOMServices::createShadowRootStyleSheets(ShadowRoot& shadowRoot)
{
    auto scope = makeUnique<Style::Scope>(shadowRoot);
    // Style scopes are document specific (moved from ShadowRoot::moveShadowRootToNewDocument, PR #37 review).
    RELEASE_ASSERT_WITH_SECURITY_IMPLICATION(&scope->document() == &shadowRoot.document());
    return scope;
}

TreeScopeStyleSheets& StyleDOMServices::documentStyleSheets(Document& document)
{
    return StyleDocumentExtension::ensure(document).scope.get();
}

DocumentStyleSheets& StyleDOMServices::documentStyleSheetSet(Document& document)
{
    return StyleDocumentExtension::ensure(document).scope.get();
}

// P0b (Z): media queries and the sizes attribute, as HTMLImageElement, HTMLLinkElement, HTMLMetaElement and LinkLoader
// evaluated them.
bool StyleDOMServices::evaluateMediaQueryList(const Document& document, const AtomString& mediaType, const MQ::MediaQueryList& list)
{
    return MQ::MediaQueryEvaluator { mediaType, document }.evaluate(list);
}

OptionSet<MQ::MediaQueryDynamicDependency> StyleDOMServices::mediaQueryDynamicDependencies(const Document& document, const AtomString& mediaType, const MQ::MediaQueryList& list)
{
    return MQ::MediaQueryEvaluator { mediaType, document }.collectDynamicDependencies(list);
}

DOMStyleLayer::SizesAttributeResult StyleDOMServices::parseSizesAttribute(const Document& document, const String& sizes)
{
    SizesAttributeParser parser(sizes, document);
    SizesAttributeResult result;
    result.dynamicMediaQueryResults = parser.dynamicMediaQueryResults();
    result.effectiveSize = parser.effectiveSize();
    result.isAuto = parser.isAuto();
    return result;
}

// P0b (Z): the body of DOMMatrixReadOnly::parseStringIntoAbstractMatrix that parsed and applied the transform list.
DOMStyleLayer::ParsedTransformList StyleDOMServices::parseTransformListToMatrix(Document& document, const String& string)
{
    ParsedTransformList result;
    auto transform = Style::parseTransformRaw(string, CSSParserContext(HTMLStandardMode), document);
    if (!transform)
        return result;

    // Check for an empty transform operations list, in which case the caller uses the default identity matrix.
    if (transform->isNone()) {
        result.status = ParsedTransformList::Status::None;
        return result;
    }

    auto [isWidthDependent, isHeightDependent] = transform->computeSizeDependencies();
    if (isWidthDependent || isHeightDependent)
        return result;

    result.status = ParsedTransformList::Status::Matrix;
    for (auto& function : *transform) {
        protect(function.function())->apply(result.matrix, { 0, 0 }, Style::ZoomFactor::none());
        if (function->is3DOperation())
            result.is2D = false;
    }
    return result;
}

// P0b (N1): the bodies of Element::resolveComputedStyle() and Element::resolvePseudoElementStyle(), moved unchanged
// (the element is `target`; Element declares this class a friend for its private members).
const Style::ComputedStyle* StyleDOMServices::resolveComputedStyle(Element& target, ResolveComputedStyleMode mode)
{
    ASSERT(target.isConnected());

    Ref document = target.document();
    Style::documentScope(document.get()).flushPendingUpdate();
    // A style sheet that left a shadow tree while the tree was out of the document is still waiting: the document's scope
    // flushes only the trees that are in it. In a browser a timer does it later, and a document of the crates has none.
    for (RefPtr root = target.containingShadowRoot(); root; root = root->host() ? root->host()->containingShadowRoot() : nullptr)
        root->styleScope().flushPendingUpdate();
    // A renderer-free document gets no style invalidation (DocumentScope::discardStaleRendererFreeComputedStyles()). With a
    // style composer registered, documents it does not compose are renderer-free still.
    bool rendererFree = isRendererFree(document.get());
    if (rendererFree)
        Style::documentScope(document.get()).discardStaleRendererFreeComputedStyles();

    // Without an update driver nothing keeps the style of a renderer up to date with the document (a program that builds a
    // render tree itself updates it when it asks to), so only the styles resolved here count.
    auto existingStyleOf = [&](const Element& element) -> const Style::ComputedStyle* {
        if (!rendererFree)
            return element.existingComputedStyle();
        return element.hasRareData() ? element.elementRareData()->computedStyle() : nullptr;
    };

    bool isInDisplayNoneTree = false;

    // Traverse the ancestor chain to find the rootmost element that has invalid computed style.
    RefPtr rootmostInvalidElement = [&]() -> RefPtr<const Element> {
        // In ResolveComputedStyleMode::RenderedOnly case we check for display:none ancestors.
        if (mode != ResolveComputedStyleMode::RenderedOnly && !document->hasPendingStyleRecalc() && existingStyleOf(target))
            return nullptr;

        if (document->hasPendingFullStyleRebuild())
            return document->documentElement();

        if (!document->documentElement() || document->documentElement()->hasStateFlag(Element::StateFlag::IsComputedStyleInvalidFlag))
            return document->documentElement();

        RefPtr<const Element> rootmost;

        for (Ref element : composedTreeLineage(target)) {
            if (element->hasStateFlag(Element::StateFlag::IsComputedStyleInvalidFlag)) {
                rootmost = element.ptr();
                continue;
            }
            CheckedPtr existing = existingStyleOf(element.get());
            if (!existing) {
                rootmost = element.ptr();
                continue;
            }
            if (mode == ResolveComputedStyleMode::RenderedOnly && existing->display() == Style::DisplayType::None) {
                isInDisplayNoneTree = true;
                // Invalid ancestor style may still affect this display:none style.
                rootmost = nullptr;
            }
        }
        return rootmost;
    }();

    if (!rootmostInvalidElement) {
        if (isInDisplayNoneTree)
            return nullptr;
        return existingStyleOf(target);
    }

    RefPtr ancestorWithValidStyle = rootmostInvalidElement->parentElementInComposedTree();

    Vector<RefPtr<Element>, 32> elementsRequiringComputedStyle;
    for (RefPtr toResolve = &target; toResolve != ancestorWithValidStyle; toResolve = toResolve->parentElementInComposedTree())
        elementsRequiringComputedStyle.append(toResolve);

    // document->updateStyleIfNeeded() may delete computedStyle, but if it does we return early.
    SUPPRESS_UNCHECKED_LOCAL auto* computedStyle = ancestorWithValidStyle ? existingStyleOf(*ancestorWithValidStyle) : nullptr;

    // On iOS request delegates called during styleForElement may result in re-entering WebKit and killing the style resolver.
    // Post resolution callbacks stay queued while the style is computed (the update driver owns that state).
    auto& callbackDriver = updateDriver(document);
    auto callbackToken = callbackDriver.suspendPostResolutionCallbacks(false);
    auto resumeCallbacks = makeScopeExit([&] {
        callbackDriver.resumePostResolutionCallbacks(callbackToken);
    });

    // Resolve and cache styles starting from the most distant ancestor.
    // FIXME: This is not as efficient as it could be. For example if an ancestor has a non-inherited style change but
    // the styles are otherwise clean we would not need to re-resolve descendants.
    for (auto& element : elementsRequiringComputedStyle | std::views::reverse) {
        if (computedStyle && computedStyle->containerType().hasSizeContainment() && mode != ResolveComputedStyleMode::Editability) {
            // If we find a query container we need to bail out and do full style update to resolve it.
            if (document->updateStyleIfNeeded())
                return target.computedStyle();
        };
        auto style = styleForElementIgnoringPendingStylesheets(document, *element, computedStyle, std::nullopt);
        computedStyle = style.get();
        ElementRareData& rareData = element->ensureElementRareData();
        if (CheckedPtr existing = rareData.computedStyle()) {
            auto changes = Style::determineChanges(*existing, *style);
            if (changes - Style::Change::NonInherited) {
                for (Ref child : composedTreeChildren(*element)) {
                    if (RefPtr childElement = dynamicDowncast<Element>(WTF::move(child)))
                        childElement->setStateFlag(Element::StateFlag::IsComputedStyleInvalidFlag);
                }
            }
        }
        // Any element can use the units of the root element, whether or not it inherits what changed.
        if (element == document->documentElement() && Style::documentScope(document.get()).updateRootElementUnits(*style)) {
            for (Ref descendant : composedTreeDescendants(*element)) {
                if (RefPtr descendantElement = dynamicDowncast<Element>(WTF::move(descendant)))
                    descendantElement->setStateFlag(Element::StateFlag::IsComputedStyleInvalidFlag);
            }
        }
        rareData.setComputedStyle(WTF::move(style));
        element->clearStateFlag(Element::StateFlag::IsComputedStyleInvalidFlag);

        if (mode == ResolveComputedStyleMode::RenderedOnly && computedStyle->display() == Style::DisplayType::None)
            return nullptr;
    }

    return computedStyle;
}

const Style::ComputedStyle& StyleDOMServices::resolvePseudoElementStyle(Element& target, const Style::PseudoElementIdentifier& pseudoElementIdentifier)
{
    ASSERT(!target.isPseudoElement());

    CheckedPtr parentStyle = target.existingComputedStyle();
    ASSERT(parentStyle);
    ASSERT(!parentStyle->pseudoElementStyle(pseudoElementIdentifier));

    Ref document = target.document();
    // Post resolution callbacks stay queued while the style is computed (the update driver owns that state).
    auto& callbackDriver = updateDriver(document);
    auto callbackToken = callbackDriver.suspendPostResolutionCallbacks(false);
    auto resumeCallbacks = makeScopeExit([&] {
        callbackDriver.resumePostResolutionCallbacks(callbackToken);
    });

    std::unique_ptr<Style::ComputedStyle> highlightParentStyle;
    if (Style::isHighlightPseudoElement(pseudoElementIdentifier.type)) {
        RefPtr parent = target.parentElementInComposedTree();
        highlightParentStyle = parentStyleForHighlight(*parentStyle, parent ? parent->computedStyle(pseudoElementIdentifier) : nullptr, pseudoElementIdentifier);
    }
    CheckedPtr<const Style::ComputedStyle> inheritedStyle = highlightParentStyle ? highlightParentStyle.get() : parentStyle.get();

    auto style = styleForElementIgnoringPendingStylesheets(document, target, inheritedStyle.get(), pseudoElementIdentifier);
    if (!style) {
        style = Style::ComputedStyle::createPtr();
        style->inheritFrom(*inheritedStyle);
        style->setPseudoElementIdentifier(pseudoElementIdentifier);
        if (highlightParentStyle)
            inheritNonInheritedHighlightProperties(*style, *highlightParentStyle);
    }

    CheckedPtr computedStyle = style.get();
    const_cast<Style::ComputedStyle*>(parentStyle.get())->addPseudoElementStyle(WTF::move(style));
    ASSERT(parentStyle->pseudoElementStyle(pseudoElementIdentifier));
    return *computedStyle.unsafeGet();
}


StyleInvalidationClient& StyleDOMServices::invalidation()
{
    return StyleDOMInvalidationClient::singleton();
}

const ComputedStyleFacts& StyleDOMServices::facts() const
{
    return *this;
}

// ComputedStyleHandle's deleter: the handle owns the style as std::unique_ptr<Style::ComputedStyle> does today.
void StyleDOMServices::destroyComputedStyle(Style::ComputedStyle* style)
{
    std::default_delete<Style::ComputedStyle>()(style);
}

// As Document::fontSelector() creates it today.
RefPtr<FontSelector> StyleDOMServices::createFontSelector(Document& document)
{
    return CSSFontSelector::create(document);
}

// G3 SV2 (P0b): the SVG style reads and services live in style/StyleSVGDOMServices.cpp.
DOMSVGStyleLayer& StyleDOMServices::svg()
{
    return StyleSVGDOMServices::singleton();
}

// Document::styleForElementIgnoringPendingStylesheets() forwards to the document's update driver, and is defined with the
// style composer's driver (above this layer); ask the driver directly, so a renderer-free document gets its own driver.
std::unique_ptr<Style::ComputedStyle> StyleDOMServices::styleForElementIgnoringPendingStylesheets(Document& document, Element& element, const Style::ComputedStyle* parentStyle, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    return std::unique_ptr<Style::ComputedStyle>(updateDriver(document).styleForElementIgnoringPendingStylesheets(element, parentStyle, pseudoElementIdentifier).release());
}

DocumentUpdateDriver& StyleDOMServices::updateDriver(Document& document)
{
    // The compose component registers the provider (D1, O5). Without it no render tree can exist, and the style layer
    // drives the document itself (style resolution on demand only).
    if (!m_updateDriverProvider)
        return RendererFreeDocumentUpdateDriver::singleton();
    return m_updateDriverProvider(document);
}

// ComputedStyleFacts: each fact is the getter (and comparison) the DOM caller uses today.

Style::Display StyleDOMServices::display(const Style::ComputedStyle& style) const
{
    return style.display();
}

bool StyleDOMServices::isVisibilityVisible(const Style::ComputedStyle& style) const
{
    return style.visibility() == Visibility::Visible;
}

bool StyleDOMServices::isUsedVisibilityVisible(const Style::ComputedStyle& style) const
{
    return style.usedVisibility() == Visibility::Visible;
}

bool StyleDOMServices::effectiveInert(const Style::ComputedStyle& style) const
{
    return style.effectiveInert();
}

bool StyleDOMServices::isOpacityTransparent(const Style::ComputedStyle& style) const
{
    return style.opacity().isTransparent();
}

bool StyleDOMServices::isContentVisibilityVisible(const Style::ComputedStyle& style) const
{
    return style.contentVisibility() == ContentVisibility::Visible;
}

bool StyleDOMServices::isContentVisibilityAuto(const Style::ComputedStyle& style) const
{
    return style.contentVisibility() == ContentVisibility::Auto;
}

bool StyleDOMServices::isUsedContentVisibilityHidden(const Style::ComputedStyle& style) const
{
    return style.usedContentVisibility() == ContentVisibility::Hidden;
}

bool StyleDOMServices::isUsedContentVisibilityAuto(const Style::ComputedStyle& style) const
{
    return style.usedContentVisibility() == ContentVisibility::Auto;
}

bool StyleDOMServices::autoRevealsWhenFound(const Style::ComputedStyle& style) const
{
    return style.autoRevealsWhenFound();
}

bool StyleDOMServices::hasSizeContainment(const Style::ComputedStyle& style) const
{
    return style.containerType().hasSizeContainment();
}

bool StyleDOMServices::hasUsedAppearance(const Style::ComputedStyle& style) const
{
    return style.hasUsedAppearance();
}

StyleAppearance StyleDOMServices::usedAppearance(const Style::ComputedStyle& style) const
{
    return style.usedAppearance();
}

WritingMode StyleDOMServices::writingMode(const Style::ComputedStyle& style) const
{
    return style.writingMode();
}

UnicodeBidi StyleDOMServices::unicodeBidi(const Style::ComputedStyle& style) const
{
    return style.unicodeBidi();
}

bool StyleDOMServices::isUsedUserModifyReadOnly(const Style::ComputedStyle& style) const
{
    return style.usedUserModify() == UserModify::ReadOnly;
}

bool StyleDOMServices::isUsedUserModifyReadWrite(const Style::ComputedStyle& style) const
{
    return style.usedUserModify() == UserModify::ReadWrite;
}

bool StyleDOMServices::isUsedUserModifyReadWritePlaintextOnly(const Style::ComputedStyle& style) const
{
    return style.usedUserModify() == UserModify::ReadWritePlaintextOnly;
}

bool StyleDOMServices::isUsedUserSelectAll(const Style::ComputedStyle& style) const
{
    return style.usedUserSelect() == UserSelect::All;
}

bool StyleDOMServices::isVisibilityHidden(const Style::ComputedStyle& style) const
{
    return style.visibility() == Visibility::Hidden;
}

std::optional<float> StyleDOMServices::fixedLogicalWidthResolvingZoom(const Style::ComputedStyle& style) const
{
    if (auto fixedLogicalWidth = style.logicalWidth().tryFixed())
        return fixedLogicalWidth->resolveZoom(style.usedZoomForLength());
    return std::nullopt;
}

const Style::ComputedStyle& StyleDOMServices::defaultStyle() const
{
    static NeverDestroyed<Style::ComputedStyle> defaultStyle { Style::ComputedStyle::create() };
    return defaultStyle.get();
}

bool StyleDOMServices::isUsedUserSelectNone(const Style::ComputedStyle& style) const
{
    return style.usedUserSelect() == UserSelect::None;
}

bool StyleDOMServices::isUserDragElement(const Style::ComputedStyle& style) const
{
    return style.userDrag() == UserDrag::Element;
}

const Style::ComputedStyle* StyleDOMServices::pseudoElementStyle(const Style::ComputedStyle& style, const Style::PseudoElementIdentifier& identifier) const
{
    return style.pseudoElementStyle(identifier);
}

bool StyleDOMServices::isTouchActionAuto(const Style::ComputedStyle& style) const
{
    return style.touchAction().isAuto();
}

bool StyleDOMServices::isTextCombineNone(const Style::ComputedStyle& style) const
{
    return style.textCombine() == TextCombine::None;
}

bool StyleDOMServices::truncatesOverflowingText(const Style::ComputedStyle& style) const
{
    return !style.textOverflow().isClip();
}

bool StyleDOMServices::isCursorTypePointer(const Style::ComputedStyle& style) const
{
    return style.cursorType() == CursorType::Pointer;
}

bool StyleDOMServices::isPositionFixed(const Style::ComputedStyle& style) const
{
    return style.position() == PositionType::Fixed;
}

bool StyleDOMServices::usesViewportUnits(const Style::ComputedStyle& style) const
{
    return style.usesViewportUnits();
}

bool StyleDOMServices::isOverflowVisible(const Style::ComputedStyle& style) const
{
    return style.isOverflowVisible();
}

bool StyleDOMServices::isWidthAuto(const Style::ComputedStyle& style) const
{
    return style.width().isAuto();
}

bool StyleDOMServices::isWidthPercent(const Style::ComputedStyle& style) const
{
    return style.width().isPercent();
}

bool StyleDOMServices::hasContentData(const Style::ComputedStyle& style) const
{
    return style.content().isData();
}

const FontCascade& StyleDOMServices::fontCascade(const Style::ComputedStyle& style) const
{
    return style.fontCascade();
}

const FontCascade& StyleDOMServices::defaultFontCascade() const
{
    static NeverDestroyed<FontCascade> font { Style::ComputedStyle::createPtr()->fontCascade() };
    return font;
}

Color StyleDOMServices::visitedDependentColorApplyingColorFilter(const Style::ComputedStyle& style) const
{
    return style.visitedDependentColorApplyingColorFilter();
}

Color StyleDOMServices::visitedDependentBackgroundColorApplyingColorFilter(const Style::ComputedStyle& style) const
{
    return style.visitedDependentBackgroundColorApplyingColorFilter();
}

// G3 D1/O6: the style layer registers itself with the DOM (registerEngineDOMLayers(), crate shims).
void registerStyleLayer()
{
    DOMLayerRegistry::registerStyleLayer(StyleDOMServices::singleton());
}

namespace {
class StyleConstantPropertyStorage final : public ConstantPropertyStorage {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(StyleConstantPropertyStorage);
public:
    const Values& values() const final { return m_values; }
    void setValue(const AtomString& name, Ref<CSSVariableData>&& data) final
    {
        m_values.set(name, Style::CustomProperty::createForVariableData(name, WTF::move(data)));
    }
private:
    Values m_values;
};
}

std::unique_ptr<ConstantPropertyStorage> StyleDOMServices::createConstantPropertyStorage()
{
    return makeUnique<StyleConstantPropertyStorage>();
}

// P0b (Z): the body of IntersectionObserver's static parseMargin, unchanged.
ExceptionOr<IntersectionObserverMarginBox> StyleDOMServices::parseIntersectionObserverMargin(String& margin, const String& marginName)
{
    using namespace CSSPropertyParserHelpers;

    auto parserContext = CSSParserContext { HTMLStandardMode };
    auto parserState = CSS::PropertyParserState {
        .context = parserContext,
        .absoluteLengthUnitsOnly = true
    };

    CSSTokenizer tokenizer(margin);
    auto tokenRange = tokenizer.tokenRange();
    tokenRange.consumeWhitespace();

    if (tokenRange.atEnd())
        return IntersectionObserverMarginBox { IntersectionObserverMarginEdge::Dimension { 0 } };

    auto consumeEdge = [&] -> ExceptionOr<IntersectionObserverMarginEdge> {
        auto parsedValue = MetaConsumer<CSS::LengthPercentageRaw<CSS::AllUnzoomed>>::consume(tokenRange, parserState);

        if (!parsedValue)
            return Exception { ExceptionCode::SyntaxError, makeString("Failed to construct 'IntersectionObserver': "_s, marginName, " must be specified as an absolute length or a percentage."_s) };

        // Due to setting the parser state's `absoluteLengthUnitsOnly` to true, no units requiring conversion data should be present.
        ASSERT(!conversionToCanonicalUnitRequiresConversionData(parsedValue->unit));

        return Style::toStyle(*parsedValue, NoConversionDataRequiredToken { });
    };

    auto edge1 = consumeEdge();
    if (edge1.hasException())
        return edge1.releaseException();

    if (tokenRange.atEnd())
        return completeQuad<IntersectionObserverMarginBox>(edge1.releaseReturnValue());

    auto edge2 = consumeEdge();
    if (edge2.hasException())
        return edge2.releaseException();

    if (tokenRange.atEnd())
        return completeQuad<IntersectionObserverMarginBox>(edge1.releaseReturnValue(), edge2.releaseReturnValue());

    auto edge3 = consumeEdge();
    if (edge3.hasException())
        return edge3.releaseException();

    if (tokenRange.atEnd())
        return completeQuad<IntersectionObserverMarginBox>(edge1.releaseReturnValue(), edge2.releaseReturnValue(), edge3.releaseReturnValue());

    auto edge4 = consumeEdge();
    if (edge4.hasException())
        return edge4.releaseException();

    if (!tokenRange.atEnd())
        return Exception { ExceptionCode::SyntaxError, makeString("Failed to construct 'IntersectionObserver': Extra text found at the end of "_s, marginName, "."_s) };

    return IntersectionObserverMarginBox { edge1.releaseReturnValue(), edge2.releaseReturnValue(), edge3.releaseReturnValue(), edge4.releaseReturnValue() };
}

Color StyleDOMServices::systemColorFromKeyword(CSSValueID keyword, OptionSet<StyleColorOptions> options)
{
    return Style::colorFromKeyword(keyword, options);
}

} // namespace WebCore

namespace WebCore {
CSSFontSelector* StyleDOMServices::cssFontSelector(Document& document)
{
    return downcast<CSSFontSelector>(fontSelector(document, true));
}

FontSelector* StyleDOMServices::fontSelector(Document& document, bool ensure)
{
    auto* extension = static_cast<StyleDocumentExtension*>(document.extension(DocumentExtensionSlot::Style));
    if (!extension && !ensure)
        return nullptr;
    auto& state = extension ? *extension : StyleDocumentExtension::ensure(document);
    if (!state.fontSelector && ensure) {
        state.fontSelector = createFontSelector(document);
        state.fontSelector->registerForInvalidationCallbacks(document);
    }
    return state.fontSelector.get();
}
bool StyleDOMServices::hasWebFontFaces(const Document& document) const
{
    auto* selector = const_cast<Document&>(document).fontSelectorIfExists();
    return selector && downcast<CSSFontSelector>(*selector).cssFontFaceSet().faceCount();
}
void StyleDOMServices::clearFonts(Document& document)
{
    if (RefPtr selector = document.fontSelectorIfExists())
        downcast<CSSFontSelector>(*selector).clearFonts();
}
StyleDocumentExtension::StyleDocumentExtension(Document& document)
    : scope(makeUniqueRef<Style::DocumentScope>(document))
{
}
StyleDocumentExtension::~StyleDocumentExtension()
{
    // The matcher keeps the lists that have a listener, and a list keeps its matcher.
    if (RefPtr matcher = mediaQueryMatcher)
        matcher->documentDestroyed();
}
StyleDocumentExtension& StyleDocumentExtension::ensure(Document& document)
{
    auto* value = document.ensureExtension(DocumentExtensionSlot::Style);
    RELEASE_ASSERT(value);
    return static_cast<StyleDocumentExtension&>(*value);
}
Style::DocumentScope& Style::documentScope(Document& document)
{
    return StyleDocumentExtension::ensure(document).scope.get();
}
const Style::DocumentScope& Style::documentScope(const Document& document)
{
    return documentScope(const_cast<Document&>(document));
}
const Style::ComputedStyle* Document::initialContainingBlockStyle() const
{
    auto* state = static_cast<StyleDocumentExtension*>(extension(DocumentExtensionSlot::Style));
    return state ? state->initialContainingBlockStyle.get() : nullptr;
}
ConstantPropertyMap& Document::constantProperties() const
{
    if (!StyleDocumentExtension::ensure(const_cast<Document&>(*this)).constantPropertyMap) {
        auto& thisDocument = const_cast<Document&>(*this);
        StyleDocumentExtension::ensure(thisDocument).constantPropertyMap = makeUnique<ConstantPropertyMap>(thisDocument);
    }
    return *StyleDocumentExtension::ensure(const_cast<Document&>(*this)).constantPropertyMap;
}
const Style::ComputedStyle& StyleDOMServices::initialStyle(const Document& document)
{
    if (!StyleDocumentExtension::ensure(const_cast<Document&>(document)).cachedInitialStyle) {
        float zoom = 1;
        float zoomForFontDescription = 1;
        float deviceScaleFactor = 1;
        // The environment of the page the document is bound to, or, for a document without a host, the one it was given.
        RefPtr host = document.boundHost();
        auto* environment = host ? &host->styleEnvironment() : (document.hasHost() ? nullptr : document.styleEnvironment());
        if (environment) {
            zoom = !document.printing() ? environment->pageZoomFactor() : 1;
            zoomForFontDescription = zoom * environment->textZoomFactor();
            deviceScaleFactor = environment->deviceScaleFactor();
        }

        StyleDocumentExtension::ensure(const_cast<Document&>(document)).cachedInitialStyle = ComputedStyleHandle(Style::ComputedStyle::createPtr().release());

        StyleDocumentExtension::ensure(const_cast<Document&>(document)).cachedInitialStyle.get()->setZoom(zoom);
        StyleDocumentExtension::ensure(const_cast<Document&>(document)).cachedInitialStyle.get()->setDeviceScaleFactor(deviceScaleFactor);
        StyleDocumentExtension::ensure(const_cast<Document&>(document)).cachedInitialStyle.get()->setEvaluationTimeZoomEnabled(document.settings().evaluationTimeZoomEnabled());

        auto initialFontFamily = FontFamily { standardFamily, FontFamilyKind::Generic };
        auto initialSpecifiedFontSize = Style::fontSizeForKeyword(CSSValueMedium, false, document.settingsValues(), document.inQuirksMode());
        auto initialComputedFontSize = Style::computedFontSizeFromSpecifiedSize(initialSpecifiedFontSize, false, zoomForFontDescription, Style::MinimumFontSizeRule::AbsoluteAndRelative, document.settingsValues());
        auto allowUserInstalledFonts = document.settings().shouldAllowUserInstalledFonts() ? AllowUserInstalledFonts::Yes : AllowUserInstalledFonts::No;

        FontCascadeDescription fontDescription;
        fontDescription.setSpecifiedLocale(document.contentLanguage());
        fontDescription.setOneFamily(WTF::move(initialFontFamily));
        setKeywordSizeFromIdentifier(fontDescription, CSSValueMedium);
        fontDescription.setSpecifiedSize(initialSpecifiedFontSize);
        fontDescription.setComputedSize(initialComputedFontSize, zoomForFontDescription);
        fontDescription.setShouldAllowUserInstalledFonts(allowUserInstalledFonts);
        fontDescription.setEvaluationTimeZoomEnabled(document.settings().evaluationTimeZoomEnabled());

        StyleDocumentExtension::ensure(const_cast<Document&>(document)).cachedInitialStyle.get()->setFontDescription(WTF::move(fontDescription));
    }
    return *StyleDocumentExtension::ensure(const_cast<Document&>(document)).cachedInitialStyle.get();
}
void StyleDOMServices::invalidateCachedInitialStyle(Document& document)
{
    StyleDocumentExtension::ensure(document).cachedInitialStyle = { };
}
const Style::CustomPropertyRegistry& Document::customPropertyRegistry() const
{
    return Style::documentScope(*this).customPropertyRegistry();
}
const CSSCounterStyleRegistry& Document::counterStyleRegistry() const
{
    return Style::documentScope(*this).counterStyleRegistry();
}
CSSCounterStyleRegistry& Document::counterStyleRegistry()
{
    return Style::documentScope(*this).counterStyleRegistry();
}
}

namespace WebCore {
uint64_t StyleDOMServices::computedStyleGeneration(Document& document)
{
    auto& scope = Style::documentScope(document);
    // A style sheet change waits until a style is asked for; this is such a question.
    scope.flushPendingUpdate();
    scope.discardStaleRendererFreeComputedStyles();
    return scope.rendererFreeComputedStyleGeneration();
}

void StyleDOMServices::evaluateMediaQueries(Document& document)
{
    auto* extension = static_cast<StyleDocumentExtension*>(document.extension(DocumentExtensionSlot::Style));
    if (extension && extension->mediaQueryMatcher)
        extension->mediaQueryMatcher->evaluateAll(MediaQueryMatcher::EventMode::DispatchNow);
}
MediaQueryMatcher& StyleDOMServices::mediaQueryMatcher(Document& document)
{
    auto& storage = StyleDocumentExtension::ensure(document).mediaQueryMatcher;
    if (!storage)
        storage = MediaQueryMatcher::create(document);
    return *storage;
}
}

namespace WebCore {
float StyleDOMServices::usedZoom(const Style::ComputedStyle& style) const
{
    return style.usedZoom();
}
}

namespace WebCore {
bool StyleDOMServices::hasNormalColorScheme(const Style::ComputedStyle& style) const
{
    return style.colorScheme().isNormal();
}
}

namespace WebCore {
OptionSet<ColorScheme> StyleDOMServices::colorScheme(const Style::ComputedStyle& style) const
{
    return style.colorScheme().colorScheme();
}
}

namespace WebCore {
MediaQueryMatcher& Document::mediaQueryMatcher()
{
    return DOMLayerRegistry::style().mediaQueryMatcher(*this);
}
}
