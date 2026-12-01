/*
 * (C) 1999-2003 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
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

#include <wtf/Forward.h>

namespace WebCore {

class CSSColorImageValue;
class CSSCrossfadeValue;
class CSSCursorImageValue;
class CSSFilterImageValue;
class CSSGradientValue;
class CSSImageSetValue;
class CSSImageValue;
class CSSLightDarkImageValue;
class CSSNamedImageValue;
class CSSPaintImageValue;
class CachedImage;
class RenderElement;
class ResourceRequester;
struct ResourceLoaderOptions;

namespace Style {

class BuilderState;
class CursorImage;
class Image;

// Style images built from CSS image values (G2 design S2). The css model only holds the values and
// their resource slots; creating style images and loading the resources is the style layer's job.
RefPtr<Image> createStyleImage(const CSSImageValue&, const BuilderState&);
RefPtr<Image> createStyleImage(const CSSImageSetValue&, const BuilderState&);
RefPtr<CursorImage> createStyleImage(const CSSCursorImageValue&, const BuilderState&);
RefPtr<Image> createStyleImage(const CSSNamedImageValue&, const BuilderState&);
RefPtr<Image> createStyleImage(const CSSCrossfadeValue&, const BuilderState&);
RefPtr<Image> createStyleImage(const CSSFilterImageValue&, const BuilderState&);
RefPtr<Image> createStyleImage(const CSSGradientValue&, const BuilderState&);
RefPtr<Image> createStyleImage(const CSSColorImageValue&, const BuilderState&);
RefPtr<Image> createStyleImage(const CSSLightDarkImageValue&, const BuilderState&);
RefPtr<Image> createStyleImage(const CSSPaintImageValue&, const BuilderState&);

// Requests the image of the value once; later calls (and copies of the value) reuse the stored slot.
WebCore::CachedImage* loadImage(CSSImageValue&, ResourceRequester&, const ResourceLoaderOptions&);
bool knownToBeOpaque(const CSSImageValue&, const RenderElement&);

} // namespace Style
} // namespace WebCore
