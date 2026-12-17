/*
 * Copyright (C) 2004, 2005, 2008 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005, 2006, 2007 Rob Buis <buis@kde.org>
 * Copyright (C) 2010 Dirk Schulze <krit@webkit.org>
 * Copyright (C) 2022-2023 Apple Inc. All rights reserved.
 * Copyright (C) 2015 Google Inc. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

// Moved out of svg/SVGPreserveAspectRatioValue.{h,cpp} (Margen, G6 S16): the geometry of preserveAspectRatio is a plain graphics
// value, so the filter graph (FEImage) and other paint code can use it without depending on svg/. SVGPreserveAspectRatioValue
// derives from it and adds the attribute parsing, serialization and DOM setters.

#pragma once

#include <cstdint>
#include <wtf/Compiler.h>

namespace WebCore {

class AffineTransform;
class FloatRect;

class PreserveAspectRatio {
public:
    // The names follow the constants of the SVG DOM interface SVGPreserveAspectRatio, so that svg/ code and the generated bindings
    // keep using them unchanged through SVGPreserveAspectRatioValue.
    enum SVGPreserveAspectRatioType : uint8_t {
        SVG_PRESERVEASPECTRATIO_UNKNOWN = 0,
        SVG_PRESERVEASPECTRATIO_NONE = 1,
        SVG_PRESERVEASPECTRATIO_XMINYMIN = 2,
        SVG_PRESERVEASPECTRATIO_XMIDYMIN = 3,
        SVG_PRESERVEASPECTRATIO_XMAXYMIN = 4,
        SVG_PRESERVEASPECTRATIO_XMINYMID = 5,
        SVG_PRESERVEASPECTRATIO_XMIDYMID = 6,
        SVG_PRESERVEASPECTRATIO_XMAXYMID = 7,
        SVG_PRESERVEASPECTRATIO_XMINYMAX = 8,
        SVG_PRESERVEASPECTRATIO_XMIDYMAX = 9,
        SVG_PRESERVEASPECTRATIO_XMAXYMAX = 10
    };

    enum SVGMeetOrSliceType : uint8_t {
        SVG_MEETORSLICE_UNKNOWN = 0,
        SVG_MEETORSLICE_MEET = 1,
        SVG_MEETORSLICE_SLICE = 2
    };

    PreserveAspectRatio() = default;
    PreserveAspectRatio(SVGPreserveAspectRatioType align, SVGMeetOrSliceType meetOrSlice)
        : m_align(align)
        , m_meetOrSlice(meetOrSlice)
    {
    }

    bool operator==(const PreserveAspectRatio&) const = default;

    unsigned short align() const { return m_align; }
    unsigned short meetOrSlice() const { return m_meetOrSlice; }

    // Fits srcRect into destRect: with "meet" destRect shrinks to the source's aspect ratio, with "slice" srcRect is cropped to the
    // destination's. Both are aligned as the align value says. Does nothing for "none".
    void NODELETE transformRect(FloatRect& destRect, FloatRect& srcRect) const;

    // The transform from the logical (viewBox) rectangle to a physical size, as the SVG viewBox rules define it.
    AffineTransform getCTM(float logicalX, float logicalY, float logicalWidth, float logicalHeight, float physicalWidth, float physicalHeight) const;

protected:
    SVGPreserveAspectRatioType m_align { SVG_PRESERVEASPECTRATIO_XMIDYMID };
    SVGMeetOrSliceType m_meetOrSlice { SVG_MEETORSLICE_MEET };
};

} // namespace WebCore
