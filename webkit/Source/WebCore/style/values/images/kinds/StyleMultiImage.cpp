/*
 * Copyright (C) 2003-2021 Apple Inc. All rights reserved.
 * Copyright (C) 2020 Noam Rosenthal (noam@webkit.org)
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
 *
 */

#include "config.h"
#include "StyleMultiImage.h"

#include "CSSCrossfadeValue.h"
#include "CSSFilterImageValue.h"
#include "CSSGradientValue.h"
#include "CSSImageSetValue.h"
#include "CSSImageValue.h"
#include "CSSNamedImageValue.h"
#include "CSSPaintImageValue.h"
#include "CSSVariableData.h"
#include "CachedImage.h"
#include "Document.h"
#include <wtf/PointerComparison.h>
#include "ResourceRequester.h"
#include "StyleCachedImage.h"
#include "StyleCrossfadeImage.h"
#include "StyleFilterImage.h"
#include "StyleGradientImage.h"
#include "StyleNamedImage.h"
#include "StylePaintImage.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {
namespace Style {

WTF_MAKE_TZONE_ALLOCATED_IMPL(MultiImage);

MultiImage::MultiImage(Type type)
    : Image { type }
{
}

MultiImage::~MultiImage() = default;

bool MultiImage::equals(const MultiImage& other) const
{
    return !m_isPending && !other.m_isPending && arePointingToEqualData(m_selectedImage, other.m_selectedImage);
}

void MultiImage::load(ResourceRequester& loader, const ResourceLoaderOptions& options)
{
    ASSERT(m_isPending);
    ASSERT(loader.document());

    m_isPending = false;

    auto bestFitImage = selectBestFitImage(protect(*loader.document()));

    ASSERT(is<CachedImage>(bestFitImage.image) || is<GeneratedImage>(bestFitImage.image));

    if (is<GeneratedImage>(bestFitImage.image)) {
        m_selectedImage = bestFitImage.image;
        protect(m_selectedImage)->load(loader, options);
        return;
    }

    if (RefPtr styleCachedImage = dynamicDowncast<CachedImage>(bestFitImage.image)) {
        if (styleCachedImage->imageScaleFactor() == bestFitImage.scaleFactor.value)
            m_selectedImage = WTF::move(styleCachedImage);
        else
            m_selectedImage = CachedImage::copyOverridingScaleFactor(*styleCachedImage, bestFitImage.scaleFactor.value);

        if (protect(m_selectedImage)->isPending())
            protect(m_selectedImage)->load(loader, options);
        return;
    }
}

WebCore::CachedImage* MultiImage::cachedImage() const
{
    if (!m_selectedImage)
        return nullptr;
    return protect(m_selectedImage)->cachedImage();
}

WrappedImagePtr MultiImage::data() const
{
    if (!m_selectedImage)
        return nullptr;
    return protect(m_selectedImage)->data();
}

bool MultiImage::errorOccurred() const
{
    return m_selectedImage && protect(m_selectedImage)->errorOccurred();
}

void MultiImage::intrinsicDimensions(float& width, float& height, FloatSize& ratio) const
{
    if (m_selectedImage)
        protect(m_selectedImage)->intrinsicDimensions(width, height, ratio);
}

bool MultiImage::imageHasRelativeWidth() const
{
    return m_selectedImage && protect(m_selectedImage)->imageHasRelativeWidth();
}

bool MultiImage::imageHasRelativeHeight() const
{
    return m_selectedImage && protect(m_selectedImage)->imageHasRelativeHeight();
}

bool MultiImage::usesImageContainerSize() const
{
    return m_selectedImage && protect(m_selectedImage)->usesImageContainerSize();
}

void MultiImage::addClient(StyleImageClient& renderer)
{
    if (!m_selectedImage)
        return;
    protect(m_selectedImage)->addClient(renderer);
}

void MultiImage::removeClient(StyleImageClient& renderer)
{
    if (!m_selectedImage)
        return;
    protect(m_selectedImage)->removeClient(renderer);
}

bool MultiImage::hasClient(StyleImageClient& renderer) const
{
    if (!m_selectedImage)
        return false;
    return protect(m_selectedImage)->hasClient(renderer);
}

float MultiImage::imageScaleFactor() const
{
    if (!m_selectedImage)
        return 1;
    return protect(m_selectedImage)->imageScaleFactor();
}

} // namespace Style
} // namespace WebCore
