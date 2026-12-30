/*
 * Copyright (C) 2018 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE. 
 */

#include "config.h"
#include "HTMLUnknownElement.h"

#include "CSSPropertyNames.h"
#include "CSSUnits.h"
#include "ElementInlines.h"
#include "HTMLNames.h"
#include "HTMLParserIdioms.h"
#include "MutableStyleProperties.h"
#include "NodeName.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(HTMLUnknownElement);

HTMLUnknownElement::~HTMLUnknownElement() = default;

// Whether the element is a box of its own size, in which its children do not show (the renderer is made in createRendererForUndrawnContent).
bool HTMLUnknownElement::isReplaced(const Style::ComputedStyle*) const
{
    switch (elementName()) {
    case ElementNames::HTML::canvas:
    case ElementNames::HTML::iframe:
    case ElementNames::HTML::video:
    case ElementNames::HTML::embed:
        return true;
    case ElementNames::HTML::object:
        // An <object> without data stands for its children, the fallback content.
        return !attributeWithoutSynchronization(HTMLNames::dataAttr).string().containsOnly<isASCIIWhitespace>();
    default:
        return false;
    }
}

bool HTMLUnknownElement::rendererIsNeeded(const Style::ComputedStyle& style)
{
    // An <embed> without a source and a type stands for nothing (HTMLEmbedElement::rendererIsNeeded).
    if (elementName() == ElementNames::HTML::embed && !hasAttributeWithoutSynchronization(HTMLNames::srcAttr) && !hasAttributeWithoutSynchronization(HTMLNames::typeAttr))
        return false;
    return HTMLElement::rendererIsNeeded(style);
}

void HTMLUnknownElement::attributeChanged(const QualifiedName& name, const AtomString& oldValue, const AtomString& newValue, AttributeModificationReason reason)
{
    HTMLElement::attributeChanged(name, oldValue, newValue, reason);

    auto changesRenderer = [&] {
        switch (elementName()) {
        case ElementNames::HTML::canvas:
            return name == HTMLNames::widthAttr || name == HTMLNames::heightAttr;
        case ElementNames::HTML::embed:
            return name == HTMLNames::srcAttr || name == HTMLNames::typeAttr;
        case ElementNames::HTML::object:
            return name == HTMLNames::dataAttr;
        default:
            return false;
        }
    }();
    if (changesRenderer && isConnected())
        invalidateStyleAndRenderersForSubtree();
}

bool HTMLUnknownElement::hasPresentationalHintsForAttribute(const QualifiedName& name) const
{
    switch (elementName()) {
    case ElementNames::HTML::iframe:
        if (name == HTMLNames::frameborderAttr)
            return true;
        [[fallthrough]];
    case ElementNames::HTML::canvas:
    case ElementNames::HTML::video:
        if (name == HTMLNames::widthAttr || name == HTMLNames::heightAttr)
            return true;
        break;
    case ElementNames::HTML::object:
        if (name == HTMLNames::borderAttr)
            return true;
        [[fallthrough]];
    case ElementNames::HTML::embed:
        if (name == HTMLNames::widthAttr || name == HTMLNames::heightAttr || name == HTMLNames::vspaceAttr || name == HTMLNames::hspaceAttr || name == HTMLNames::alignAttr)
            return true;
        break;
    default:
        break;
    }
    return HTMLElement::hasPresentationalHintsForAttribute(name);
}

// The rules of the classes WebKit has for these elements: HTMLCanvasElement, HTMLIFrameElement, HTMLVideoElement, HTMLPlugInElement,
// HTMLEmbedElement and HTMLObjectElement.
void HTMLUnknownElement::collectPresentationalHintsForAttribute(const QualifiedName& name, const AtomString& value, MutableStyleProperties& style)
{
    auto element = elementName();
    auto isFrame = element == ElementNames::HTML::iframe;
    auto isVideo = element == ElementNames::HTML::video;
    auto isPlugIn = element == ElementNames::HTML::embed || element == ElementNames::HTML::object;

    if (element == ElementNames::HTML::canvas && (name == HTMLNames::widthAttr || name == HTMLNames::heightAttr)) {
        applyAspectRatioWithoutDimensionalRulesFromWidthAndHeightAttributesToStyle(attributeWithoutSynchronization(HTMLNames::widthAttr), attributeWithoutSynchronization(HTMLNames::heightAttr), style);
        return;
    }
    if ((isFrame || isVideo || isPlugIn) && (name == HTMLNames::widthAttr || name == HTMLNames::heightAttr)) {
        addHTMLLengthToStyle(style, name == HTMLNames::widthAttr ? CSSPropertyWidth : CSSPropertyHeight, value);
        if (isVideo)
            applyAspectRatioFromWidthAndHeightAttributesToStyle(attributeWithoutSynchronization(HTMLNames::widthAttr), attributeWithoutSynchronization(HTMLNames::heightAttr), style);
        return;
    }
    if ((isFrame || isPlugIn) && name == HTMLNames::alignAttr) {
        applyAlignmentAttributeToStyle(value, style);
        return;
    }
    if (isFrame && name == HTMLNames::frameborderAttr) {
        if (!parseHTMLInteger(value).value_or(0))
            addPropertyToPresentationalHintStyle(style, CSSPropertyBorderWidth, 0, CSSUnitType::CSS_PX);
        return;
    }
    if (isPlugIn && name == HTMLNames::vspaceAttr) {
        addHTMLLengthToStyle(style, CSSPropertyMarginTop, value);
        addHTMLLengthToStyle(style, CSSPropertyMarginBottom, value);
        return;
    }
    if (isPlugIn && name == HTMLNames::hspaceAttr) {
        addHTMLLengthToStyle(style, CSSPropertyMarginLeft, value);
        addHTMLLengthToStyle(style, CSSPropertyMarginRight, value);
        return;
    }
    if (element == ElementNames::HTML::embed && name == HTMLNames::hiddenAttr) {
        // A hidden <embed> has a box without a size, for the pages that play a sound with it.
        addPropertyToPresentationalHintStyle(style, CSSPropertyWidth, 0, CSSUnitType::CSS_PX);
        addPropertyToPresentationalHintStyle(style, CSSPropertyHeight, 0, CSSUnitType::CSS_PX);
        return;
    }
    if (element == ElementNames::HTML::object && name == HTMLNames::borderAttr) {
        applyBorderAttributeToStyle(value, style);
        return;
    }
    HTMLElement::collectPresentationalHintsForAttribute(name, value, style);
}

} // namespace WebCore

