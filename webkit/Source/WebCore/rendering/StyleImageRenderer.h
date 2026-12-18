// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include <WebCore/StyleImage.h>
#include <WebCore/StyleImageInputs.h>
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
// Realizes a style image (a Style::Image descriptor resolved by the style layer) for one renderer: whether it is loaded
// and can be drawn, its size, its intrinsic dimensions and the drawable image, and the renderer's registration as a
// client of the image. It belongs to the render tree: everything it answers depends on the renderer (its style, its
// document's device scale factor, the SVG resource renderers it references), and its callers are renderers, layout and
// paint. (It was StyleCompose::StyleImageRenderer in the style composer, which made the lower layers call up into it.)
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
    static Style::StyleImageClientIdentifier clientIdentifierForRenderer(const RenderElement&);
    void addClient(RenderElement&) const;
    void removeClient(RenderElement&) const;
    bool hasClient(RenderElement&) const;
    static bool hasOpaqueImage(const Style::BackgroundLayer&, const RenderElement&);
    static bool hasOpaqueImage(const Style::MaskLayer&, const RenderElement&);
    static bool knownToBeOpaque(const CSSImageValue&, const RenderElement&);
    static RenderSVGResourceContainer* renderSVGResource(const Style::CachedImage&, const RenderElement*);
    static LegacyRenderSVGResourceContainer* legacyRenderSVGResource(const Style::CachedImage&, const RenderElement*);
private:
    FloatSize fixedSize(const RenderElement&) const;
    struct Cache;
    static Cache& cache(const Style::Image&);
    static Cache* existingCache(const Style::Image&);
    static WebCore::GeneratedImage* cachedImageForSize(const Style::Image&, FloatSize);
    static void saveCachedImageForSize(const Style::Image&, FloatSize, WebCore::GeneratedImage&);
    static void setContainerContextForRenderer(const Style::CursorImage& descriptor, const RenderElement& renderer, const FloatSize& containerSize, float containerZoom, const WTF::URL& url);
    static FloatSize imageSize(const Style::GeneratedImage& descriptor, const RenderElement* renderer, float multiplier, ImageSizeType);
    static void computeIntrinsicDimensions(const Style::GeneratedImage& descriptor, const RenderElement* renderer, float& intrinsicWidth, float& intrinsicHeight, FloatSize& intrinsicRatio);
    static LegacyRenderSVGResourceContainer* uncheckedRenderSVGResource(const Style::CachedImage& descriptor, TreeScope& treeScope, const AtomString& fragment);
    static LegacyRenderSVGResourceContainer* uncheckedRenderSVGResource(const Style::CachedImage& descriptor, const RenderElement* renderer);
    static bool isRenderSVGResource(const Style::CachedImage& descriptor, const RenderElement* renderer);
    static bool canRender(const Style::CachedImage& descriptor, const RenderElement* renderer, float multiplier);
    static bool isLoaded(const Style::CachedImage& descriptor, const RenderElement* renderer);
    static FloatSize imageSize(const Style::CachedImage& descriptor, const RenderElement* renderer, float multiplier, ImageSizeType sizeType);
    static void computeIntrinsicDimensions(const Style::CachedImage& descriptor, const RenderElement* renderer, float& intrinsicWidth, float& intrinsicHeight, FloatSize& intrinsicRatio);
    static void setContainerContextForRenderer(const Style::CachedImage& descriptor, const RenderElement& renderer, const FloatSize& containerSize, float containerZoom, const WTF::URL& url);
    static RefPtr<WebCore::Image> image(const Style::CachedImage& descriptor, const RenderElement* renderer, const FloatSize&, const GraphicsContext&, bool);
    static bool currentFrameIsComplete(const Style::CachedImage& descriptor, const RenderElement* renderer);
    static bool knownToBeOpaque(const Style::CachedImage& descriptor, const RenderElement& renderer);
    static RefPtr<WebCore::Image> image(const Style::CrossfadeImage& descriptor, const RenderElement* renderer, const FloatSize& size, const GraphicsContext& destinationContext, bool isForFirstLine);
    static bool currentFrameIsComplete(const Style::CrossfadeImage& descriptor, const RenderElement* renderer);
    static bool knownToBeOpaque(const Style::CrossfadeImage& descriptor, const RenderElement& renderer);
    static FloatSize fixedSize(const Style::CrossfadeImage& descriptor, const RenderElement& renderer);
    static RefPtr<WebCore::Image> image(const Style::InvalidImage& descriptor, const RenderElement*, const FloatSize&, const GraphicsContext&, bool);
    static RefPtr<WebCore::Image> image(const Style::ColorImage& descriptor, const RenderElement* renderer, const FloatSize& size, const GraphicsContext&, bool);
    static bool knownToBeOpaque(const Style::ColorImage& descriptor, const RenderElement& renderer);
    static FloatSize fixedSize(const Style::ColorImage& descriptor, const RenderElement&);
    static RefPtr<WebCore::Image> image(const Style::PaintImage& descriptor, const RenderElement* renderer, const FloatSize& size, const GraphicsContext&, bool);
    static bool knownToBeOpaque(const Style::PaintImage& descriptor, const RenderElement&);
    static FloatSize fixedSize(const Style::PaintImage& descriptor, const RenderElement&);
    static RefPtr<WebCore::Image> image(const Style::NamedImage& descriptor, const RenderElement* renderer, const FloatSize& size, const GraphicsContext&, bool);
    static bool knownToBeOpaque(const Style::NamedImage& descriptor, const RenderElement&);
    static FloatSize fixedSize(const Style::NamedImage& descriptor, const RenderElement&);
    static RefPtr<WebCore::Image> image(const Style::FilterImage& descriptor, const RenderElement* renderElement, const FloatSize& size, const GraphicsContext& destinationContext, bool isForFirstLine);
    static bool knownToBeOpaque(const Style::FilterImage& descriptor, const RenderElement&);
    static FloatSize fixedSize(const Style::FilterImage& descriptor, const RenderElement& renderer);
    static RefPtr<WebCore::Image> image(const Style::GradientImage& descriptor, const RenderElement* renderer, const FloatSize& size, const GraphicsContext&, bool isForFirstLine);
    static bool knownToBeOpaque(const Style::GradientImage& descriptor, const RenderElement& renderer);
    static FloatSize fixedSize(const Style::GradientImage& descriptor, const RenderElement&);
    static bool isLoaded(const Style::Image&, const RenderElement*) { return true; }
    static bool canRender(const Style::Image&, const RenderElement*, float) { return true; }
    static bool currentFrameIsComplete(const Style::Image&, const RenderElement*) { return true; }
    static bool canRender(const Style::InvalidImage&, const RenderElement*, float) { return false; }
    static FloatSize fixedSize(const Style::InvalidImage&, const RenderElement&) { return { }; }
    static bool knownToBeOpaque(const Style::InvalidImage&, const RenderElement&) { return false; }
    static void setContainerContextForRenderer(const Style::GeneratedImage& descriptor, const RenderElement&, const FloatSize& size, float, const WTF::URL&);
    const Style::Image& m_descriptor;
};
} // namespace WebCore
