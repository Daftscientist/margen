// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

namespace WebCore {

// Installs the image layer as resload's CachedImageContentProvider: a CachedImage's bytes become an Image (a BitmapImage,
// or an SVGImage through Image::setSVGImageCreator), and the null and broken images are this layer's. The page runtime
// calls it once, next to Image::setSVGImageCreator; a program that draws images without the page runtime calls it itself.
WEBCORE_EXPORT void installDrawableImageContent();

} // namespace WebCore
