// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "ViewTransition.h"
#include "ConstantPropertyMap.h"
#include "CSSPrimitiveNumericUnits.h"
#include "CSSUnits.h"
#include "CSSVariableData.h"
#include "CSSParserToken.h"
#include "CSSParserTokenRange.h"
#include "CSSTokenizer.h"
#include "CaretPositionFromPointOptions.h"
#include "CommonAtomStrings.h"
#include "DOMLayerRegistry.h"
#include "LinkLoaderHandle.h"
#include "MutableStyleProperties.h"

#include "CachedImage.h"
#include "Color.h"
#include "AffineTransform.h"
#include "Path.h"
#include "ComputedStyleFacts.h"
#include "DOMAnimationLayer.h"
#include "DOMMarkupLayer.h"
#include "DOMRect.h"
#include "DOMRectList.h"
#include "DOMRenderLayer.h"
#include "DOMSVGLayers.h"
#include "DOMStyleLayer.h"
#include "DocumentExtension.h"
#include "DocumentFragment.h"
#include "DocumentLayoutQueries.h"
#include "DocumentUpdateDriver.h"
#include "EditingLayoutQueries.h"
#include "ElementNamespaceProvider.h"
#include "FloatRect.h"
#include "FontCascade.h"
#include "FontSelector.h"
#include "FormControlRendererOperations.h"
#include "FormControlTheme.h"
#include "HTMLDocument.h"
#include "NodeDocument.h"
#include "Position.h"
#include "SimpleRange.h"
#include "StyleSheet.h"
#include "Text.h"
#include "VisibleSelection.h"
#include "IntRect.h"
#include "RawDataDocumentParser.h"
#include "SegmentedString.h"
#include "StyleInvalidationClient.h"
#include "TreeScopeStyleSheets.h"
#include "WritingMode.h"
#include <wtf/HashMap.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/text/AtomStringHash.h>

namespace WebCore {

// Null implementations (G3 D1): what the DOM gets with no upper layer registered. Each returns today's
// "no style / no renderer / no layout / no parser" result. Operations that take a Style::ComputedStyle are
// unreachable here: without a style layer no computed style exists.
namespace {

// The standalone (no style layer) answers of the renderer-independent operations. They are what the integrated engine's
// operations answer for a document that has no frame view, computed from the cssparse tokens alone.

// IntersectionObserver's rootMargin and scrollMargin: an empty string is zero, one to four absolute lengths or percentages
// (an absolute length in canonical pixels, a unitless zero), SyntaxError otherwise. The style layer's operation also accepts
// calc(); a document without a style layer has no calc evaluator.
ExceptionOr<IntersectionObserverMarginBox> parseStandaloneIntersectionObserverMargin(String& margin, const String& marginName)
{
    CSSTokenizer tokenizer(margin);
    auto tokenRange = tokenizer.tokenRange();
    tokenRange.consumeWhitespace();

    if (tokenRange.atEnd())
        return IntersectionObserverMarginBox { IntersectionObserverMarginEdge::Dimension { 0 } };

    auto consumeEdge = [&] -> std::optional<IntersectionObserverMarginEdge> {
        if (tokenRange.atEnd())
            return std::nullopt;
        auto& token = tokenRange.consumeIncludingWhitespace();
        switch (token.type()) {
        case PercentageToken:
            return IntersectionObserverMarginEdge { IntersectionObserverMarginEdge::Percentage { static_cast<float>(token.numericValue()) } };
        case NumberToken:
            if (token.numericValue())
                return std::nullopt;
            return IntersectionObserverMarginEdge { IntersectionObserverMarginEdge::Dimension { 0 } };
        case DimensionToken: {
            if (unitCategory(token.unitType()) != CSSUnitCategory::AbsoluteLength)
                return std::nullopt;
            auto scale = conversionToCanonicalUnitsScaleFactor(token.unitType());
            if (!scale)
                return std::nullopt;
            return IntersectionObserverMarginEdge { IntersectionObserverMarginEdge::Dimension { static_cast<float>(token.numericValue() * *scale) } };
        }
        default:
            return std::nullopt;
        }
    };

    auto invalidEdge = [&] {
        return Exception { ExceptionCode::SyntaxError, makeString("Failed to construct 'IntersectionObserver': "_s, marginName, " must be specified as an absolute length or a percentage."_s) };
    };

    std::array<std::optional<IntersectionObserverMarginEdge>, 4> edges;
    size_t count = 0;
    while (!tokenRange.atEnd() && count < 4) {
        edges[count] = consumeEdge();
        if (!edges[count])
            return invalidEdge();
        ++count;
    }
    if (!tokenRange.atEnd())
        return Exception { ExceptionCode::SyntaxError, makeString("Failed to construct 'IntersectionObserver': Extra text found at the end of "_s, marginName, "."_s) };

    // The shorthand expansion of completeQuad: top, right, bottom, left.
    switch (count) {
    case 1:
        return IntersectionObserverMarginBox { *edges[0], *edges[0], *edges[0], *edges[0] };
    case 2:
        return IntersectionObserverMarginBox { *edges[0], *edges[1], *edges[0], *edges[1] };
    case 3:
        return IntersectionObserverMarginBox { *edges[0], *edges[1], *edges[2], *edges[1] };
    default:
        return IntersectionObserverMarginBox { *edges[0], *edges[1], *edges[2], *edges[3] };
    }
}

// MQ::MediaQueryEvaluator::evaluate for a document without a frame view: the media type decides (a negated query that does
// not match its type is true), a query without a condition is true unless negated, and a condition is unknown, which is false.
bool evaluateStandaloneMediaQueryList(const AtomString& mediaType, const MQ::MediaQueryList& list)
{
    if (list.isEmpty())
        return true;
    for (auto& query : list) {
        bool isNegated = query.prefix && *query.prefix == MQ::Prefix::Not;
        bool typeMatches = query.mediaType.isEmpty() || query.mediaType == allAtom() || query.mediaType == mediaType;
        if (!typeMatches) {
            if (isNegated)
                return true;
            continue;
        }
        if (!query.condition && !isNegated)
            return true;
    }
    return false;
}

// DOMMatrixReadOnly's `none` is the identity matrix; every other transform list needs the style layer's transform parser.
DOMStyleLayer::ParsedTransformList parseStandaloneTransformList(const String& string)
{
    DOMStyleLayer::ParsedTransformList result;
    if (equalLettersIgnoringASCIICase(StringView(string).trim(isASCIIWhitespace<char16_t>), "none"_s))
        result.status = DOMStyleLayer::ParsedTransformList::Status::None;
    return result;
}

class NullTreeScopeStyleSheets final : public TreeScopeStyleSheets, public CanMakeCheckedPtr<NullTreeScopeStyleSheets> {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(NullTreeScopeStyleSheets);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(NullTreeScopeStyleSheets);
public:
    OVERRIDE_ABSTRACT_CAN_MAKE_CHECKEDPTR(CanMakeCheckedPtr<NullTreeScopeStyleSheets>);

    ~NullTreeScopeStyleSheets()
    {
        if (m_handle)
            m_handle->clear();
    }
    Ref<TreeScopeStyleSheetsHandle> handle() final
    {
        if (!m_handle)
            m_handle = TreeScopeStyleSheetsHandle::create(*this);
        return *m_handle;
    }

    void addStyleSheetCandidateNode(Node&, bool) final { }
    void removeStyleSheetCandidateNode(Node&) final { }
    void establishPreferredStylesheetSetName(const Element&, const CSSStyleSheet&) final { }
    void addPendingSheet(const Element&) final { }
    void removePendingSheet(const Element&) final { }
    void addPendingSheet(const ProcessingInstruction&) final { }
    void removePendingSheet(const ProcessingInstruction&) final { }
    bool hasPendingSheets() const final { return false; }
    bool hasPendingSheetsBeforeBody() const final { return false; }
    bool hasPendingSheet(const Element&) const final { return false; }
    bool hasPendingSheet(const ProcessingInstruction&) const final { return false; }
    bool usesStyleBasedEditability() const final { return false; }
    bool usesHasPseudoClass() const final { return false; }
    Style::SelectorsForStyleAttribute selectorsForStyleAttribute() final { return Style::SelectorsForStyleAttribute::None; }
    bool activeStyleSheetsContains(const CSSStyleSheet&) const final { return false; }
    void addKeyframeStyleIfResolverExists(StyleRuleKeyframes&) final { }
    const Vector<Ref<StyleSheet>>& styleSheetsForStyleSheetList() final
    {
        static NeverDestroyed<Vector<Ref<StyleSheet>>> empty;
        return empty;
    }
    void clearLastSuccessfulPositionOptions() final { }
    void didChangeActiveStyleSheetCandidates() final { }
    void didChangeStyleSheetContents() final { }
    void didChangeViewportSize() final { }
    void invalidateMatchedDeclarationsCache() final { }
    bool hasPendingUpdate() const final { return false; }
    void flushPendingUpdate() final { }
    void clearResolver() final { }
private:
    RefPtr<TreeScopeStyleSheetsHandle> m_handle;
};

class NullDocumentStyleSheets final : public DocumentStyleSheets {
public:
    void setPreferredStylesheetSetName(const String&) final { }
    void evaluateMediaQueriesForViewportChange() final { }
    void evaluateMediaQueriesForAppearanceChange() final { }
    void didChangeStyleSheetEnvironment() final { }
    void didChangeExtensionStyleSheets() final { }
    void clearViewTransitionStyles() final { }
    void addViewTransitionKeyframes(Ref<StyleRuleKeyframes>&&) final { }
};

class NullStyleInvalidationClient final : public StyleInvalidationClient {
public:
    Token beginPseudoClassChange(Element&, CSSSelector::PseudoClass, bool, Style::InvalidationScope) final { return 0; }
    Token beginPseudoClassChangeAnyValue(Element&, CSSSelector::PseudoClass) final { return 0; }
    Token beginPseudoClassChanges(Element&, std::initializer_list<std::pair<CSSSelector::PseudoClass, bool>>) final { return 0; }
    Token beginPseudoClassChangesAnyValue(Element&, std::initializer_list<CSSSelector::PseudoClass>) final { return 0; }
    Token beginAttributeChange(Ref<Element>&&, const QualifiedName&, const AtomString&, const AtomString&) final { return 0; }
    Token beginClassChange(Ref<Element>&&, const SpaceSplitString&, const SpaceSplitString&) final { return 0; }
    Token beginIdChange(Ref<Element>&&, const AtomString&, const AtomString&) final { return 0; }
    Token beginChildChange(ContainerNode&, const ContainerNode::ChildChange&) final { return 0; }
    void invalidateAfterFinishedParsingChildren(Element&) final { }
    void invalidateShadowParts(ShadowRoot&) final { }
    void end(Token) final { }
};

class NullComputedStyleFacts final : public ComputedStyleFacts {
public:
    float usedZoom(const Style::ComputedStyle& style) const final { return 1; }
    bool hasNormalColorScheme(const Style::ComputedStyle& style) const final { return true; }
    OptionSet<ColorScheme> colorScheme(const Style::ComputedStyle& style) const final { return { }; }
    Style::Display display(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isVisibilityVisible(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isUsedVisibilityVisible(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool effectiveInert(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isOpacityTransparent(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isContentVisibilityVisible(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isContentVisibilityAuto(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isUsedContentVisibilityHidden(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isUsedContentVisibilityAuto(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool autoRevealsWhenFound(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool hasSizeContainment(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool hasUsedAppearance(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    StyleAppearance usedAppearance(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    WritingMode writingMode(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    UnicodeBidi unicodeBidi(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isUsedUserModifyReadOnly(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isUsedUserModifyReadWrite(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isUsedUserModifyReadWritePlaintextOnly(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isUsedUserSelectAll(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isUsedUserSelectNone(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isVisibilityHidden(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    const Style::ComputedStyle& defaultStyle() const final { RELEASE_ASSERT_NOT_REACHED(); }
    std::optional<float> fixedLogicalWidthResolvingZoom(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isUserDragElement(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isTouchActionAuto(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    const Style::ComputedStyle* pseudoElementStyle(const Style::ComputedStyle&, const Style::PseudoElementIdentifier&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isTextCombineNone(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool truncatesOverflowingText(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isCursorTypePointer(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isPositionFixed(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool usesViewportUnits(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isOverflowVisible(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isWidthAuto(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool isWidthPercent(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool hasContentData(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    const FontCascade& fontCascade(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    const FontCascade& defaultFontCascade() const final { RELEASE_ASSERT_NOT_REACHED(); }
    Color visitedDependentColorApplyingColorFilter(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    Color visitedDependentBackgroundColorApplyingColorFilter(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
};

class NullDocumentUpdateDriver final : public DocumentUpdateDriver {
public:
    void resolveStyle(Document::ResolveStyleType) final { }
    bool updateStyleIfNeeded() final { return false; }
    bool updateStyleIfNeededIgnoringPendingStylesheets() final { return false; }
    void scheduleFullStyleRebuild() final { }
    Document::UpdateLayoutResult updateLayout(OptionSet<LayoutOptions>, const Element*) final { return Document::UpdateLayoutResult::NoChange; }
    Document::UpdateLayoutResult updateLayoutIgnorePendingStylesheets(OptionSet<LayoutOptions>, const Element*) final { return Document::UpdateLayoutResult::NoChange; }
    bool updateLayoutIfDimensionsOutOfDate(Element&, OptionSet<DimensionsCheck>, OptionSet<LayoutOptions>) final { return false; }
    ComputedStyleHandle styleForElementIgnoringPendingStylesheets(Element&, const Style::ComputedStyle*, const std::optional<Style::PseudoElementIdentifier>&) final { return { }; }
    void createRenderTree() final { }
    void destroyRenderTree() final { }
    bool hasPendingRenderTreeUpdate() const final { return false; }
    void invalidateScrollbars() final {  }
    void updateEventRegions() final {  }
    void updateAccessibilityObjectRegions() final {  }
    void invalidateEventRegionsForFrame(HTMLFrameOwnerElement& element) final {  }
    void convertAbsoluteToClientQuads(Vector<FloatQuad>& quads, const Style::ComputedStyle& style) final {  }
    void convertAbsoluteToClientRects(Vector<FloatRect>& rects, const Style::ComputedStyle& style) final {  }
    void convertAbsoluteToClientRect(FloatRect& rect, const Style::ComputedStyle& style) final {  }
    CompositeOperator compositeOperatorForBackgroundColor(const Color& color, const RenderElement& renderer) const final { return CompositeOperator::SourceOver; }
    void updateMainArticleElementAfterLayout() final {  }
    bool hitTest(const HitTestRequest& request, const HitTestLocation& location, HitTestResult& result) final { return false; }
    Document::RegionFixedPair absoluteRegionForWheelEventTargets() final { return { }; }
    RefPtr<CaretPosition> caretPositionFromPoint(double x, double y, CaretPositionFromPointOptions options) final { return nullptr; }
    void containIntrinsicSizeChanged(const Vector<Ref<ResizeObserverEntry>>&, ResizeObserver&) final {  }
    void freezeActiveChain(Element& element) final {  }
    bool hitTest(const HitTestRequest& request, HitTestResult& result) final { return false; }
    Variant<Document::SkipTransition, Vector<AtomString>> resolveViewTransitionRule() final { return Document::SkipTransition { }; }
    void setVisuallyOrdered() final {  }
    void parsingDidFinish() final {  }
    bool isVisuallyNonEmpty() const final { return true; }
    bool hasEverPainted() const final { return false; }
    void setElementFocus(Element* element, bool focused) final {  }
    void documentWillBecomeInactive() final {  }
    void viewTransitionStateChanged(bool active) final {  }
    void suppressRenderingForViewTransition(bool suppressed) final {  }
    void serviceScrollAnimations() final {  }
    uint32_t willDispatchScrollEvent(Node& target) final { return 0; }
    void didDispatchScrollEvent(uint32_t token) final {  }
    void updateQuirksMode() final { }
    void repaintView() final { }
    LayoutRect absoluteEventHandlerBounds(bool& fixed) final { fixed = false; return { }; }
    void invalidateEventListenerRegions() final { }
    bool needsLayout() const final { return false; }
    void resetPendingRenderTreeUpdate() final { }
    void updateRenderTree(std::unique_ptr<Style::Update>&& styleUpdate) final {  }
    void updateTextRenderer(Text& text, unsigned offsetOfReplacedText, unsigned lengthOfReplacedText) final {  }
    void updateSVGRenderer(Element&, SVGRendererUpdateType) final {  }
    bool isPageBoxVisible(int pageIndex) final { return false; }
    void pageSizeAndMarginsInPixels(int pageIndex, IntSize& pageSize, int& marginTop, int& marginRight, int& marginBottom, int& marginLeft) final {  }
    bool isLayoutPending() const final { return false; }
    bool usesStyleBasedEditability() const final { return false; }
    bool postResolutionCallbacksAreSuspended() const final { return false; }
    PostResolutionToken suspendPostResolutionCallbacks(bool) final { return 0; }
    void resumePostResolutionCallbacks(PostResolutionToken) final { }
    // No style resolution ever happens, so there is no "after resolution" to run the callback in.
    void deprecatedQueuePostResolutionCallback(Function<void()>&&) final { }
};

// G3 SV2 (P0b): without a style layer no computed style exists, so the operations that read one are unreachable (as the
// facts are); the services answer as an engine without style does.
class NullDOMSVGStyleLayer final : public DOMSVGStyleLayer {
public:
    Color floodColorResolvingCurrentColor(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    Color floodColorResolvingCurrentColorApplyingColorFilter(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    float floodOpacity(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool floodColorContainsCurrentColor(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    Color lightingColorResolvingCurrentColorApplyingColorFilter(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    bool lightingColorContainsCurrentColor(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    Color stopColorIncludingOpacity(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    Color visitedDependentColor(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    std::optional<Path> pathFromCSSD(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    const SVGPathByteStream* pathByteStreamFromCSSD(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    String propertyValueSerialization(Element&, CSSPropertyID) final { return { }; }
    Color systemColorFromKeyword(CSSValueID, OptionSet<StyleColorOptions>) final { return { }; }
    void removeFontFaceForRule(Document&, StyleRuleFontFace&) final { }
    CSSToLengthConversionData lengthConversionData(const Style::ComputedStyle&, const Style::ComputedStyle*, const Style::ComputedStyle*, const Element&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    // Without a style layer only the absolute units resolve (they need no conversion data), as Style::computeNonCalcLengthDouble does for a default conversion data.
    double computeNonCalcLength(double value, CSS::LengthUnit unit, const CSSToLengthConversionData&) const final
    {
        using enum CSS::LengthUnit;
        switch (unit) {
        case Px:
            return value;
        case Cm:
            return CSS::pixelsPerCm * value;
        case Mm:
            return CSS::pixelsPerMm * value;
        case Q:
            return CSS::pixelsPerQ * value;
        case In:
            return CSS::pixelsPerInch * value;
        case Pt:
            return CSS::pixelsPerPt * value;
        case Pc:
            return CSS::pixelsPerPc * value;
        default:
            RELEASE_ASSERT_NOT_REACHED();
        }
    }
    float xHeightOfPrimaryFont(const Style::ComputedStyle&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    ComputedStyleHandle overrideComputedStyle(Element&, const Style::ComputedStyle*) final { return { }; }
};

class NullConstantPropertyStorage final : public ConstantPropertyStorage {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(NullConstantPropertyStorage);
public:
    const Values& values() const final
    {
        // As with computed-style facts, style values cannot exist without a style provider.
        RELEASE_ASSERT_NOT_REACHED();
    }
    void setValue(const AtomString&, Ref<CSSVariableData>&&) final { }
};

class NullDOMStyleLayer final : public DOMStyleLayer {
public:
    std::unique_ptr<ConstantPropertyStorage> createConstantPropertyStorage() final { return makeUnique<NullConstantPropertyStorage>(); }
    std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) final { return nullptr; }
    std::unique_ptr<TreeScopeStyleSheets> createShadowRootStyleSheets(ShadowRoot&) final { return makeUnique<NullTreeScopeStyleSheets>(); }
    TreeScopeStyleSheets& documentStyleSheets(Document&) final { return m_documentStyleSheets; }
    DocumentStyleSheets& documentStyleSheetSet(Document&) final { return m_documentStyleSheetSet; }
    const Style::ComputedStyle* resolveComputedStyle(Element&, ResolveComputedStyleMode) final { return nullptr; }
    const Style::ComputedStyle& resolvePseudoElementStyle(Element&, const Style::PseudoElementIdentifier&) final { RELEASE_ASSERT_NOT_REACHED(); }
    StyleInvalidationClient& invalidation() final { return m_invalidation; }
    const ComputedStyleFacts& facts() const final { return m_facts; }
    void destroyComputedStyle(Style::ComputedStyle* style) final { RELEASE_ASSERT(!style); }
    RefPtr<FontSelector> createFontSelector(Document&) final { return nullptr; }
    bool evaluateMediaQueryList(const Document&, const AtomString& mediaType, const MQ::MediaQueryList& list) final { return evaluateStandaloneMediaQueryList(mediaType, list); }
    OptionSet<MQ::MediaQueryDynamicDependency> mediaQueryDynamicDependencies(const Document&, const AtomString&, const MQ::MediaQueryList&) final { return { }; }
    SizesAttributeResult parseSizesAttribute(const Document&, const String&) final { return { }; }
    ParsedTransformList parseTransformListToMatrix(Document&, const String& string) final { return parseStandaloneTransformList(string); }
    ExceptionOr<IntersectionObserverMarginBox> parseIntersectionObserverMargin(String& margin, const String& marginName) final { return parseStandaloneIntersectionObserverMargin(margin, marginName); }
    Color systemColorFromKeyword(CSSValueID, OptionSet<StyleColorOptions>) final { return Color::black; }
    RefPtr<CSSValue> computedPropertyValue(const ComputedStyleTarget&, CSSPropertyID, ComputedStyleLayout, ComputedStyleValueType) final { return nullptr; }
    String computedPropertyValueSerialization(const ComputedStyleTarget&, CSSPropertyID, const CSS::SerializationContext&, ComputedStyleLayout, ComputedStyleValueType) final { return emptyString(); }
    RefPtr<DeprecatedCSSOMValue> computedPropertyDeprecatedCSSOMValue(const ComputedStyleTarget&, CSSPropertyID, CSSStyleDeclaration&) final { return nullptr; }
    RefPtr<CSSValue> computedCustomPropertyValue(const ComputedStyleTarget&, const AtomString&) final { return nullptr; }
    String computedCustomPropertyValueSerialization(const ComputedStyleTarget&, const AtomString&, const CSS::SerializationContext&) final { return emptyString(); }
    RefPtr<DeprecatedCSSOMValue> computedCustomPropertyDeprecatedCSSOMValue(const ComputedStyleTarget&, const AtomString&, CSSStyleDeclaration&) final { return nullptr; }
    Ref<MutableStyleProperties> computedCopyProperties(const ComputedStyleTarget&) final { return MutableStyleProperties::create(); }
    unsigned computedCustomPropertyCount(Element&, const std::optional<Style::PseudoElementIdentifier>&) final { return 0; }
    String computedCustomPropertyKeyAt(Element&, const std::optional<Style::PseudoElementIdentifier>&, unsigned) final { return String(); }
    std::optional<Vector<ComputedCustomPropertyEntry>> computedCustomPropertyEntries(Element&) final { return std::nullopt; }
    FontSelector* fontSelector(Document&, bool) final { return nullptr; }
    CSSFontSelector* cssFontSelector(Document&) final { return nullptr; }
    bool hasWebFontFaces(const Document&) const final { return false; }
    void clearFonts(Document&) final { }
    const Style::ComputedStyle& initialStyle(const Document&) final { RELEASE_ASSERT_NOT_REACHED(); }
    void invalidateCachedInitialStyle(Document&) final { }
    void evaluateMediaQueries(Document&) final { }
    MediaQueryMatcher& mediaQueryMatcher(Document&) final { RELEASE_ASSERT_NOT_REACHED(); }
    DocumentUpdateDriver& updateDriver(Document&) final { return m_updateDriver; }
    DOMSVGStyleLayer& svg() final { return m_svg; }

private:
    NullTreeScopeStyleSheets m_documentStyleSheets;
    NullDocumentStyleSheets m_documentStyleSheetSet;
    NullStyleInvalidationClient m_invalidation;
    NullComputedStyleFacts m_facts;
    NullDocumentUpdateDriver m_updateDriver;
    NullDOMSVGStyleLayer m_svg;
};

class NullDocumentLayoutQueries final : public DocumentLayoutQueries {
public:
    bool resizeObservationSizes(Element&, LayoutSize& content, LayoutSize& logicalContent, LayoutSize& border) final { content = { }; logicalContent = { }; border = { }; return true; }
    LayoutPoint resizeObservationLocation(Element&) final { return { }; }
    void dumpResizeObservationTarget(WTF::TextStream&, Element&) final {  }
    bool isBlockRenderer(const Node&) final { return false; }
    bool isVisibleTextRenderer(const Node&) final { return false; }
    bool isReplacedRenderer(const Node&) final { return false; }
    FloatRect clippedOverflowRectForRepaint(const Node&) final { return { }; }
    Vector<FloatRect> markerRects(Node&, const SimpleRange&) final { return { }; }
    void updateMainFrameLayoutForMarkers(Document&) final {  }
    std::unique_ptr<DocumentMarkerFrame> markerFrame(Document&) final { return nullptr; }
    IntRect imageOverlayContainerRect(HTMLElement&) final { return { }; }

    int offsetLeft(Element&) final { return 0; }
    int offsetTop(Element&) final { return 0; }
    int offsetWidth(Element&) final { return 0; }
    int offsetHeight(Element&) final { return 0; }
    Element* offsetParent(Element&) final { return nullptr; }
    int clientLeft(Element&) final { return 0; }
    int clientTop(Element&) final { return 0; }
    int clientWidth(Element&) final { return 0; }
    int clientHeight(Element&) final { return 0; }
    int scrollLeft(Element&) final { return 0; }
    int scrollTop(Element&) final { return 0; }
    void setScrollLeft(Element&, int) final { }
    void setScrollTop(Element&, int) final { }
    int scrollWidth(Element&) final { return 0; }
    int scrollHeight(Element&) final { return 0; }
    double currentCSSZoom(Element&) final { return 1.0; }
    FloatRect boundingClientRect(Element&) final { return { }; }
    Ref<DOMRectList> clientRects(Element&) final { return DOMRectList::create(); }
    IntRect boundingBoxInRootViewCoordinates(const Element&) const final { return { }; }
    std::optional<FrameIdentifier> rootFrameID(const Document&) const final { return std::nullopt; }
    // Element::absoluteEventBounds's no-renderer path: both flags are cleared before the empty rect is returned.
    LayoutRect absoluteEventBounds(Element&, bool& boundsIncludeAllDescendantElements, bool& includesFixedPositionElements) final
    {
        boundsIncludeAllDescendantElements = false;
        includesFixedPositionElements = false;
        return { };
    }
    RefPtr<Node> nodeFromPoint(TreeScope&, const LayoutPoint&, LayoutPoint*, HitTestSource) final { return nullptr; }
    Vector<Ref<Element>> elementsFromPoint(TreeScope&, double, double, HitTestSource) final { return { }; }
    std::optional<BoundaryPoint> caretPositionFromPoint(Document&, const LayoutPoint&, HitTestSource) final { return std::nullopt; }
    Ref<DOMRectList> clientRects(const Range&) final { return DOMRectList::create(); }
    Ref<DOMRect> boundingClientRect(const Range&) final { return DOMRect::create(); }
    Ref<DOMRect> boundingClientRect(const SimpleRange&) final { return DOMRect::create(); }
    LayoutRect absoluteBoundingRect(Node&, bool* isReplaced) final
    {
        *isReplaced = false;
        return { };
    }
    MouseEventRelativeLocation mouseEventRelativeLocation(Node&, const DoublePoint&, float, const MouseEventRelativeLocation& defaults) final { return defaults; }
    FloatPoint absoluteToLocal(const Node&, const DoublePoint& absolutePoint, CoordinateTransforms) final { return FloatPoint { absolutePoint }; }
    FloatPoint localToAbsolute(const Node&, const FloatPoint& localPoint, CoordinateTransforms) final { return localPoint; }
    LayoutSize imageSizeForElement(const Element&, CachedImage& image, float multiplier) final { return image.imageSize({ }, multiplier); }
    LayoutSize unclampedIntrinsicImageSizeForElement(const Element&, CachedImage& image, float density) final { return image.unclampedImageSize({ }, 1.0f, CachedImage::IntrinsicSize, density); }
    std::optional<IntSize> contentBoxSizeAdjustedForZoom(const Element&) final { return std::nullopt; }
    std::optional<float> contentBoxWidth(const Element&) final { return std::nullopt; }
    LayoutSize absoluteOutlineSize(const Node&) final { return { }; }
    float usedZoom(const Node&) final { return 1; }
    Element* tableCellAbove(const Element&) final { return nullptr; }
    bool haveSameOutOfFlowAncestor(const Node&, const Node&) final { return true; }
    std::optional<IntSize> visibleViewSize(Document&) final { return std::nullopt; }
    void setViewScrollPosition(Document&, const IntPoint&) final { }
    bool frameViewNeedsLayout(const Document&) final { return false; }
    std::optional<ViewScrollGeometry> viewScrollGeometry(const Document&) final { return std::nullopt; }
    IntRect absoluteBoundingBoxRect(const Element&) final { return { }; }
    std::optional<unsigned> zoomAdjustedContentBoxWidth(Element&) final { return std::nullopt; }
    std::optional<unsigned> zoomAdjustedContentBoxHeight(Element&) final { return std::nullopt; }
    std::optional<SliderThumbPosition> sliderThumbPositionFromPoint(Element&, Element&, Element&, const LayoutPoint&) final { return std::nullopt; }
    std::optional<SpinButtonPointerHit> spinButtonPointerHit(Element&, const DoublePoint&) final { return std::nullopt; }
    float spinButtonDecorationWidth(Element&, float) final { return 0; }
    bool resetTextFieldInnerScrollOnBlur(Element&, Element&) final { return false; }
    std::optional<Vector<SoftLineBreakPosition>> softLineBreakPositions(Element&) final { return std::nullopt; }
    std::optional<String> renderedTextOfFirstText(Element&) final { return std::nullopt; }
    bool hasNonEmptyBorderBoxHeight(const Node&) final { return false; }
    std::optional<FloatSize> containingBlockBorderBoxOrigin(Element&) final { return std::nullopt; }
    void scrollIntoViewWithOptions(Element&, Variant<bool, ScrollIntoViewOptions>&&) final { }
    void scrollIntoViewAligned(Element&, bool) final { }
    void scrollIntoViewIfNeeded(Element&, bool) final { }
    void scrollIntoViewIfNotVisible(Element&, bool, AllowScrollingOverflowHidden) final { }
    void scrollBoxTo(Element&, const ScrollToOptions&, ScrollClamping, ScrollSnapPointSelectionMethod, std::optional<FloatSize>) final { }
    String innerTextOfContents(Element& element) final { return element.textContent(true); }
    IntRect boundsInRootViewSpace(Element&) final { return { }; }
    IntRect screenRect(const Element&) const final { return { }; }
};

// RenderTheme's base-class answers, which are what a page without a platform theme gets: the constants of
// RenderTheme.h, and the shared base bodies of FormControlThemeBase for the three that compute something.
class NullFormControlTheme final : public FormControlTheme {
public:
    bool shouldHaveSpinButton(const HTMLInputElement& input) const final { return FormControlThemeBase::shouldHaveSpinButton(input); }
    bool shouldHaveCapsLockIndicator(const HTMLInputElement&) const final { return false; }
    bool supportsMeter(StyleAppearance) const final { return false; }
    bool supportsHover() const final { return false; }
    bool popsMenuByArrowKeys() const final { return false; }
    bool popsMenuBySpaceOrReturn() const final { return false; }
    // A style layer can be registered without a render layer, so these two do receive computed styles: they
    // answer as RenderTheme's base class does (Size::Normal; platformPopupInternalPaddingBox is all zero, so the
    // writing-mode mapping of popupInternalPaddingBox yields zero padding on every side).
    PopupMenuStyle::Size popupMenuSize(const Style::ComputedStyle&, IntRect&) const final { return PopupMenuStyle::Size::Normal; }
    Style::PaddingBox popupInternalPaddingBox(const Style::ComputedStyle&) const final
    {
        using namespace CSS::Literals;
        return Style::PaddingBox { 0_css_px };
    }
    int sliderTickOffsetFromTrackCenter() const final { return 0; }
    IntSize sliderTickSize() const final { return { }; }
    LayoutUnit sliderTickSnappingThreshold() const final { return 0; }
    bool hasSwitchHapticFeedback(SwitchTrigger) const final { return false; }
    Seconds switchAnimationHeldDuration() const final { return 0_s; }
    Seconds spinButtonInitialRepeatDelay() const final { return 250_ms; } // ScrollbarTheme's base answers
    Seconds spinButtonRepeatDelay() const final { return 50_ms; }
    Seconds switchAnimationVisuallyOnDuration() const final { return 0_s; }
    float switchPointerTrackingMagnitudeProportion() const final { return 0.4f; }
    Color datePlaceholderTextColor(const Color& textColor, const Color& backgroundColor) const final { return FormControlThemeBase::datePlaceholderTextColor(textColor, backgroundColor); }
    void createColorWellSwatchSubtree(HTMLElement&) final { }
    void setColorWellSwatchBackground(HTMLElement& swatch, Color color) final { FormControlThemeBase::setColorWellSwatchBackground(swatch, WTF::move(color)); }
};

// G3 SV2 (P0b): without a render layer there is no renderer, so every operation takes the branch of its call site that
// has none.
class NullDOMSVGRenderLayer final : public DOMSVGRenderLayer {
public:
    bool invalidateMaskResource(Element&) final { return false; }
    bool markFilterEffectForRepaint(Element&, RenderingResource*) final { return false; }
    RefPtr<RenderingResource> createFilterEffect(Element&, const Vector<Ref<FilterEffect>>&, const GraphicsContext&) final { return nullptr; }
    bool setFilterEffectAttribute(Element&, RenderingResource&, const QualifiedName&) final { return false; }
    bool setFilterEffectAttributeFromChild(Element&, RenderingResource&, const Element&, const QualifiedName&) final { return false; }
    bool filterEffectTaintsOrigin(const RenderingResource&) final { return false; }
    void setImageResourceCachedImage(Element&, const Function<RefPtr<CachedImage>()>&) final { }
    ImageViewportChange imageViewportAttributeChanged(Element&) final { return ImageViewportChange::NotAnImage; }
    std::optional<float> shapeTotalLength(const Element&) final { return std::nullopt; }
    std::optional<FloatPoint> shapePointAtLength(const Element&, float) final { return std::nullopt; }
    std::optional<bool> shapeIsPointInFill(const Element&, const FloatPoint&) final { return std::nullopt; }
    std::optional<bool> shapeIsPointInStroke(const Element&, const FloatPoint&) final { return std::nullopt; }
    FloatRect objectBoundingBox(const Element&) final { return { }; }
    FloatRect pathBoundingBox(const Element&) final { return { }; }
    std::optional<AffineTransform> layerBasedCTM(const Element&, const Element*, bool) final { return std::nullopt; }
    bool isHiddenContainer(const Element&) final { return false; }
    bool isFilterPrimitive(const Element&) final { return false; }
    void setNeedsShapeUpdate(Element&) final { }
    void transformAttributeChanged(Element&) final { }
    FloatSize useContainerTranslation(const Element&) final { return { }; }
    Path styledShapePath(const Element&) final { return { }; }
    void svgRootUpdate(Element&, RootUpdate) final { }
    AffineTransform screenScopeTransform(const Element&, const AffineTransform&) final { return { }; }
    RootViewportSize rootViewportSizeExcludingZoom(const Element&) final { return { }; }
    CSSTransformInfo cssTransformInfo(const Element&) final { return { }; }
    AffineTransform cssTransform(const Element&) final { RELEASE_ASSERT_NOT_REACHED(); }
    FloatPoint cssTransformOrigin(const Element&) final { RELEASE_ASSERT_NOT_REACHED(); }
    void renderElementToImageBuffer(Element&, const GraphicsContext&, const Function<void(RefPtr<ImageBuffer>&&, const FloatRect&)>&) final { }
};

class NullFormControlRendererOperations final : public FormControlRendererOperations {
public:
    bool hasRendererOfClass(const Node&, FormControlRendererClass) final { return false; }
    std::optional<unsigned> listBoxSize(const Node&) final { return std::nullopt; }
    int listBoxIndexAtOffset(const Node&, const IntSize&) final { return -1; }
    bool listBoxCanBeScrolledAndHasScrollableArea(const Node&) final { return false; }
    void listBoxScrollToRevealItem(const Node&, int) final { }
    void menuListItemBackgroundColor(const Node&, unsigned, Color&, bool&) final { }
    LayoutUnit menuListClientPaddingLeft(const Node&) final { return 0_lu; }
    LayoutUnit menuListClientPaddingRight(const Node&) final { return 0_lu; }
    IntRect absoluteBoundingBoxRect(const Node&) final { return { }; }
    IntRect absoluteBoundingBoxRectIgnoringTransforms(const Node&) final { return { }; }
    bool isAutoscrollRenderer(const Node&, const RenderBox*) final { return false; }
    String applyTextTransform(const Style::ComputedStyle&, const String& text) final { return text; }
    HostWindow* hostWindow(const Node&) final { return nullptr; }
};

class NullEditingLayoutQueries final : public EditingLayoutQueries {
public:
    OptionSet<EditingRendererKind> rendererKinds(const Node&) final { return { }; }
    int previousOffset(const Node&, unsigned current) final { return current - 1; }
    int previousOffsetForBackwardDeletion(const Node&, unsigned current) final { return current - 1; }
    int nextOffset(const Node&, unsigned current) final { return current + 1; }

    // No layout (the domtree-standalone contract, the answers of a document without renderers before the split): nothing is a
    // rendered candidate, so the canonical position of anything is null (as VisiblePosition's constructor computed it), while
    // upstream and downstream leave a position where it is.
    Position upstream(const Position& position, EditingBoundaryCrossingRule) final { return position; }
    Position downstream(const Position& position, EditingBoundaryCrossingRule) final { return position; }
    bool isCandidate(const Position&, AllowUserSelectNone) final { return false; }
    Position canonicalPosition(const Position&, AllowUserSelectNone) final { return { }; }
    Position nextVisuallyDistinctCandidate(const Position&) final { return { }; }
    Position adjustedSelectionStartForStyleComputation(const VisibleSelection& selection) final { return selection.start(); }
    void validateSelection(VisibleSelection& selection, TextGranularity) final { validateSelectionWithoutLayout(selection); }
    // A known unit expands to null positions (every VisiblePosition is null without layout), which Range::expand turns into
    // the TypeError it threw without renderers; an unknown unit leaves the range as it is.
    std::optional<std::pair<Position, Position>> expandedRangeEndpoints(const Position&, const Position&, const String& unit) final
    {
        if (unit == "word"_s || unit == "sentence"_s || unit == "block"_s || unit == "document"_s)
            return std::pair<Position, Position> { };
        return std::nullopt;
    }

    // No layout text: the character data the range contains.
    String plainText(const SimpleRange& range, TextIteratorBehaviors, bool) final
    {
        StringBuilder builder;
        for (auto& run : textRuns(range)) {
            if (auto* text = dynamicDowncast<Text>(run.node.get()))
                builder.append(StringView(text->data()).substring(run.startOffset, run.endOffset - run.startOffset));
        }
        return builder.toString();
    }
    SimpleRange findPlainText(const SimpleRange& range, const String&, FindOptions) final { return { range.start, range.start }; }
    // As the rendered count: a reversed range counts like its ordered one, an empty one is 0.
    uint64_t characterCount(const SimpleRange& range, TextIteratorBehaviors) final
    {
        auto ordered = range;
        auto ordering = treeOrder<ComposedTree>(range.start, range.end);
        if (is_gt(ordering))
            std::swap(ordered.start, ordered.end);
        else if (!is_lt(ordering))
            return 0;
        uint64_t count = 0;
        for (auto& run : textRuns(ordered))
            count += run.endOffset - run.startOffset;
        return count;
    }
    // The same pair the inline characterRange() of TextIterator.h builds from characterCount.
    CharacterRange characterRange(const BoundaryPoint& start, const SimpleRange& range, TextIteratorBehaviors behaviors) final
    {
        return { characterCount({ start, range.start }, behaviors), characterCount(range, behaviors) };
    }
    bool containsPlainText(const String& document, const String& target, FindOptions options) final
    {
        return options.contains(FindOption::CaseInsensitive) ? StringView(document).containsIgnoringASCIICase(target) : StringView(document).contains(target);
    }
    // The boundary point after `location` characters of character data (the scope's end when it is past the last one).
    BoundaryPoint resolveCharacterLocation(const SimpleRange& scope, uint64_t location, TextIteratorBehaviors) final
    {
        if (!location)
            return scope.start;
        uint64_t seen = 0;
        for (auto& run : textRuns(scope)) {
            uint64_t length = run.endOffset - run.startOffset;
            if (location - seen <= length)
                return { run.node.releaseNonNull(), static_cast<unsigned>(run.startOffset + (location - seen)) };
            seen += length;
        }
        return scope.end;
    }
    Vector<EditingTextRun> textRuns(const SimpleRange& range) final
    {
        Vector<EditingTextRun> runs;
        for (auto& node : intersectingNodes(range)) {
            auto* text = dynamicDowncast<Text>(node);
            if (!text)
                continue;
            unsigned start = &node == &range.startContainer() ? range.startOffset() : 0;
            unsigned end = &node == &range.endContainer() ? range.endOffset() : text->length();
            if (start < end)
                runs.append({ RefPtr<Node> { text }, start, end });
        }
        return runs;
    }
};

class NullDOMRenderLayer final : public DOMRenderLayer {
public:
    const OrderedHashSet<AtomString>& viewTransitionCapturedNames(const ViewTransition&) final
    {
        static NeverDestroyed<OrderedHashSet<AtomString>> empty;
        return empty;
    }
    std::optional<ViewTransitionCapturedFacts> viewTransitionCapturedElementFacts(const ViewTransition&, const AtomString&) final { return std::nullopt; }
    bool updateIntersectionObservations(IntersectionObserver&, const BrowsingContext&) final { return false; }
    ExceptionOr<void> captureOldViewTransitionState(ViewTransition&) final { return { }; }
    void activateViewTransition(ViewTransition&) final { }
    void handleViewTransitionFrame(ViewTransition&) final { }
    void clearViewTransition(ViewTransition&) final { }
    bool viewTransitionDocumentElementIsCaptured(const ViewTransition&) final { return false; }

    std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) final { return nullptr; }
    void suspendWidgetHierarchyUpdates() final { }
    void resumeWidgetHierarchyUpdates() final { }
    DocumentLayoutQueries& layoutQueries(Document&) final { return m_layoutQueries; }
    FormControlTheme& formControlTheme() final { return FormControlThemeBase::baseTheme(); }
    DOMSVGRenderLayer& svg() final { return m_svg; }
    FormControlRendererOperations& formControlRenderers() final { return m_formControlRenderers; }
    EditingLayoutQueries& editingLayout() final { return m_editingLayout; }
    void tearDownRenderers(Element&) final { }
    void tearDownRenderersForShadowRootInsertion(Element&) final { }
    void tearDownRenderersAfterSlotChange(Element&) final { }
    void tearDownRenderer(Text&) final { }
    void updateOrderedListItemValues(const HTMLOListElement&) final { }
    unsigned orderedListItemCount(const HTMLOListElement&) final { return 0; }
    void resetImageLoaderAnimation(Element&) final { }
    void updateImageLoaderRenderer(Element&, CachedImage*, bool) final { }
    bool imageLoaderContentIsVisible(const Element&) final { return false; }

private:
    NullDocumentLayoutQueries m_layoutQueries;
    NullDOMSVGRenderLayer m_svg;
    NullFormControlRendererOperations m_formControlRenderers;
    NullEditingLayoutQueries m_editingLayout;
};

class NullDOMAnimationLayer final : public DOMAnimationLayer {
public:
    std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) final { return nullptr; }
    std::unique_ptr<ElementExtension> createElementExtension(Element&) final { return nullptr; }
    DocumentTimeline* timeline(Document&) final { return nullptr; }
    Vector<Ref<WebAnimation>> getAnimations(Document&) final { return { }; }
    Vector<Ref<WebAnimation>> getAnimations(Element&, const std::optional<GetAnimationsOptions>&) final { return { }; }
    void elementWasRemoved(Element&) final { }
    void detachFromDocument(Document&) final { }
    void documentDidResolveStyle(Document&) final { }
    void contentVisibilityDidRevealSubtree(const Element&) final { }
    Vector<Ref<WebAnimation>> getAnimations(ShadowRoot&) final { return { }; }
    void keyframesRuleDidChange(Document&, const String&) final { }
    void cancelBackdropAnimations(Element&) final { }
    bool viewportSizeDidChange(Element&, const std::optional<Style::PseudoElementIdentifier>&) final { return false; }
    void queryContainerDidChange(Element&, const std::optional<Style::PseudoElementIdentifier>&) final { }
};

// A parser that ignores its input, bytes and strings alike; finishing it finishes the document (as
// RawDataDocumentParser does). The string entry points (Document::write's insert, the decoder's append and
// appendSynchronously, which forwards to append) are no-ops instead of RawDataDocumentParser's
// ASSERT_NOT_REACHED, so document.write on a document without a markup layer drops its text.
class NullDocumentParser final : public RawDataDocumentParser {
public:
    static Ref<NullDocumentParser> create(Document& document) { return adoptRef(*new NullDocumentParser(document)); }

private:
    explicit NullDocumentParser(Document& document)
        : RawDataDocumentParser(document)
    {
    }

    void appendBytes(DocumentWriter&, std::span<const uint8_t>) final { }
    void insert(SegmentedString&&) final { }
    void append(RefPtr<StringImpl>&&) final { }
};

class NullDOMMarkupLayer final : public DOMMarkupLayer {
public:
    Ref<DocumentParser> createXMLParser(Document& document, OptionSet<ParserContentPolicy>) final { return NullDocumentParser::create(document); }
    Ref<DocumentParser> createHTMLParser(HTMLDocument& document, OptionSet<ParserContentPolicy>) final { return NullDocumentParser::create(document); }
    Ref<DocumentParser> createTextParser(HTMLDocument& document) final { return NullDocumentParser::create(document); }
    // XMLDocumentParser::supportsXMLVersion's rule.
    bool tryFastParsingHTMLFragment(StringView source, Document& document, ContainerNode& container, Element& context, OptionSet<ParserContentPolicy> policy) final { return false; }
    unsigned maxCachedSetInnerHTMLStringSize() final { return 0; }
    bool supportsXMLVersion(const String& version) final { return version == "1.0"_s; }
    void parseHTMLFragment(const String&, DocumentFragment&, Element&, OptionSet<ParserContentPolicy>, CustomElementRegistry*) final { }
    bool parseXMLFragment(const String&, DocumentFragment&, Element*, OptionSet<ParserContentPolicy>) final { return false; }
    ExceptionOr<Ref<DocumentFragment>> createFragmentForInnerOuterHTML(Element& element, const String&, OptionSet<ParserContentPolicy>, CustomElementRegistry*, Element::CustomElementRegistryKind) final { return DocumentFragment::create(protect(element.document())); }
    ExceptionOr<Ref<DocumentFragment>> createContextualFragment(Element& element, const String&, OptionSet<ParserContentPolicy>) final { return DocumentFragment::create(protect(element.document())); }
    bool isOnStackOfOpenElements(const Document&, Element&) final { return false; }
    std::optional<HashMap<String, String>> parseProcessingInstructionAttributes(ResourceRequester&, const String&) final { return std::nullopt; }
};

class NullLinkLoaderHandle final : public LinkLoaderHandle {
public:
    void loadLink(const LinkLoadParameters&, Document&) final { }
    void cancelLoad() final { }
};

class NullLinkLoadingService final : public LinkLoadingService {
public:
    std::unique_ptr<LinkLoaderHandle> createLinkLoader(LinkLoaderClient&) final { return makeUniqueWithoutFastMallocCheck<NullLinkLoaderHandle>(); }
    void loadLinksFromHeader(const String&, const URL&, Document&, LinkMediaAttributeCheck) final { }
};

DOMStyleLayer* registeredStyleLayer;
DOMRenderLayer* registeredRenderLayer;
DOMAnimationLayer* registeredAnimationLayer;
DOMMarkupLayer* registeredMarkupLayer;
LinkLoadingService* registeredLinkLoading;

HashMap<AtomString, ElementNamespaceProvider*>& namespaceProviders()
{
    static NeverDestroyed<HashMap<AtomString, ElementNamespaceProvider*>> providers;
    return providers;
}

} // namespace

FormControlTheme& FormControlThemeBase::baseTheme()
{
    static NeverDestroyed<NullFormControlTheme> theme;
    return theme.get();
}

DOMStyleLayer& DOMLayerRegistry::style()
{
    if (registeredStyleLayer)
        return *registeredStyleLayer;
    return nullDOMStyleLayer();
}

DOMStyleLayer& nullDOMStyleLayer()
{
    static NeverDestroyed<NullDOMStyleLayer> nullLayer;
    return nullLayer.get();
}

EditingLayoutQueries& nullEditingLayoutQueries()
{
    static NeverDestroyed<NullEditingLayoutQueries> nullLayer;
    return nullLayer.get();
}

DOMRenderLayer& DOMLayerRegistry::render()
{
    if (registeredRenderLayer)
        return *registeredRenderLayer;
    static NeverDestroyed<NullDOMRenderLayer> nullLayer;
    return nullLayer.get();
}

DOMAnimationLayer& DOMLayerRegistry::animation()
{
    if (registeredAnimationLayer)
        return *registeredAnimationLayer;
    static NeverDestroyed<NullDOMAnimationLayer> nullLayer;
    return nullLayer.get();
}

DOMMarkupLayer& DOMLayerRegistry::markup()
{
    if (registeredMarkupLayer)
        return *registeredMarkupLayer;
    static NeverDestroyed<NullDOMMarkupLayer> nullLayer;
    return nullLayer.get();
}

LinkLoadingService& DOMLayerRegistry::linkLoading()
{
    if (registeredLinkLoading)
        return *registeredLinkLoading;
    static NeverDestroyed<NullLinkLoadingService> nullService;
    return nullService.get();
}

ElementNamespaceProvider* DOMLayerRegistry::namespaceProvider(const AtomString& namespaceURI)
{
    if (namespaceURI.isNull())
        return nullptr;
    return namespaceProviders().get(namespaceURI);
}

void DOMLayerRegistry::registerStyleLayer(DOMStyleLayer& layer)
{
    ASSERT(!registeredStyleLayer || registeredStyleLayer == &layer);
    registeredStyleLayer = &layer;
}

void DOMLayerRegistry::registerRenderLayer(DOMRenderLayer& layer)
{
    ASSERT(!registeredRenderLayer || registeredRenderLayer == &layer);
    registeredRenderLayer = &layer;
}

void DOMLayerRegistry::registerAnimationLayer(DOMAnimationLayer& layer)
{
    ASSERT(!registeredAnimationLayer || registeredAnimationLayer == &layer);
    registeredAnimationLayer = &layer;
}

void DOMLayerRegistry::registerMarkupLayer(DOMMarkupLayer& layer)
{
    ASSERT(!registeredMarkupLayer || registeredMarkupLayer == &layer);
    registeredMarkupLayer = &layer;
}

void DOMLayerRegistry::registerLinkLoading(LinkLoadingService& service)
{
    ASSERT(!registeredLinkLoading || registeredLinkLoading == &service);
    registeredLinkLoading = &service;
}

void DOMLayerRegistry::registerNamespaceProvider(const AtomString& namespaceURI, ElementNamespaceProvider& provider)
{
    ASSERT(!namespaceURI.isNull());
    auto result = namespaceProviders().add(namespaceURI, &provider);
    ASSERT_UNUSED(result, result.isNewEntry || result.iterator->value == &provider);
}

// Transitional no-op registrations (G3 P0). Each implementer package deletes its line in the P0b commit that
// defines the function in its own layer: IS registerStyleLayer, IR registerRenderLayer, AN
// registerAnimationLayer, MD registerMarkupLayer, SV registerSVGNamespace. All five are now defined in their own layers.

} // namespace WebCore
