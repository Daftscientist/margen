// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "NullPaintBackend.h"
#include "ControlFactory.h"
#include "EmptyControlFactory.h"
#include "FilterEffectApplier.h"
#include "Gradient.h"
#include "GraphicsContext.h"
#include "GraphicsLayer.h"
#include "ImageBuffer.h"
#include "ImageBufferDisplayListBackend.h"
#include "PaintFont.h"
#include "PathStream.h"
#include "PreparedGlyphRun.h"
#include <wtf/ThreadSafeRefCounted.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/TextStream.h>
namespace WebCore {
namespace {
// Equivalent to ImageBuffer.cpp's DefaultSerializedImageBuffer, available to
// both adapters even when the integrated engine is built with GPU support.
class NeutralSerializedImageBuffer final : public SerializedImageBuffer {
    WTF_MAKE_TZONE_ALLOCATED_INLINE(NeutralSerializedImageBuffer);
public:
    explicit NeutralSerializedImageBuffer(ImageBuffer& buffer)
        : m_buffer(&buffer)
    { }
    RefPtr<ImageBuffer> sinkIntoImageBuffer() final { return m_buffer; }
    size_t memoryCost() const final { return m_buffer->memoryCost(); }
    std::unique_ptr<SerializedImageBuffer> clone() const final
    {
        return makeUnique<NeutralSerializedImageBuffer>(*m_buffer);
    }
private:
    RefPtr<ImageBuffer> m_buffer;
};
class RecordedGlyphRun final : public PreparedGlyphRun, public ThreadSafeRefCounted<RecordedGlyphRun> {
    WTF_MAKE_TZONE_ALLOCATED_INLINE(RecordedGlyphRun);
public:
    RecordedGlyphRun(const PaintFont& font, std::span<const GlyphBufferGlyph> glyphs, std::span<const GlyphBufferAdvance> advances, FontSmoothingMode smoothing)
        : m_font(font), m_glyphs(glyphs), m_advances(advances), m_smoothing(smoothing) { }
    void ref() const final { ThreadSafeRefCounted::ref(); }
    void deref() const final { ThreadSafeRefCounted::deref(); }
    void replay(GraphicsContext& context, const FloatPoint& anchor) const final
    {
        context.drawGlyphs(m_font, m_glyphs.span(), m_advances.span(), anchor, m_smoothing);
    }
    void dump(TextStream& stream) const final
    {
        stream.dumpProperty("font-smoothing-mode"_s, m_smoothing);
        stream.dumpProperty("length"_s, m_glyphs.size());
    }
private:
    Ref<const PaintFont> m_font;
    Vector<GlyphBufferGlyph> m_glyphs;
    Vector<GlyphBufferAdvance> m_advances;
    FontSmoothingMode m_smoothing;
};
class NullGraphicsLayer final : public GraphicsLayer {
public:
    NullGraphicsLayer(Type type, GraphicsLayerClient& client) : GraphicsLayer(type, client) { }
private:
    void setNeedsDisplay() final { }
    void setNeedsDisplayInRect(const FloatRect&, ShouldClipToLayer) final { }
};
}
std::unique_ptr<SerializedImageBuffer> serializeImageBufferWithoutCopy(ImageBuffer& buffer)
{
    return makeUnique<NeutralSerializedImageBuffer>(buffer);
}
RefPtr<ImageBuffer> NullPaintBackend::createImageBuffer(const FloatSize& size, RenderingMode, RenderingPurpose purpose, float scale, const DestinationColorSpace& colorSpace, ImageBufferFormat format, const ImageBufferCreationContext& creationContext)
{
    // Use our empty control factory rather than the process's platform-selected singleton.
    Ref factory = createControlFactory();
    auto backend = ImageBufferDisplayListBackend::create(size, scale, colorSpace, format.pixelFormat, purpose, factory);
    if (!backend)
        return nullptr;
    return ImageBuffer::create<ImageBufferDisplayListBackend>(size, creationContext, WTF::move(backend));
}
std::unique_ptr<SerializedImageBuffer> NullPaintBackend::serialize(ImageBuffer& buffer) { return serializeImageBufferWithoutCopy(buffer); }
Ref<PathImpl> NullPaintBackend::createPlatformPathImpl() { return PathStream::create(); }
Ref<PathImpl> NullPaintBackend::createPlatformPathImpl(const PathStream& stream) { return stream.copy(); }
void NullPaintBackend::fillGradient(Gradient& gradient, GraphicsContext& context, const FloatRect& rect)
{
    context.fillRect(rect, gradient, AffineTransform { });
}
std::unique_ptr<FilterEffectApplier> NullPaintBackend::createFilterEffectApplier(const FilterEffect&, FilterRenderingMode) { return nullptr; }
Ref<PreparedGlyphRun> NullPaintBackend::prepareGlyphRun(const PaintFont& font, std::span<const GlyphBufferGlyph> glyphs, std::span<const GlyphBufferAdvance> advances, FontSmoothingMode smoothing)
{
    return adoptRef(*new RecordedGlyphRun(font, glyphs, advances, smoothing));
}
Ref<GraphicsLayer> NullPaintBackend::createGraphicsLayer(GraphicsLayerType type, GraphicsLayerClient& client)
{
    return adoptRef(*new NullGraphicsLayer(type, client));
}
Ref<ControlFactory> NullPaintBackend::createControlFactory()
{
    return adoptRef(*new EmptyControlFactory());
}
// Preserve ImageBuffer's limits and GraphicsContext's platform shadow convention in both adapters.
bool NullPaintBackend::filterSizeNeedsClamping(const FloatSize& size) const
{
    return ImageBuffer::sizeNeedsClamping(size);
}

FloatSize NullPaintBackend::clampedFilterSize(const FloatSize& size) const
{
    return ImageBuffer::clampedSize(size);
}

FloatSize NullPaintBackend::filterShadowOffset(const GraphicsContext& context, const FloatSize& offset) const
{
    return context.platformShadowOffset(offset);
}

void NullPaintBackend::drawFilterImageBuffer(GraphicsContext& context, ImageBuffer& image, const FloatRect& destination) const
{
    context.drawImageBuffer(image, destination);
}

}
