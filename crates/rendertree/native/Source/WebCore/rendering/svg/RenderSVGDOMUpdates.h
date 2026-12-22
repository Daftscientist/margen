// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "DOMSVGLayers.h"
#include "ElementRendererUpdate.h"
#include <wtf/TZoneMalloc.h>

namespace WebCore {

class FloatRect;
class RenderBoxModelObject;
class RenderElement;
class SVGClipPathElement;
class SVGGraphicsElement;
class SVGMaskElement;
class SVGTextPositioningElement;
enum class RepaintRectCalculation : bool;

// G3 SV2 (P0b): the render-layer side of svgdom. The bodies are the SVG element -> renderer calls that lived in svg/*.cpp,
// moved unchanged with their renderer-type guards (design D3/C4b).
class RenderSVGDOMUpdates final : public DOMSVGRenderLayer {
    WTF_MAKE_TZONE_ALLOCATED(RenderSVGDOMUpdates);
public:
    static RenderSVGDOMUpdates& singleton();

    bool invalidateMaskResource(Element&) final;
    bool markFilterEffectForRepaint(Element&, RenderingResource* effect) final;
    RefPtr<RenderingResource> createFilterEffect(Element& primitive, const Vector<Ref<FilterEffect>>& inputs, const GraphicsContext& destination) final;
    bool setFilterEffectAttribute(Element& primitive, RenderingResource& effect, const QualifiedName&) final;
    bool setFilterEffectAttributeFromChild(Element& primitive, RenderingResource& effect, const Element& child, const QualifiedName&) final;
    bool filterEffectTaintsOrigin(const RenderingResource& effect) final;
    void setImageResourceCachedImage(Element&, const Function<RefPtr<CachedImage>()>&) final;
    ImageViewportChange imageViewportAttributeChanged(Element&) final;
    std::optional<float> shapeTotalLength(const Element&) final;
    std::optional<FloatPoint> shapePointAtLength(const Element&, float distance) final;
    std::optional<bool> shapeIsPointInFill(const Element&, const FloatPoint&) final;
    std::optional<bool> shapeIsPointInStroke(const Element&, const FloatPoint&) final;
    FloatRect objectBoundingBox(const Element&) final;
    FloatRect pathBoundingBox(const Element&) final;
    std::optional<AffineTransform> layerBasedCTM(const Element&, const Element*, bool) final;
    bool isHiddenContainer(const Element&) final;
    bool isFilterPrimitive(const Element&) final;
    void setNeedsShapeUpdate(Element&) final;
    void transformAttributeChanged(Element&) final;
    FloatSize useContainerTranslation(const Element&) final;
    Path styledShapePath(const Element&) final;
    void svgRootUpdate(Element&, RootUpdate) final;
    AffineTransform screenScopeTransform(const Element&, const AffineTransform& viewBoxTransform) final;
    RootViewportSize rootViewportSizeExcludingZoom(const Element&) final;
    CSSTransformInfo cssTransformInfo(const Element&) final;
    AffineTransform cssTransform(const Element&) final;
    FloatPoint cssTransformOrigin(const Element&) final;
    void renderElementToImageBuffer(Element& target, const GraphicsContext& destination, const Function<void(RefPtr<ImageBuffer>&&, const FloatRect&)>& completion) final;

    RenderSVGDOMUpdates() = default; // public for NeverDestroyed; use singleton()
};

// RenderElement::elementStateDidChange() forwards the ElementRendererUpdate::SVG* values here. False: not an SVG value.
bool dispatchSVGElementStateDidChange(RenderElement&, ElementRendererUpdate);

// G3 Z: renderer-only resource algorithms of the clip-path, mask and text positioning elements (formerly members of the
// svgdom classes, declared there for their render callers).
RefPtr<SVGGraphicsElement> shouldApplyPathClipping(const SVGClipPathElement&);
FloatRect calculateClipContentRepaintRect(SVGClipPathElement&, RepaintRectCalculation);
FloatRect calculateMaskContentRepaintRect(SVGMaskElement&, RepaintRectCalculation);
RefPtr<SVGTextPositioningElement> textPositioningElementFromRenderer(RenderBoxModelObject&);

} // namespace WebCore
