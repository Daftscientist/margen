// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "SkiaConversions.h"
#include "AffineTransform.h"
#include "Color.h"
#include "DestinationColorSpace.h"
#include "FloatRect.h"
#include "FloatRoundedRect.h"
#include "Gradient.h"
#include "ImageBuffer.h"
#include "IntRect.h"
#include "NativeImage.h"
#include "SharedBuffer.h"
#include "TransformationMatrix.h"
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkColorSpace.h>
#include <skia/core/SkData.h>
#include <skia/core/SkImage.h>
#include <skia/core/SkShader.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END
namespace WebCore {
SkRect skRect(const FloatRect& value) { return value; }
FloatRect floatRect(const SkRect& value) { return value; }
SkIRect skIRect(const IntRect& value) { return value; }
IntRect intRect(const SkIRect& value) { return value; }
SkRRect skRRect(const FloatRoundedRect& value) { return value; }
FloatRoundedRect floatRoundedRect(const SkRRect& value) { return value; }
SkMatrix skMatrix(const AffineTransform& value) { return value; }
AffineTransform affineTransform(const SkMatrix& value) { return value; }
SkM44 skM44(const TransformationMatrix& value) { return value; }
TransformationMatrix transformationMatrix(const SkM44& value) { return value; }
SkColor skColor(const Color& value) { return value; }
SkColor4f skColor4f(const Color& value) { return value; }
Color colorFromSkColor(SkColor value) { return Color(value); }
Color colorFromSkColor4f(const SkColor4f& value) { return Color(value); }
sk_sp<SkColorSpace> skiaColorSpace(const DestinationColorSpace& value) { return value.platformColorSpace(); }
DestinationColorSpace destinationColorSpace(const SkColorSpace* value) { return DestinationColorSpace(sk_ref_sp(const_cast<SkColorSpace*>(value))); }
sk_sp<SkImage> skiaImage(const NativeImage& value) { return value.platformImage(); }
SkSurface* skiaSurface(const ImageBuffer& value) { return value.surface(); }
sk_sp<SkShader> skiaShader(const Gradient& value, float alpha, const AffineTransform& transform) { return const_cast<Gradient&>(value).shader(alpha, transform); }
sk_sp<SkData> skData(const SharedBuffer& value) { return value.createSkData(); }
}
