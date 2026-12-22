// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/FloatRect.h>
#include <WebCore/LayoutRect.h>
#include <WebCore/StyleFilter.h>
#include <wtf/Forward.h>
#include <wtf/RefCounted.h>

namespace WebCore {

class Element;
class FilterEffect;
class GraphicsContext;
class ImageBuffer;
class QualifiedName;
class RenderElement;
class RenderLayer;
class RenderingResource;
class SVGFilterElement;

// The filters of a layer (`filter` property): built and applied by painting (RenderLayerFilters), owned by the layer, which
// says when they are stale.
class LayerFilters : public RefCounted<LayerFilters> {
public:
    virtual ~LayerFilters() = default;

    virtual void detachFromLayer() = 0;
    virtual bool hasFilter() const = 0;
    virtual void clearFilter() = 0;
    virtual void expandDirtySourceRect(const LayoutRect&) = 0;
    virtual void updateReferenceFilterClients(const Style::Filter&) = 0;
    virtual void removeReferenceFilterClients() = 0;
    // How far the filter result reaches outside the box.
    virtual IntOutsets outsetsFor(RenderElement&, const FloatRect& targetBoundingBox) const = 0;
};

// Building filter effects. The paint stage installs its painter with the layer paint family (paint/g5/h/FilterPainting.cpp). In a
// process that never paints none is installed: layers then have no filter objects and SVG filter primitives no effects, while
// the styles and the renderers of both exist as usual.
class FilterPainter {
public:
    virtual ~FilterPainter() = default;

    virtual Ref<LayerFilters> createLayerFilters(RenderLayer&, FloatSize scale) = 0;
    // Whether an SVG <filter> changes nothing. False when the element is missing.
    virtual bool isIdentity(const RenderElement&, const Style::FilterReference&) = 0;

    // The effect of an SVG filter primitive element, behind the handle that the element keeps (DOMSVGRenderLayer).
    virtual RefPtr<RenderingResource> createEffect(Element& primitive, const Vector<Ref<FilterEffect>>& inputs, const GraphicsContext& destination) = 0;
    virtual bool setEffectAttribute(Element& primitive, RenderingResource& effect, const QualifiedName&) = 0;
    virtual bool setEffectAttributeFromChild(Element& primitive, RenderingResource& effect, const Element& child, const QualifiedName&) = 0;
    virtual bool effectTaintsOrigin(const RenderingResource&) = 0;
    virtual FilterEffect* effectFromHandle(RenderingResource*) = 0;
    // The effects of an SVG <filter>, one per line, as render tree dumps list them.
    virtual void dumpFilterEffects(WTF::TextStream&, SVGFilterElement&) = 0;
    // Draws the element's renderer for an feImage that names an element.
    virtual void renderElementToImageBuffer(Element&, const GraphicsContext& destination, NOESCAPE const Function<void(RefPtr<ImageBuffer>&&, const FloatRect&)>& completion) = 0;

    // The painter lives as long as the process.
    static void install(FilterPainter&);
    static FilterPainter* installed();
};

// Whether the filter leaves everything as it is.
bool isIdentityFilter(const RenderElement&, const Style::Filter&);

} // namespace WebCore
