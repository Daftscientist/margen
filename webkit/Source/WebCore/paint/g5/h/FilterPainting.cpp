// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// Filter effects for the render tree (FilterPainter): the filter objects of layers and the effects of SVG filter primitives.

#include "config.h"
#include "FilterPainter.h"

#include "CSSFilterRenderer.h"
#include "ContainerNodeInlines.h"
#include "Element.h"
#include "FilterEffect.h"
#include "GraphicsContext.h"
#include "ImageBuffer.h"
#include "NodeRendererInlines.h"
#include "NullGraphicsContext.h"
#include "RenderElement.h"
#include "RenderLayer.h"
#include "RenderLayerFilters.h"
#include "SVGFilterElement.h"
#include "SVGFilterRenderer.h"
#include "SVGElementTypeHelpers.h"
#include "SVGFilterEffectBuilder.h"
#include "SVGFilterPrimitiveStandardAttributes.h"
#include "SVGRenderingContext.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

class IntegratedFilterPainter final : public FilterPainter {
    Ref<LayerFilters> createLayerFilters(RenderLayer& layer, FloatSize scale) final
    {
        return RenderLayerFilters::create(layer, scale);
    }

    bool isIdentity(const RenderElement& renderer, const Style::FilterReference& reference) final
    {
        return CSSFilterRenderer::isIdentity(renderer, reference);
    }

    RefPtr<RenderingResource> createEffect(Element& primitive, const Vector<Ref<FilterEffect>>& inputs, const GraphicsContext& destination) final
    {
        return SVGFilterEffectBuilder::createFilterEffect(downcast<SVGFilterPrimitiveStandardAttributes>(primitive), inputs, destination);
    }

    bool setEffectAttribute(Element& primitive, RenderingResource& effect, const QualifiedName& attribute) final
    {
        return SVGFilterEffectBuilder::setFilterEffectAttribute(downcast<SVGFilterPrimitiveStandardAttributes>(primitive), *SVGFilterEffectBuilder::filterEffect(&effect), attribute);
    }

    bool setEffectAttributeFromChild(Element& primitive, RenderingResource& effect, const Element& child, const QualifiedName& attribute) final
    {
        return SVGFilterEffectBuilder::setFilterEffectAttributeFromChild(downcast<SVGFilterPrimitiveStandardAttributes>(primitive), *SVGFilterEffectBuilder::filterEffect(&effect), child, attribute);
    }

    bool effectTaintsOrigin(const RenderingResource& effect) final
    {
        return SVGFilterEffectBuilder::filterEffect(&const_cast<RenderingResource&>(effect))->taintsOrigin();
    }

    void dumpFilterEffects(TextStream& ts, SVGFilterElement& filterElement) final
    {
        auto placeholderFilter = SVGFilterRenderer::create(&filterElement, filterElement, {
            .referenceBox = { },
            .filterRegion = { },
            .scale = { 1, 1 },
        }, FilterRenderingMode::Software, { }, NullGraphicsContext());
        if (!placeholderFilter)
            return;
        TextStream::IndentScope indentScope(ts);
        placeholderFilter->externalRepresentation(ts, FilterRepresentation::TestOutput);
    }

    FilterEffect* effectFromHandle(RenderingResource* handle) final
    {
        return SVGFilterEffectBuilder::filterEffect(handle);
    }

    void renderElementToImageBuffer(Element& target, const GraphicsContext& destinationContext, NOESCAPE const Function<void(RefPtr<ImageBuffer>&&, const FloatRect&)>& completion) final
    {
        CheckedPtr renderer = target.renderer();
        if (!renderer)
            return;

        auto absoluteTransform = SVGRenderingContext::calculateTransformationToOutermostCoordinateSystem(*renderer);
        if (!absoluteTransform.isInvertible())
            return;

        // Ignore 2D rotation, as it doesn't affect the image size.
        FloatSize scale(absoluteTransform.xScale(), absoluteTransform.yScale());
        auto imageRect = renderer->repaintRectInLocalCoordinates();

        RefPtr imageBuffer = destinationContext.createScaledImageBuffer(imageRect, scale);
        if (!imageBuffer)
            return;

        auto& context = imageBuffer->context();
        SVGRenderingContext::renderSubtreeToContext(context, *renderer, AffineTransform());

        completion(WTF::move(imageBuffer), imageRect);
    }
};

void installFilterPainter()
{
    static NeverDestroyed<IntegratedFilterPainter> painter;
    FilterPainter::install(painter.get());
}

} // namespace WebCore
