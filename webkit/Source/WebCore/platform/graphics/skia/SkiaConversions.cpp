// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "SkiaConversions.h"
#include "AffineTransform.h"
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
sk_sp<SkColorSpace> skiaColorSpace(const DestinationColorSpace& value) { return value.platformColorSpace(); }
DestinationColorSpace destinationColorSpace(const SkColorSpace* value) { return DestinationColorSpace(sk_ref_sp(const_cast<SkColorSpace*>(value))); }
sk_sp<SkImage> skiaImage(const NativeImage& value) { return value.platformImage(); }
SkSurface* skiaSurface(const ImageBuffer& value) { return value.surface(); }
sk_sp<SkShader> skiaShader(const Gradient& value, float alpha, const AffineTransform& transform) { return const_cast<Gradient&>(value).shader(alpha, transform); }
sk_sp<SkData> skData(const SharedBuffer& value) { return value.createSkData(); }
}
