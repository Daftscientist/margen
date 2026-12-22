// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The values below were moved, unchanged, out of WebKit's FEColorMatrix.h, FEComponentTransfer.h, FEComposite.h,
// FEConvolveMatrix.h, FEDisplacementMap.h, FEMorphology.h and FETurbulence.h; their copyright holders are listed in those
// files.

#pragma once

#include <wtf/Vector.h>

namespace WebCore {

// The parameters of the SVG filter primitives (feColorMatrix type="...", feComposite operator="...", and so on), as the
// SVG DOM parses them from attributes and the paint layer's filter effects (FEColorMatrix, FEComposite, ...) apply them.
// They are plain values, so the SVG DOM reads and writes them without depending on the drawing vocabulary.

enum class ColorMatrixType : uint8_t {
    FECOLORMATRIX_TYPE_UNKNOWN          = 0,
    FECOLORMATRIX_TYPE_MATRIX           = 1,
    FECOLORMATRIX_TYPE_SATURATE         = 2,
    FECOLORMATRIX_TYPE_HUEROTATE        = 3,
    FECOLORMATRIX_TYPE_LUMINANCETOALPHA = 4
};

// Whether a feColorMatrix's values="..." list fits its type (FEColorMatrix::areValuesValidForType).
inline bool areColorMatrixValuesValidForType(ColorMatrixType type, const Vector<float>& values)
{
    switch (type) {
    case ColorMatrixType::FECOLORMATRIX_TYPE_MATRIX:
        return values.size() == 20;
    case ColorMatrixType::FECOLORMATRIX_TYPE_SATURATE:
    case ColorMatrixType::FECOLORMATRIX_TYPE_HUEROTATE:
        return values.size() == 1;
    case ColorMatrixType::FECOLORMATRIX_TYPE_LUMINANCETOALPHA:
        return true;
    case ColorMatrixType::FECOLORMATRIX_TYPE_UNKNOWN:
        return false;
    }

    ASSERT_NOT_REACHED();
    return false;
}

enum class ComponentTransferType : uint8_t {
    FECOMPONENTTRANSFER_TYPE_UNKNOWN  = 0,
    FECOMPONENTTRANSFER_TYPE_IDENTITY = 1,
    FECOMPONENTTRANSFER_TYPE_TABLE    = 2,
    FECOMPONENTTRANSFER_TYPE_DISCRETE = 3,
    FECOMPONENTTRANSFER_TYPE_LINEAR   = 4,
    FECOMPONENTTRANSFER_TYPE_GAMMA    = 5
};

struct ComponentTransferFunction {
    ComponentTransferType type { ComponentTransferType::FECOMPONENTTRANSFER_TYPE_UNKNOWN };

    // For linear
    float slope { 1 };
    float intercept { 0 };

    // For gamma
    float amplitude { 1 };
    float exponent { 1 };
    float offset { 0 };

    Vector<float> tableValues;

    bool operator==(const ComponentTransferFunction&) const = default;
};

enum class ComponentTransferChannel : uint8_t { Red, Green, Blue, Alpha };

enum class CompositeOperationType : uint8_t {
    FECOMPOSITE_OPERATOR_UNKNOWN    = 0,
    FECOMPOSITE_OPERATOR_OVER       = 1,
    FECOMPOSITE_OPERATOR_IN         = 2,
    FECOMPOSITE_OPERATOR_OUT        = 3,
    FECOMPOSITE_OPERATOR_ATOP       = 4,
    FECOMPOSITE_OPERATOR_XOR        = 5,
    FECOMPOSITE_OPERATOR_ARITHMETIC = 6,
    FECOMPOSITE_OPERATOR_LIGHTER    = 7
};

enum class EdgeModeType : uint8_t {
    Unknown,
    Duplicate,
    Wrap,
    None
};

enum class ChannelSelectorType : uint8_t {
    CHANNEL_UNKNOWN = 0,
    CHANNEL_R = 1,
    CHANNEL_G = 2,
    CHANNEL_B = 3,
    CHANNEL_A = 4
};

enum class MorphologyOperatorType : uint8_t {
    Unknown,
    Erode,
    Dilate
};

enum class TurbulenceType : uint8_t {
    Unknown,
    FractalNoise,
    Turbulence
};

} // namespace WebCore
