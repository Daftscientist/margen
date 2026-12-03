// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"

#include "DOMLayerRegistry.h"
#include "DOMRenderLayer.h"
#include "Element.h"
#include "FormControlTheme.h"
#include "HTMLOptionElement.h"
#include "HTMLSelectElement.h"
#include "ResolvedStyle.h"
#include "SelectFallbackButtonElement.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleKeyword+Mappings.h"
#include "StyleResolver.h"
#include "StyleTextAlign.h"

namespace WebCore {
namespace Style {

// G3 C3 (custom style bodies move to the style layer): SelectFallbackButtonElement::resolveCustomStyle, moved unchanged out of
// html/shadow/SelectFallbackButtonElement.cpp as an entry of the custom-style table (StyleCustomStyleResolvers.cpp, keyed by
// CustomStyleKind::SelectFallbackButtonElement). The theme call goes through FormControlTheme, as the style layer has no RenderTheme.
std::optional<UnadjustedStyle> resolveSelectFallbackButtonElementStyle(Element& element, const ResolutionContext& resolutionContext, const ComputedStyle* hostStyle)
{
    if (!hostStyle)
        return std::nullopt;

    auto elementStyle = element.resolveStyle(resolutionContext);
    CheckedRef style = *elementStyle.style;

    auto hostTextAlign = hostStyle->textAlign();
    if (hostTextAlign == Style::TextAlign::Start)
        style->setTextAlign(hostStyle->writingMode().isBidiLTR() ? Style::TextAlign::Left : Style::TextAlign::Right);
    else if (hostTextAlign == Style::TextAlign::End)
        style->setTextAlign(hostStyle->writingMode().isBidiLTR() ? Style::TextAlign::Right : Style::TextAlign::Left);
    else
        style->setTextAlign(hostTextAlign);

    // Apply direction and unicodeBidi from the selected option for proper bidirectional text rendering.
    Ref selectElement = downcast<SelectFallbackButtonElement>(element).selectElement();
    for (auto& item : selectElement->listItems()) {
        RefPtr option = dynamicDowncast<HTMLOptionElement>(item.get());
        if (!option || !option->selected())
            continue;

        if (CheckedPtr optionStyle = option->computedStyleForEditability()) {
            style->setDirection(optionStyle->writingMode().bidiDirection());
            style->setUnicodeBidi(optionStyle->unicodeBidi());
        }
        break;
    }

    if (hostStyle->usedAppearance() != StyleAppearance::Base) {
        style->setFlexGrow(1);
        style->setFlexShrink(1);
        // min-width: 0; is needed for correct shrinking.
        style->setLogicalMinWidth(0_css_px);

        style->setMarginBefore(CSS::Keyword::Auto { });
        style->setMarginAfter(CSS::Keyword::Auto { });
        style->setAlignSelf(CSS::Keyword::FlexStart { });

        auto paddingBox = DOMLayerRegistry::render().formControlTheme().popupInternalPaddingBox(*hostStyle);
        style->setPaddingBox(WTF::move(paddingBox));
    }

    return elementStyle;
}

} // namespace Style

// Transitional (D15): StyleTreeResolver still calls the Element::resolveCustomStyle virtual (G4's file); it forwards to the table
// entry. Z removes the virtual together with the fallback of Style::resolveCustomStyle().
std::optional<Style::UnadjustedStyle> SelectFallbackButtonElement::resolveCustomStyle(const Style::ResolutionContext& resolutionContext, const Style::ComputedStyle* hostStyle)
{
    return Style::resolveSelectFallbackButtonElementStyle(*this, resolutionContext, hostStyle);
}

} // namespace WebCore
