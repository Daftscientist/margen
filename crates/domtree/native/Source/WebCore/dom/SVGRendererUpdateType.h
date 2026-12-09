// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

namespace WebCore {

// G3 Z: the kind of renderer refresh an SVG element asks the document's update driver for. It was
// Style::SVGRendererUpdateType (style/StyleUpdate.h); a dom interface (DocumentUpdateDriver) cannot name a style type.
enum class SVGRendererUpdateType : bool {
    Default, // Routes through Style::Update -> RenderTreeUpdater::updateSVGRenderer.
    TransformAttributeOnly // LBSE in-place transform refresh, bypasses Style::Update.
};

} // namespace WebCore
