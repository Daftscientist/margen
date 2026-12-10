// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "StyleImageRenderer.h"
#include "StyleImageCreation.h"
#include "StyleBackgroundLayer.h"
#include "StyleMaskLayer.h"
#include "RenderElement.h"
namespace WebCore::StyleCompose {
bool StyleImageRenderer::isLoaded(const RenderElement* renderer) const
{
    return const_cast<Style::Image&>(m_descriptor).isLoaded(renderer);
}
bool StyleImageRenderer::canRender(const RenderElement* renderer, float multiplier) const
{
    return const_cast<Style::Image&>(m_descriptor).canRender(renderer, multiplier);
}
bool StyleImageRenderer::currentFrameIsComplete(const RenderElement* renderer) const
{
    return const_cast<Style::Image&>(m_descriptor).currentFrameIsComplete(renderer);
}
bool StyleImageRenderer::knownToBeOpaque(const RenderElement& renderer) const
{
    return const_cast<Style::Image&>(m_descriptor).knownToBeOpaque(renderer);
}
FloatSize StyleImageRenderer::imageSize(const RenderElement* renderer, float multiplier, ImageSizeType type) const
{
    return const_cast<Style::Image&>(m_descriptor).imageSize(renderer, multiplier, type);
}
void StyleImageRenderer::computeIntrinsicDimensions(const RenderElement* renderer, float& width, float& height, FloatSize& ratio) const
{
    return const_cast<Style::Image&>(m_descriptor).computeIntrinsicDimensions(renderer, width, height, ratio);
}
void StyleImageRenderer::setContainerContextForRenderer(const RenderElement& renderer, const FloatSize& size, float zoom, const WTF::URL& url) const
{
    return const_cast<Style::Image&>(m_descriptor).setContainerContextForRenderer(renderer, size, zoom, url);
}
RefPtr<WebCore::Image> StyleImageRenderer::image(const RenderElement* renderer, const FloatSize& size, const GraphicsContext& context, bool firstLine) const
{
    return const_cast<Style::Image&>(m_descriptor).image(renderer, size, context, firstLine);
}
void StyleImageRenderer::addClient(RenderElement& renderer) const
{
    return const_cast<Style::Image&>(m_descriptor).addClient(renderer);
}
void StyleImageRenderer::removeClient(RenderElement& renderer) const
{
    return const_cast<Style::Image&>(m_descriptor).removeClient(renderer);
}
bool StyleImageRenderer::hasClient(RenderElement& renderer) const
{
    return const_cast<Style::Image&>(m_descriptor).hasClient(renderer);
}
bool StyleImageRenderer::knownToBeOpaque(const CSSImageValue& value, const RenderElement& renderer)
{
    return Style::knownToBeOpaque(value, renderer);
}
bool StyleImageRenderer::hasOpaqueImage(const Style::BackgroundLayer& layer, const RenderElement& renderer)
{
    return layer.hasOpaqueImage(renderer);
}
bool StyleImageRenderer::hasOpaqueImage(const Style::MaskLayer& layer, const RenderElement& renderer)
{
    return layer.hasOpaqueImage(renderer);
}
}
