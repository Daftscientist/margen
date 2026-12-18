// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include <WebCore/PlatformExportMacros.h>
#include <wtf/Compiler.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkColor.h>
#include <skia/core/SkM44.h>
#include <skia/core/SkMatrix.h>
#include <skia/core/SkRRect.h>
#include <skia/core/SkRefCnt.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END
class SkColorSpace;
class SkData;
class SkImage;
class SkShader;
class SkSurface;
namespace WebCore {
class AffineTransform;
class Color;
class DestinationColorSpace;
class FloatRect;
class FloatRoundedRect;
class Gradient;
class ImageBuffer;
class IntRect;
class NativeImage;
class SharedBuffer;
class TransformationMatrix;
WEBCORE_EXPORT SkRect skRect(const FloatRect&);
WEBCORE_EXPORT FloatRect floatRect(const SkRect&);
WEBCORE_EXPORT SkIRect skIRect(const IntRect&);
WEBCORE_EXPORT IntRect intRect(const SkIRect&);
WEBCORE_EXPORT SkRRect skRRect(const FloatRoundedRect&);
WEBCORE_EXPORT FloatRoundedRect floatRoundedRect(const SkRRect&);
WEBCORE_EXPORT SkMatrix skMatrix(const AffineTransform&);
WEBCORE_EXPORT AffineTransform affineTransform(const SkMatrix&);
WEBCORE_EXPORT SkM44 skM44(const TransformationMatrix&);
WEBCORE_EXPORT TransformationMatrix transformationMatrix(const SkM44&);
WEBCORE_EXPORT SkColor skColor(const Color&);
WEBCORE_EXPORT SkColor4f skColor4f(const Color&);
WEBCORE_EXPORT Color colorFromSkColor(SkColor);
WEBCORE_EXPORT Color colorFromSkColor4f(const SkColor4f&);
WEBCORE_EXPORT sk_sp<SkColorSpace> skiaColorSpace(const DestinationColorSpace&);
WEBCORE_EXPORT DestinationColorSpace destinationColorSpace(const SkColorSpace*);
WEBCORE_EXPORT sk_sp<SkImage> skiaImage(const NativeImage&);
WEBCORE_EXPORT SkSurface* skiaSurface(const ImageBuffer&);
WEBCORE_EXPORT sk_sp<SkShader> skiaShader(const Gradient&, float globalAlpha, const AffineTransform&);
WEBCORE_EXPORT sk_sp<SkData> skData(const SharedBuffer&);
}
