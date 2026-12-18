// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
namespace WebCore {
class Color;
class DestinationColorSpace;
class IntSize;
struct Headroom;
// What a drawable image is made of, as a paint backend represents it: the Skia backend (pixpaint) holds an SkImage, a host or a test
// can hold plain pixels. NativeImage forwards its queries here, so the drawing vocabulary names no rasteriser.
class NativeImageBackend {
public:
    virtual ~NativeImageBackend() = default;
    // True for the backend that holds the platform image (PlatformImagePtr; for Skia, an SkImage). NativeImage::platformImage() answers
    // a null image for any other backend.
    virtual bool holdsPlatformImage() const { return false; }
    virtual IntSize size() const = 0;
    virtual bool hasAlpha() const = 0;
    virtual DestinationColorSpace colorSpace() const = 0;
    virtual std::optional<Color> singlePixelSolidColor() const = 0;
    virtual size_t sizeInBytes() const = 0;
    virtual uint64_t uniqueID() const = 0;
    virtual Headroom headroom() const = 0;
    virtual void clearSubimages() = 0;
};
}
