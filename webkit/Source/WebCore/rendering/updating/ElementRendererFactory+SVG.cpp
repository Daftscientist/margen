// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "ElementRendererFactory.h"

#include "config.h"
#include "Document.h"
#include "LegacyRenderSVGEllipse.h"
#include "LegacyRenderSVGForeignObject.h"
#include "LegacyRenderSVGHiddenContainer.h"
#include "LegacyRenderSVGImage.h"
#include "LegacyRenderSVGPath.h"
#include "LegacyRenderSVGRect.h"
#include "LegacyRenderSVGResourceClipper.h"
#include "LegacyRenderSVGResourceFilter.h"
#include "LegacyRenderSVGResourceFilterPrimitive.h"
#include "LegacyRenderSVGResourceLinearGradient.h"
#include "LegacyRenderSVGResourceMarker.h"
#include "LegacyRenderSVGResourceMasker.h"
#include "LegacyRenderSVGResourcePattern.h"
#include "LegacyRenderSVGResourceRadialGradient.h"
#include "LegacyRenderSVGRoot.h"
#include "LegacyRenderSVGTransformableContainer.h"
#include "LegacyRenderSVGViewportContainer.h"
#include "RenderElement.h"
#include "RenderObject.h"
#include "RenderSVGEllipse.h"
#include "RenderSVGForeignObject.h"
#include "RenderSVGGradientStop.h"
#include "RenderSVGHiddenContainer.h"
#include "RenderSVGImage.h"
#include "RenderSVGInline.h"
#include "RenderSVGPath.h"
#include "RenderSVGRect.h"
#include "RenderSVGResourceClipper.h"
#include "RenderSVGResourceFilter.h"
#include "RenderSVGResourceFilterPrimitive.h"
#include "RenderSVGResourceLinearGradient.h"
#include "RenderSVGResourceMarker.h"
#include "RenderSVGResourceMasker.h"
#include "RenderSVGResourcePattern.h"
#include "RenderSVGResourceRadialGradient.h"
#include "RenderSVGRoot.h"
#include "RenderSVGText.h"
#include "RenderSVGTextPath.h"
#include "RenderSVGTransformableContainer.h"
#include "RenderSVGTSpan.h"
#include "RenderSVGViewportContainer.h"
#include "RenderTreePosition.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "SVGAElement.h"
#include "SVGAltGlyphElement.h"
#include "SVGCircleElement.h"
#include "SVGClipPathElement.h"
#include "SVGDefsElement.h"
#include "SVGElementTypeHelpers.h"
#include "SVGEllipseElement.h"
#include "SVGFilterElement.h"
#include "SVGFilterPrimitiveStandardAttributes.h"
#include "SVGForeignObjectElement.h"
#include "SVGGElement.h"
#include "SVGGraphicsElement.h"
#include "SVGImageElement.h"
#include "SVGLinearGradientElement.h"
#include "SVGMarkerElement.h"
#include "SVGMaskElement.h"
#include "SVGNames.h"
#include "SVGPathElement.h"
#include "SVGPatternElement.h"
#include "SVGRadialGradientElement.h"
#include "SVGRectElement.h"
#include "SVGStopElement.h"
#include "SVGSVGElement.h"
#include "SVGSwitchElement.h"
#include "SVGSymbolElement.h"
#include "SVGTextElement.h"
#include "SVGTextPathElement.h"
#include "SVGTRefElement.h"
#include "SVGTSpanElement.h"
#include "SVGUseElement.h"

namespace WebCore {

// G3 SV2 (D4): the render-layer bodies of the SVG elements' createElementRenderer(), moved unchanged out of svg/*.cpp. Each is
// reached through createRendererForElement() from the element's rendererKind().

// G3 SV2 (D4): the render-layer bodies of the SVG elements' createElementRenderer(), moved unchanged out of svg/*.cpp. Each is
// reached through createRendererForElement() from the element's rendererKind().

RenderPtr<RenderElement> createRendererForSVGGraphicsElement(SVGGraphicsElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGPath>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGPath>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGTSpanElement(SVGTSpanElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return createRenderer<RenderSVGTSpan>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGFilterPrimitiveStandardAttributes(SVGFilterPrimitiveStandardAttributes& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGResourceFilterPrimitive>(element, WTF::move(style));

    return createRenderer<LegacyRenderSVGResourceFilterPrimitive>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGFilterElement(SVGFilterElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGResourceFilter>(element, WTF::move(style));

    return createRenderer<LegacyRenderSVGResourceFilter>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGRadialGradientElement(SVGRadialGradientElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGResourceRadialGradient>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGResourceRadialGradient>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGStopElement(SVGStopElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return createRenderer<RenderSVGGradientStop>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGAltGlyphElement(SVGAltGlyphElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return createRenderer<RenderSVGTSpan>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGTextElement(SVGTextElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return createRenderer<RenderSVGText>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGEllipseElement(SVGEllipseElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGEllipse>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGEllipse>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGLinearGradientElement(SVGLinearGradientElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGResourceLinearGradient>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGResourceLinearGradient>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGMaskElement(SVGMaskElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGResourceMasker>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGResourceMasker>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGAElement(SVGAElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    RefPtr svgParent = dynamicDowncast<SVGElement>(element.parentNode());
    if (svgParent && svgParent->isTextContent())
        return createRenderer<RenderSVGInline>(RenderObject::Type::SVGInline, element, WTF::move(style));

    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGTransformableContainer>(element, WTF::move(style));

    return createRenderer<LegacyRenderSVGTransformableContainer>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGRectElement(SVGRectElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGRect>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGRect>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGMarkerElement(SVGMarkerElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGResourceMarker>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGResourceMarker>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGCircleElement(SVGCircleElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGEllipse>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGEllipse>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGPathElement(SVGPathElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGPath>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGPath>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGForeignObjectElement(SVGForeignObjectElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    element.document().setMayHaveRenderedSVGForeignObjects();
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGForeignObject>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGForeignObject>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGImageElement(SVGImageElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGImage>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGImage>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGGElement(SVGGElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    // FIXME: [LBSE] Support hidden containers
    if (element.document().settings().layerBasedSVGEngineEnabled()) {
        if (style.display() == Style::DisplayType::None)
            return createRenderer<RenderSVGHiddenContainer>(RenderObject::Type::SVGHiddenContainer, element, WTF::move(style));
        return createRenderer<RenderSVGTransformableContainer>(element, WTF::move(style));
    }

    // SVG 1.1 testsuite explicitly uses constructs like <g display="none"><linearGradient>
    // We still have to create renderers for the <g> & <linearGradient> element, though the
    // subtree may be hidden - we only want the resource renderers to exist so they can be
    // referenced from somewhere else.
    if (style.display() == Style::DisplayType::Contents)
        return nullptr;
    if (style.display() == Style::DisplayType::None)
        return createRenderer<LegacyRenderSVGHiddenContainer>(RenderObject::Type::LegacySVGHiddenContainer, element, WTF::move(style));
    return createRenderer<LegacyRenderSVGTransformableContainer>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGPatternElement(SVGPatternElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGResourcePattern>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGResourcePattern>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGClipPathElement(SVGClipPathElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGResourceClipper>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGResourceClipper>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGTextPathElement(SVGTextPathElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return createRenderer<RenderSVGTextPath>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGSwitchElement(SVGSwitchElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGTransformableContainer>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGTransformableContainer>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGDefsElement(SVGDefsElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGHiddenContainer>(RenderObject::Type::SVGHiddenContainer, element, WTF::move(style));
    return createRenderer<LegacyRenderSVGHiddenContainer>(RenderObject::Type::LegacySVGHiddenContainer, element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGSymbolElement(SVGSymbolElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGHiddenContainer>(RenderObject::Type::SVGHiddenContainer, element, WTF::move(style));
    return createRenderer<LegacyRenderSVGHiddenContainer>(RenderObject::Type::LegacySVGHiddenContainer, element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGTRefElement(SVGTRefElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return createRenderer<RenderSVGInline>(RenderObject::Type::SVGInline, element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGSVGElement(SVGSVGElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.isOutermostSVGSVGElement()) {
        if (element.document().settings().layerBasedSVGEngineEnabled()) {
            element.document().setMayHaveRenderedSVGRootElements();
            return createRenderer<RenderSVGRoot>(element, WTF::move(style));
        }
        return createRenderer<LegacyRenderSVGRoot>(element, WTF::move(style));
    }

    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGViewportContainer>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGViewportContainer>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForSVGUseElement(SVGUseElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (style.display() == Style::DisplayType::Contents)
        return nullptr;
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return createRenderer<RenderSVGTransformableContainer>(element, WTF::move(style));
    return createRenderer<LegacyRenderSVGTransformableContainer>(element, WTF::move(style));
}

} // namespace WebCore
