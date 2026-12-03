// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/ComputedStyleFacts.h>
#include <WebCore/DOMStyleLayer.h>
#include <WebCore/DocumentExtension.h>
#include <wtf/TZoneMalloc.h>

namespace WebCore {

namespace Style {
class StyleScopeInvalidationServices;
}

// G3 D2: the style extension of a document. D1 moves the members that belong to the style layer
// (Style::DocumentScope, the font selector, the constant property map...) into it; until then it has no state.
class StyleDocumentExtension final : public DocumentExtension {
    WTF_MAKE_TZONE_ALLOCATED(StyleDocumentExtension);
};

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
    const TreeScopeStyleSheets& styleSheetsForNode(const Node&) final;
    const Style::ComputedStyle* resolveComputedStyle(Element&, ResolveComputedStyleMode) final;
    const Style::ComputedStyle& resolvePseudoElementStyle(Element&, const Style::PseudoElementIdentifier&) final;
    StyleInvalidationClient& invalidation() final;
    const ComputedStyleFacts& facts() const final;
    void destroyComputedStyle(Style::ComputedStyle*) final;
    RefPtr<FontSelector> createFontSelector(Document&) final;
    DocumentUpdateDriver& updateDriver(Document&) final;

    // ComputedStyleFacts.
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
    const FontCascade& fontCascade(const Style::ComputedStyle&) const final;
    Color visitedDependentColorApplyingColorFilter(const Style::ComputedStyle&) const final;
    Color visitedDependentBackgroundColorApplyingColorFilter(const Style::ComputedStyle&) const final;

    StyleDOMServices() = default; // public for NeverDestroyed; use singleton()

private:
    ScopeInvalidationServicesFactory m_scopeInvalidationServicesFactory { nullptr };
    AnchorScrollAdjustmentCallback m_anchorScrollAdjustmentCallback { nullptr };
    UpdateDriverProvider m_updateDriverProvider { nullptr };
};

} // namespace WebCore
