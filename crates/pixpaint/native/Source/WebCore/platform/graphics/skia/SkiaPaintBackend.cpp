// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "SkiaPaintBackend.h"
#include "SkiaGPUBridge.h"
#include "ControlFactoryAdwaita.h"
#include "DecodedFrame.h"
#include "EmptyControlFactory.h"
#include "FilterEffect.h"
#include "FilterRenderingMode.h"
#include "Font.h"
#include "FontSkia.h"
#include "Gradient.h"
#include "GraphicsContextSkia.h"
#include "ImageBuffer.h"
#include "ImageBufferDisplayListBackend.h"
#include "ImageBufferSkiaUnacceleratedBackend.h"
#include "NativeImage.h"
#include "FilterEffectApplierFactory.h"
#include "PathSkia.h"
#include "PathStream.h"
#include "PixelBufferConversion.h"
#include "PreparedGlyphRun.h"
#include "SkiaConversions.h"
#if USE(MARGEN_GPU)
#include "ImageBufferSkiaAcceleratedBackend.h"
#include "SkiaSerializedImageBuffer.h"
#endif
#include <skia/core/SkGraphics.h>
#include <wtf/MemoryPressureHandler.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/ThreadSafeRefCounted.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/TextStream.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkColorSpace.h>
#include <skia/core/SkImage.h>
#include <skia/core/SkPixmap.h>
#include <skia/core/SkShader.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END
namespace WebCore {
namespace {
class SkiaPreparedGlyphRun final : public PreparedGlyphRun, public ThreadSafeRefCounted<SkiaPreparedGlyphRun> {
    WTF_MAKE_TZONE_ALLOCATED_INLINE(SkiaPreparedGlyphRun);
public:
    SkiaPreparedGlyphRun(const Font& font, std::span<const GlyphBufferGlyph> glyphs, std::span<const GlyphBufferAdvance> advances, FontSmoothingMode smoothing)
        : m_blob(buildTextBlob(font, glyphs, advances, smoothing))
        , m_font(font)
        , m_glyphs(glyphs)
        , m_advances(advances)
        , m_smoothing(smoothing)
        , m_length(m_blob ? glyphs.size() : 0)
        , m_antialias(enableAntialiasing(font, smoothing))
        , m_vertical(font.platformData().orientation() == FontOrientation::Vertical)
    { }
    void ref() const final { ThreadSafeRefCounted::ref(); }
    void deref() const final { ThreadSafeRefCounted::deref(); }
    void replay(GraphicsContext& context, const FloatPoint& anchor) const final
    {
        if (!context.isSkiaContext()) {
            // Recorders must receive owned glyph inputs, never a Skia context cast.
            // Their normal drawGlyphs path preserves decomposition and blob mode.
            context.drawGlyphs(m_font, m_glyphs.span(), m_advances.span(), anchor, m_smoothing);
            return;
        }
        ASSERT(context.isSkiaContext());
        if (m_blob)
            static_cast<GraphicsContextSkia&>(context).drawSkiaText(m_blob, SkFloatToScalar(anchor.x()), SkFloatToScalar(anchor.y()), m_antialias, m_vertical);
    }
    void dump(TextStream& stream) const final
    {
        stream.dumpProperty("font-smoothing-mode"_s, m_smoothing);
        stream.dumpProperty("length"_s, m_length);
    }
private:
    sk_sp<SkTextBlob> m_blob;
    Ref<const Font> m_font;
    Vector<GlyphBufferGlyph> m_glyphs;
    Vector<GlyphBufferAdvance> m_advances;
    FontSmoothingMode m_smoothing;
    size_t m_length;
    bool m_antialias;
    bool m_vertical;
};
}
RefPtr<ImageBuffer> SkiaPaintBackend::createImageBuffer(const FloatSize& size, RenderingMode mode, RenderingPurpose purpose, float scale, const DestinationColorSpace& colorSpace, ImageBufferFormat format, const ImageBufferCreationContext& creationContext)
{
    switch (mode) {
    case RenderingMode::Accelerated:
#if USE(MARGEN_GPU)
        if (auto buffer = ImageBuffer::create<ImageBufferSkiaAcceleratedBackend>(size, scale, colorSpace, format, purpose, creationContext))
            return buffer;
#endif
        [[fallthrough]];
    case RenderingMode::Unaccelerated:
        return ImageBuffer::create<ImageBufferSkiaUnacceleratedBackend>(size, scale, colorSpace, format, purpose, creationContext);
    case RenderingMode::PDFDocument:
        return nullptr;
    case RenderingMode::DisplayList:
        return ImageBuffer::create<ImageBufferDisplayListBackend>(size, scale, colorSpace, format, purpose, creationContext);
    }
    ASSERT_NOT_REACHED();
    return nullptr;
}
std::unique_ptr<SerializedImageBuffer> SkiaPaintBackend::serialize(ImageBuffer& buffer)
{
#if USE(MARGEN_GPU)
    return makeUnique<SkiaSerializedImageBuffer>(buffer);
#else
    return serializeImageBufferWithoutCopy(buffer);
#endif
}
Ref<PathImpl> SkiaPaintBackend::createPlatformPathImpl() { return PathSkia::create(); }
Ref<PathImpl> SkiaPaintBackend::createPlatformPathImpl(const PathStream& stream) { return PathSkia::create(stream.segments()); }
// Was Gradient::fill in GradientSkia.cpp. The 2-argument GraphicsContext::fillRect(const FloatRect&, Gradient&), the only caller of
// Gradient::fill, is overridden by every context except GraphicsContextSkia, so the context here is a Skia one.
void SkiaPaintBackend::fillGradient(Gradient& gradient, GraphicsContext& context, const FloatRect& rect)
{
    auto paint = static_cast<GraphicsContextSkia*>(&context)->createFillPaint();
    paint.setShader(skiaShader(gradient, context.alpha(), context.fillGradientSpaceTransform()));
    context.platformContext()->drawRect(skRect(rect), paint);
}
std::unique_ptr<FilterEffectApplier> SkiaPaintBackend::createFilterEffectApplier(const FilterEffect& effect, FilterRenderingMode mode)
{
    return WebCore::createFilterEffectApplier(effect, mode);
}
Ref<PreparedGlyphRun> SkiaPaintBackend::prepareGlyphRun(const PaintFont& font, std::span<const GlyphBufferGlyph> glyphs, std::span<const GlyphBufferAdvance> advances, FontSmoothingMode smoothing)
{
    return adoptRef(*new SkiaPreparedGlyphRun(downcast<Font>(font), glyphs, advances, smoothing));
}
Ref<ControlFactory> SkiaPaintBackend::createControlFactory()
{
#if USE(THEME_ADWAITA)
    return ControlFactoryAdwaita::create();
#else
    return adoptRef(*new EmptyControlFactory());
#endif
}
// Was convertImagePixelsSkia in PixelBufferConversion.cpp, unchanged: the paint vocabulary's convertImagePixels() asks the backend first,
// so the portable conversion links no Skia.
bool SkiaPaintBackend::convertImagePixels(const ConstPixelBufferConversionView& source, const PixelBufferConversionView& destination, const IntSize& destinationSize)
{
    auto toSkiaColorType = [](const PixelFormat& pixelFormat) -> std::optional<SkColorType> {
        switch (pixelFormat) {
        case PixelFormat::RGBA8:
            return SkColorType::kRGBA_8888_SkColorType;
        case PixelFormat::BGRA8:
            return SkColorType::kBGRA_8888_SkColorType;
        default:
            break;
        }
        return std::nullopt;
    };
    auto toSkiaAlphaType = [](const AlphaPremultiplication& alphaFormat) {
        switch (alphaFormat) {
        case AlphaPremultiplication::Premultiplied:
            return SkAlphaType::kPremul_SkAlphaType;
        case AlphaPremultiplication::Unpremultiplied:
            return SkAlphaType::kUnpremul_SkAlphaType;
        }
        ASSERT_NOT_REACHED();
        return SkAlphaType::kUnknown_SkAlphaType;
    };
    auto sourceSkiaColorType = toSkiaColorType(source.format.pixelFormat);
    if (!sourceSkiaColorType)
        return false;
    SkImageInfo sourceImageInfo = SkImageInfo::Make(
        destinationSize.width(),
        destinationSize.height(),
        *sourceSkiaColorType,
        toSkiaAlphaType(source.format.alphaFormat),
        skiaColorSpace(source.format.colorSpace)
    );
    auto destinationSkiaColorType = toSkiaColorType(destination.format.pixelFormat);
    if (!destinationSkiaColorType)
        return false;
    // Utilize SkPixmap which is a raw bytes wrapper capable of performing conversions.
    SkPixmap sourcePixmap(sourceImageInfo, source.rows.data(), source.bytesPerRow);
    SkImageInfo destinationImageInfo = SkImageInfo::Make(
        destinationSize.width(),
        destinationSize.height(),
        *destinationSkiaColorType,
        toSkiaAlphaType(destination.format.alphaFormat),
        skiaColorSpace(destination.format.colorSpace)
    );
    // Read pixels from source to destination and convert pixels if necessary.
    sourcePixmap.readPixels(destinationImageInfo, destination.rows.data(), destination.bytesPerRow);
    return true;
}
RefPtr<NativeImage> SkiaPaintBackend::createNativeImage(DecodedFrame&& frame, std::optional<GainMap>&& gainMap)
{
    // Zero-copy: the SkImage reads the decoder's pixel storage in place and holds a reference to it, which the release callback
    // drops when Skia is done with the pixels. The pixels are sRGB, as the decoders produce them.
    auto info = SkImageInfo::MakeN32(frame.size.width(), frame.size.height(), frame.premultiplied ? kPremul_SkAlphaType : kUnpremul_SkAlphaType, SkColorSpace::MakeSRGB());
    Ref<DataSegment> pixels = WTF::move(frame.pixels);
    SkPixmap pixmap(info, pixels->span().data(), info.minRowBytes64());
    auto* storage = &pixels.leakRef();
    auto image = SkImages::RasterFromPixmap(pixmap, [](const void*, void* context) {
        static_cast<DataSegment*>(context)->deref();
    }, storage);
    if (!image) {
        // Skia rejected the pixmap without taking ownership, so the release callback will never run.
        storage->deref();
        return nullptr;
    }
    return NativeImage::create(WTF::move(image), WTF::move(gainMap));
}
static std::unique_ptr<SkiaGPUBridge>& installedGPUBridge()
{
    static NeverDestroyed<std::unique_ptr<SkiaGPUBridge>> bridge;
    return bridge.get();
}
void installSkiaGPUBridge(std::unique_ptr<SkiaGPUBridge>&& bridge)
{
    RELEASE_ASSERT(bridge);
    auto& installed = installedGPUBridge();
    if (installed) {
        RELEASE_ASSERT(installed.get() == bridge.get());
        bridge.release();
        return;
    }
    installed = WTF::move(bridge);
}
SkiaGPUBridge* skiaGPUBridge() { return installedGPUBridge().get(); }
void SkiaPaintBackend::releaseMemory(WTF::Critical)
{
    // Moved from page/skia/MemoryReleaseSkia.cpp (platformReleaseMemory), so the page runtime does not reach Skia.
    SkGraphics::PurgeAllCaches();
}
// The backend installSkiaPaintBackend() installed, once it has.
static PaintBackend* installedSkiaBackend;

void installSkiaPaintBackend()
{
    // Function-local initialization is shared by the static and explicit startup paths.
    static PaintBackend* installed = [] {
        std::unique_ptr<PaintBackend> backend(new SkiaPaintBackend);
        auto* pointer = backend.get();
        installPaintBackend(WTF::move(backend));
        installedSkiaBackend = pointer;
        installSkiaGlyphPaths();
        return pointer;
    }();
    RELEASE_ASSERT(&paintBackend() == installed);
}

bool isSkiaPaintBackendInstalled()
{
    return installedSkiaBackend && hasPaintBackend() && &paintBackend() == installedSkiaBackend;
}
namespace {
const bool didInstallSkiaPaintBackend = [] { installSkiaPaintBackend(); return true; }();
}
}
