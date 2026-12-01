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
class NativeImageBackend {
public:
    virtual ~NativeImageBackend() = default;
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
