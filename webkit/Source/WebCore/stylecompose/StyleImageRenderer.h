// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include <WebCore/StyleImage.h>
namespace WebCore {
class RenderElement;
class CSSImageValue;
class GeneratedImage;
class Image;
class GraphicsContext;
class TreeScope;
class LegacyRenderSVGResourceContainer;
class RenderSVGResourceContainer;
namespace Style {
class CachedImage;
struct BackgroundLayer;
struct MaskLayer;
class GeneratedImage;
class MultiImage;
class CursorImage;
class CrossfadeImage;
class FilterImage;
class GradientImage;
class ColorImage;
class NamedImage;
class PaintImage;
class InvalidImage;
}
namespace StyleCompose {
class StyleImageRenderer {
public:
    explicit StyleImageRenderer(const Style::Image& descriptor) : m_descriptor(descriptor) { }
    bool isLoaded(const RenderElement* renderer) const;
    bool canRender(const RenderElement* renderer, float multiplier) const;
    bool currentFrameIsComplete(const RenderElement* renderer) const;
    bool knownToBeOpaque(const RenderElement& renderer) const;
    FloatSize imageSize(const RenderElement* renderer, float multiplier, ImageSizeType sizeType = ImageSizeType::UsedSize) const;
    void computeIntrinsicDimensions(const RenderElement* renderer, float& width, float& height, FloatSize& ratio) const;
    void setContainerContextForRenderer(const RenderElement& renderer, const FloatSize& size, float zoom, const WTF::URL& url = { }) const;
    RefPtr<WebCore::Image> image(const RenderElement* renderer, const FloatSize& size, const GraphicsContext& context, bool firstLine = false) const;
    static Style::StyleImageInputs inputsForRenderer(const RenderElement*);
    void addClient(RenderElement&) const;
    void removeClient(RenderElement&) const;
    bool hasClient(RenderElement&) const;
    static bool hasOpaqueImage(const Style::BackgroundLayer&, const RenderElement&);
    static bool hasOpaqueImage(const Style::MaskLayer&, const RenderElement&);
    static bool knownToBeOpaque(const CSSImageValue&, const RenderElement&);
    static RenderSVGResourceContainer* renderSVGResource(const Style::CachedImage&, const RenderElement*);
    static LegacyRenderSVGResourceContainer* legacyRenderSVGResource(const Style::CachedImage&, const RenderElement*);
private:
    const Style::Image& m_descriptor;
};
}
}
