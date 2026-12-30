// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "ElementRendererFactory.h"

#include "HTMLBRElement.h"
#include "HTMLImageElement.h"
#include "HTMLNames.h"
#include "HTMLParserIdioms.h"
#include "HTMLWBRElement.h"
#include "RenderElement.h"
#include "RenderImage.h"
#include "RenderLineBreak.h"
#include "RenderReplaced.h"
#include "RenderTreePosition.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

// G3 H3 (D4): the renderer creation of the HTML elements that H3 owns, moved from HTMLBRElement,
// HTMLWBRElement and HTMLImageElement. Each element's rendererKind() selects it in createRendererForElement().

RenderPtr<RenderElement> createRendererForHTMLBRElement(HTMLBRElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (RenderElement::isContentDataSupported(style.content()))
        return RenderElement::createFor(element, WTF::move(style));

    return createRenderer<RenderLineBreak>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForHTMLImageElement(HTMLImageElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (style.content().isData())
        return RenderElement::createFor(element, WTF::move(style));

    return createRenderer<RenderImage>(RenderObject::Type::Image, element, WTF::move(style), nullptr, element.imageDevicePixelRatio());
}

RenderPtr<RenderElement> createRendererForHTMLWBRElement(HTMLWBRElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return createRenderer<RenderLineBreak>(element, WTF::move(style));
}

// A <canvas>, <iframe>, <video>, <embed> or <object>: a box with the size of such an element and nothing in it. Margen draws no canvas,
// plays no video and loads no other document, but the rest of the page is laid out around the box, as around an image that did not load.
class RenderUndrawnContent final : public RenderReplaced {
    WTF_MAKE_TZONE_ALLOCATED_INLINE(RenderUndrawnContent);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(RenderUndrawnContent);
public:
    RenderUndrawnContent(Element& element, Style::ComputedStyle&& style)
        : RenderReplaced(typeFor(element), element, WTF::move(style))
    {
        updateNaturalSize();
    }

private:
    // The type says how the rest of the engine treats the box: a canvas and a video have a natural ratio, the others have not.
    static Type typeFor(const Element& element)
    {
        if (element.hasTagName(HTMLNames::canvasTag))
            return Type::HTMLCanvas;
        if (element.hasTagName(HTMLNames::videoTag))
            return Type::Video;
        if (element.hasTagName(HTMLNames::iframeTag))
            return Type::IFrame;
        return Type::EmbeddedObject;
    }

    ASCIILiteral renderName() const final
    {
        if (isRenderHTMLCanvas())
            return "RenderHTMLCanvas"_s;
        if (isRenderVideo())
            return "RenderVideo"_s;
        return isRenderIFrame() ? "RenderIFrame"_s : "RenderEmbeddedObject"_s;
    }

    bool paintsContent() const final { return false; }

    void intrinsicSizeChanged() final
    {
        updateNaturalSize();
        setNeedsLayoutAndInvalidateContentLogicalWidths();
    }

    void updateNaturalSize()
    {
        auto size = LayoutSize { cDefaultWidth, cDefaultHeight };
        if (isRenderHTMLCanvas()) {
            // The size of a canvas's bitmap is what its attributes say. The element makes a new renderer when they change.
            auto dimension = [&](const QualifiedName& name, int fallback) {
                auto value = parseHTMLNonNegativeInteger(protect(element())->attributeWithoutSynchronization(name));
                return value ? static_cast<int>(*value) : fallback;
            };
            size = { dimension(HTMLNames::widthAttr, cDefaultWidth), dimension(HTMLNames::heightAttr, cDefaultHeight) };
        }
        size.scale(style().usedZoom());
        setIntrinsicSize(size);
    }
};

RenderPtr<RenderElement> createRendererForUndrawnContent(Element& element, Style::ComputedStyle&& style)
{
    return createRenderer<RenderUndrawnContent>(element, WTF::move(style));
}

} // namespace WebCore
