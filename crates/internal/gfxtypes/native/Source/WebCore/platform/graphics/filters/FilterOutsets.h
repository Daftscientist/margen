/*
 * Copyright (C) 2004, 2005, 2006, 2007 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005 Rob Buis <buis@kde.org>
 * Copyright (C) 2005 Eric Seidel <eric@webkit.org>
 * Copyright (C) 2009 Dirk Schulze <krit@webkit.org>
 * Copyright (C) 2010 Igalia, S.L.
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
 * Copyright (C) 2015-2022 Apple, Inc. All rights reserved.
 * Copyright (C) Research In Motion Limited 2011. All rights reserved.
 * Copyright (C) 2021-2022 Apple Inc. All rights reserved.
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

#pragma once

#include <WebCore/BoxExtents.h>
#include <WebCore/FloatSize.h>
#include <WebCore/IntSize.h>

namespace WebCore {

// How far a Gaussian blur and a drop shadow reach beyond what they are applied to. The arithmetic is the filter effects'
// (FEGaussianBlur and FEDropShadow in paintlist, which call these): the blur runs a box blur three times, so it reaches
// three half kernels out. It is here, with the value types, so that the CSS filter values (cssparse) and the filter
// operation list (FilterOperations), which report a filter's outsets, need no filter effect and no drawing code.

// The box blur kernel size for a standard deviation (already scaled to device pixels), 2 to 500 pixels per axis, or 0
// for an axis whose deviation is 0.
WEBCORE_EXPORT IntSize gaussianBlurUnscaledKernelSize(FloatSize stdDeviation);
// Three half kernels per axis.
WEBCORE_EXPORT IntSize gaussianBlurOutsetSize(FloatSize stdDeviation);
WEBCORE_EXPORT IntOutsets gaussianBlurOutsets(const FloatSize& stdDeviation);
// The blur's outsets moved by the shadow's offset, never below 0.
WEBCORE_EXPORT IntOutsets dropShadowOutsets(const FloatSize& offset, const FloatSize& stdDeviation);

} // namespace WebCore
