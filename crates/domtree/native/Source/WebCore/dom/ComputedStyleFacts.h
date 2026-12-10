// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/StyleAppearance.h>
#include <WebCore/RenderStyleConstants.h>
#include <wtf/OptionSet.h>
#include <WebCore/StyleDisplay.h>
#include <WebCore/UnicodeBidi.h>
#include <optional>

namespace WebCore {

class Color;
class FontCascade;
class WritingMode;

namespace Style {
class ComputedStyle;
struct PseudoElementIdentifier;
}

// G3 D5/C5: the computed-style facts that DOM semantics read today (focusability, editability, visibility
// checks, form-control appearance, text direction, quirks, popup menu styles). Each operation reads the
// same field through the same Style::ComputedStyle getter as the caller does today (IS implements it);
// predicates replace comparisons with render-layer enums (rendering/style/RenderStyleConstants.h).
// Lower code never includes StyleComputedStyle+GettersInlines.h.
class ComputedStyleFacts {
public:
    // display(); Style::Display is a style value type (cssmodel).
    virtual float usedZoom(const Style::ComputedStyle& style) const = 0;
    virtual bool hasNormalColorScheme(const Style::ComputedStyle& style) const = 0;
    virtual OptionSet<ColorScheme> colorScheme(const Style::ComputedStyle& style) const = 0;
    virtual Style::Display display(const Style::ComputedStyle&) const = 0;

    virtual bool isVisibilityVisible(const Style::ComputedStyle&) const = 0;     // visibility() == Visibility::Visible
    virtual bool isVisibilityHidden(const Style::ComputedStyle&) const = 0;      // P0b (H1): visibility() == Visibility::Hidden (Collapse is neither)
    virtual bool isUsedVisibilityVisible(const Style::ComputedStyle&) const = 0; // usedVisibility() == Visibility::Visible
    virtual bool effectiveInert(const Style::ComputedStyle&) const = 0;
    virtual bool isOpacityTransparent(const Style::ComputedStyle&) const = 0;    // opacity().isTransparent()

    virtual bool isContentVisibilityVisible(const Style::ComputedStyle&) const = 0;   // contentVisibility() == Visible
    virtual bool isContentVisibilityAuto(const Style::ComputedStyle&) const = 0;      // contentVisibility() == Auto
    virtual bool isUsedContentVisibilityHidden(const Style::ComputedStyle&) const = 0; // usedContentVisibility() == Hidden
    virtual bool isUsedContentVisibilityAuto(const Style::ComputedStyle&) const = 0;   // usedContentVisibility() == Auto
    virtual bool autoRevealsWhenFound(const Style::ComputedStyle&) const = 0;
    virtual bool hasSizeContainment(const Style::ComputedStyle&) const = 0;           // containerType().hasSizeContainment()

    virtual bool hasUsedAppearance(const Style::ComputedStyle&) const = 0;
    virtual StyleAppearance usedAppearance(const Style::ComputedStyle&) const = 0;

    virtual WritingMode writingMode(const Style::ComputedStyle&) const = 0;
    virtual UnicodeBidi unicodeBidi(const Style::ComputedStyle&) const = 0;

    // usedUserModify() and usedUserSelect() as Node::computeEditability and willRespondToMouseClickEvents read them.
    virtual bool isUsedUserModifyReadOnly(const Style::ComputedStyle&) const = 0;
    virtual bool isUsedUserModifyReadWrite(const Style::ComputedStyle&) const = 0;
    virtual bool isUsedUserModifyReadWritePlaintextOnly(const Style::ComputedStyle&) const = 0;
    virtual bool isUsedUserSelectAll(const Style::ComputedStyle&) const = 0;
    virtual bool isUsedUserSelectNone(const Style::ComputedStyle&) const = 0;
    virtual bool isUserDragElement(const Style::ComputedStyle&) const = 0;           // userDrag() == UserDrag::Element

    virtual bool isTouchActionAuto(const Style::ComputedStyle&) const = 0;           // touchAction().isAuto()
    virtual bool isTextCombineNone(const Style::ComputedStyle&) const = 0;           // textCombine() == TextCombine::None
    virtual bool isTextOverflowEllipsis(const Style::ComputedStyle&) const = 0;      // textOverflow() == TextOverflow::Ellipsis
    virtual bool isCursorTypePointer(const Style::ComputedStyle&) const = 0;         // cursorType() == CursorType::Pointer

    // P0b (N1): ComputedStyleBase::pseudoElementStyle(), the cached style of a pseudo-element of this style (null if none).
    virtual const Style::ComputedStyle* pseudoElementStyle(const Style::ComputedStyle&, const Style::PseudoElementIdentifier&) const = 0;

    // Quirks (dom/Quirks.cpp).
    virtual bool isPositionFixed(const Style::ComputedStyle&) const = 0;             // position() == PositionType::Fixed
    virtual bool usesViewportUnits(const Style::ComputedStyle&) const = 0;
    virtual bool isOverflowVisible(const Style::ComputedStyle&) const = 0;
    virtual bool isWidthAuto(const Style::ComputedStyle&) const = 0;                 // width().isAuto()
    virtual bool isWidthPercent(const Style::ComputedStyle&) const = 0;              // width().isPercent()
    // P0b (H3): HTMLImageElement::isReplaced reads content().isData().
    virtual bool hasContentData(const Style::ComputedStyle&) const = 0;              // content().isData()

    // P0b (H1): logicalWidth().tryFixed() resolved against usedZoomForLength() (SearchInputType::decorationWidth: the width of a
    // search field's decoration buttons); nullopt when the logical width is not a fixed length.
    virtual std::optional<float> fixedLogicalWidthResolvingZoom(const Style::ComputedStyle&) const = 0;

    // Popup menu styles (HTMLSelectElement, SearchInputType).
    // P0b (H1): a style of initial values (Style::ComputedStyle::create()), for DOM code that reads the style of a renderer and
    // falls back to the defaults when it has none (SearchInputType::menuStyle). One shared object; callers only read it.
    virtual const Style::ComputedStyle& defaultStyle() const = 0;

    virtual const FontCascade& fontCascade(const Style::ComputedStyle&) const = 0;
    // P0b (H2, Z): the font of a freshly created default style (Style::ComputedStyle::createPtr()->fontCascade()). By reference to one
    // font the style layer keeps: a dom caller that copied a FontCascade by value destroyed it, which put FontCascadeFonts and its
    // display-list text cache into the domtree closure (G3 Z42).
    virtual const FontCascade& defaultFontCascade() const = 0;
    virtual Color visitedDependentColorApplyingColorFilter(const Style::ComputedStyle&) const = 0;
    virtual Color visitedDependentBackgroundColorApplyingColorFilter(const Style::ComputedStyle&) const = 0;

protected:
    ~ComputedStyleFacts() = default;
};

} // namespace WebCore
