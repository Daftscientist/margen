// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/ComputedStyleFacts.h>
#include <WebCore/DOMStyleLayer.h>
#include "StyleDocumentExtension.h"
#include <wtf/TZoneMalloc.h>

namespace WebCore {

namespace Style {
class StyleScopeInvalidationServices;
}

// G3 D1/D5/D6/D7/C15: the style layer as the DOM sees it. One object implements the layer and the computed-style
// facts. Every operation is the expression the DOM caller evaluates today: the stylesheet collections are the
// document's and shadow roots' Style::Scope objects, the facts read the same Style::ComputedStyle getter, the font
// selector is the one Document creates. Registered by registerStyleLayer().
class StyleDOMServices final : public DOMStyleLayer, public ComputedStyleFacts {
public:
    static StyleDOMServices& singleton();

    // D8: the update driver is implemented by the compose component (O5), which registers its provider when D1
    // moves Document's style and layout driving into it. No DOM caller uses the driver before then.
    using UpdateDriverProvider = DocumentUpdateDriver& (*)(Document&);
    void setUpdateDriverProvider(UpdateDriverProvider);

    // G4 P3: compose supplies real render facts/actions through the style extension.
    using ScopeInvalidationServicesFactory = std::unique_ptr<Style::StyleScopeInvalidationServices> (*)(Document&);
    // nullptr restores the lower default; return the previous registration.
    ScopeInvalidationServicesFactory setScopeInvalidationServicesFactory(ScopeInvalidationServicesFactory);
    using AnchorScrollAdjustmentCallback = void (*)(Document&);
    void setAnchorScrollAdjustmentCallback(AnchorScrollAdjustmentCallback);
    void updateAnchorScrollAdjustments(Document&) const;
    std::unique_ptr<Style::StyleScopeInvalidationServices> createScopeInvalidationServices(Document&) const;

    // DOMStyleLayer.
    std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) final;
    std::unique_ptr<TreeScopeStyleSheets> createShadowRootStyleSheets(ShadowRoot&) final;
    TreeScopeStyleSheets& documentStyleSheets(Document&) final;
    DocumentStyleSheets& documentStyleSheetSet(Document&) final;
    const Style::ComputedStyle* resolveComputedStyle(Element&, ResolveComputedStyleMode) final;
    const Style::ComputedStyle& resolvePseudoElementStyle(Element&, const Style::PseudoElementIdentifier&) final;
    StyleInvalidationClient& invalidation() final;
    const ComputedStyleFacts& facts() const final;
    void destroyComputedStyle(Style::ComputedStyle*) final;
    RefPtr<FontSelector> createFontSelector(Document&) final;
    FontSelector* fontSelector(Document&, bool) final;
    bool hasWebFontFaces(const Document&) const final;
    void clearFonts(Document&) final;
    const Style::ComputedStyle& initialStyle(const Document&) final;
    void invalidateCachedInitialStyle(Document&) final;
    void evaluateMediaQueries(Document&) final;
    MediaQueryMatcher& mediaQueryMatcher(Document&) final;
    DocumentUpdateDriver& updateDriver(Document&) final;
    DOMSVGStyleLayer& svg() final;

    std::unique_ptr<ConstantPropertyStorage> createConstantPropertyStorage() final;
    bool evaluateMediaQueryList(const Document&, const AtomString& mediaType, const MQ::MediaQueryList&) final;
    OptionSet<MQ::MediaQueryDynamicDependency> mediaQueryDynamicDependencies(const Document&, const AtomString& mediaType, const MQ::MediaQueryList&) final;
    SizesAttributeResult parseSizesAttribute(const Document&, const String& sizes) final;
    ParsedTransformList parseTransformListToMatrix(Document&, const String&) final;
    ExceptionOr<IntersectionObserverMarginBox> parseIntersectionObserverMargin(String&, const String&) final;
    Color systemColorFromKeyword(CSSValueID, OptionSet<StyleColorOptions>) final;
    RefPtr<CSSValue> computedPropertyValue(const ComputedStyleTarget&, CSSPropertyID, ComputedStyleLayout, ComputedStyleValueType) final;
    String computedPropertyValueSerialization(const ComputedStyleTarget&, CSSPropertyID, const CSS::SerializationContext&, ComputedStyleLayout, ComputedStyleValueType) final;
    RefPtr<DeprecatedCSSOMValue> computedPropertyDeprecatedCSSOMValue(const ComputedStyleTarget&, CSSPropertyID, CSSStyleDeclaration&) final;
    RefPtr<CSSValue> computedCustomPropertyValue(const ComputedStyleTarget&, const AtomString&) final;
    String computedCustomPropertyValueSerialization(const ComputedStyleTarget&, const AtomString&, const CSS::SerializationContext&) final;
    RefPtr<DeprecatedCSSOMValue> computedCustomPropertyDeprecatedCSSOMValue(const ComputedStyleTarget&, const AtomString&, CSSStyleDeclaration&) final;
    Ref<MutableStyleProperties> computedCopyProperties(const ComputedStyleTarget&) final;
    unsigned computedCustomPropertyCount(Element&, const std::optional<Style::PseudoElementIdentifier>&) final;
    String computedCustomPropertyKeyAt(Element&, const std::optional<Style::PseudoElementIdentifier>&, unsigned index) final;
    std::optional<Vector<ComputedCustomPropertyEntry>> computedCustomPropertyEntries(Element&) final;

    // ComputedStyleFacts.
    float usedZoom(const Style::ComputedStyle& style) const final;
    bool hasNormalColorScheme(const Style::ComputedStyle& style) const final;
    OptionSet<ColorScheme> colorScheme(const Style::ComputedStyle& style) const final;
    Style::Display display(const Style::ComputedStyle&) const final;
    bool isVisibilityVisible(const Style::ComputedStyle&) const final;
    bool isUsedVisibilityVisible(const Style::ComputedStyle&) const final;
    bool effectiveInert(const Style::ComputedStyle&) const final;
    bool isOpacityTransparent(const Style::ComputedStyle&) const final;
    bool isContentVisibilityVisible(const Style::ComputedStyle&) const final;
    bool isContentVisibilityAuto(const Style::ComputedStyle&) const final;
    bool isUsedContentVisibilityHidden(const Style::ComputedStyle&) const final;
    bool isUsedContentVisibilityAuto(const Style::ComputedStyle&) const final;
    bool autoRevealsWhenFound(const Style::ComputedStyle&) const final;
    bool hasSizeContainment(const Style::ComputedStyle&) const final;
    bool hasUsedAppearance(const Style::ComputedStyle&) const final;
    StyleAppearance usedAppearance(const Style::ComputedStyle&) const final;
    WritingMode writingMode(const Style::ComputedStyle&) const final;
    UnicodeBidi unicodeBidi(const Style::ComputedStyle&) const final;
    bool isUsedUserModifyReadOnly(const Style::ComputedStyle&) const final;
    bool isUsedUserModifyReadWrite(const Style::ComputedStyle&) const final;
    bool isUsedUserModifyReadWritePlaintextOnly(const Style::ComputedStyle&) const final;
    bool isUsedUserSelectAll(const Style::ComputedStyle&) const final;
    bool isUsedUserSelectNone(const Style::ComputedStyle&) const final;
    bool isVisibilityHidden(const Style::ComputedStyle&) const final;
    const Style::ComputedStyle& defaultStyle() const final;
    std::optional<float> fixedLogicalWidthResolvingZoom(const Style::ComputedStyle&) const final;
    bool isUserDragElement(const Style::ComputedStyle&) const final;
    bool isTouchActionAuto(const Style::ComputedStyle&) const final;
    const Style::ComputedStyle* pseudoElementStyle(const Style::ComputedStyle&, const Style::PseudoElementIdentifier&) const final;
    bool isTextCombineNone(const Style::ComputedStyle&) const final;
    bool isTextOverflowEllipsis(const Style::ComputedStyle&) const final;
    bool isCursorTypePointer(const Style::ComputedStyle&) const final;
    bool isPositionFixed(const Style::ComputedStyle&) const final;
    bool usesViewportUnits(const Style::ComputedStyle&) const final;
    bool isOverflowVisible(const Style::ComputedStyle&) const final;
    bool isWidthAuto(const Style::ComputedStyle&) const final;
    bool isWidthPercent(const Style::ComputedStyle&) const final;
    bool hasContentData(const Style::ComputedStyle&) const final;
    const FontCascade& fontCascade(const Style::ComputedStyle&) const final;
    const FontCascade& defaultFontCascade() const final;
    Color visitedDependentColorApplyingColorFilter(const Style::ComputedStyle&) const final;
    Color visitedDependentBackgroundColorApplyingColorFilter(const Style::ComputedStyle&) const final;

    StyleDOMServices() = default; // public for NeverDestroyed; use singleton()

private:
    ScopeInvalidationServicesFactory m_scopeInvalidationServicesFactory { nullptr };
    AnchorScrollAdjustmentCallback m_anchorScrollAdjustmentCallback { nullptr };
    UpdateDriverProvider m_updateDriverProvider { nullptr };
};

} // namespace WebCore
