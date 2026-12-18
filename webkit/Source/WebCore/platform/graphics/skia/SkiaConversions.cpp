// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "SkiaConversions.h"
#include "AffineTransform.h"
#include "ColorSpaceSkia.h"
#include "DestinationColorSpace.h"
#include "Gradient.h"
#include "ImageBuffer.h"
#include "NativeImage.h"
#include "SharedBuffer.h"
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkColorSpace.h>
#include <skia/core/SkData.h>
#include <skia/core/SkImage.h>
#include <skia/core/SkShader.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END
namespace WebCore {
// The geometry, transform and color conversions declared in SkiaConversions.h are defined next to their types:
// ColorSkia.cpp, FloatRectSkia.cpp, IntRectSkia.cpp, FloatRoundedRectSkia.cpp and TransformationMatrixSkia.cpp.

namespace {
// A colour space that is none of the named ones (an image's own ICC profile, for example). Only this file makes custom colour spaces in a
// process that paints with Skia, so every PlatformColorSpace::Custom is one of these.
class SkiaCustomColorSpace final : public PlatformColorSpace::Custom {
public:
    explicit SkiaCustomColorSpace(sk_sp<SkColorSpace>&& colorSpace)
        : m_colorSpace(WTF::move(colorSpace))
    {
    }
    const sk_sp<SkColorSpace>& colorSpace() const { return m_colorSpace; }
    bool equals(const PlatformColorSpace::Custom& other) const final
    {
        return SkColorSpace::Equals(m_colorSpace.get(), static_cast<const SkiaCustomColorSpace&>(other).m_colorSpace.get());
    }
private:
    sk_sp<SkColorSpace> m_colorSpace;
};
}

sk_sp<SkColorSpace> skiaColorSpace(const DestinationColorSpace& value)
{
    auto platform = value.serializableColorSpace();
    switch (platform.get()) {
    case PlatformColorSpace::Name::SRGB:
        return sRGBColorSpaceSingleton();
    case PlatformColorSpace::Name::LinearSRGB:
        return linearSRGBColorSpaceSingleton();
#if ENABLE(DESTINATION_COLOR_SPACE_DISPLAY_P3)
    case PlatformColorSpace::Name::DisplayP3:
        return displayP3ColorSpaceSingleton();
    case PlatformColorSpace::Name::LinearDisplayP3:
        return displayP3ColorSpaceSingleton()->makeLinearGamma();
#endif
    case PlatformColorSpace::Name::Custom:
        return static_cast<const SkiaCustomColorSpace&>(*platform.custom()).colorSpace();
    }
    RELEASE_ASSERT_NOT_REACHED();
}

DestinationColorSpace destinationColorSpace(const SkColorSpace* value)
{
    // No colour space means sRGB to Skia. The named spaces are recognised, so they compare equal whichever way they were made.
    if (!value || value->isSRGB())
        return DestinationColorSpace::SRGB();
    if (SkColorSpace::Equals(value, linearSRGBColorSpaceSingleton().get()))
        return DestinationColorSpace::LinearSRGB();
#if ENABLE(DESTINATION_COLOR_SPACE_DISPLAY_P3)
    if (SkColorSpace::Equals(value, displayP3ColorSpaceSingleton().get()))
        return DestinationColorSpace::DisplayP3();
#endif
    return DestinationColorSpace(PlatformColorSpace(adoptRef(*new SkiaCustomColorSpace(sk_ref_sp(const_cast<SkColorSpace*>(value))))));
}
sk_sp<SkImage> skiaImage(const NativeImage& value) { return value.platformImage(); }
SkSurface* skiaSurface(const ImageBuffer& value) { return value.surface(); }
sk_sp<SkShader> skiaShader(const Gradient& value, float alpha, const AffineTransform& transform) { return const_cast<Gradient&>(value).shader(alpha, transform); }
sk_sp<SkData> skData(const SharedBuffer& value) { return value.createSkData(); }
}
