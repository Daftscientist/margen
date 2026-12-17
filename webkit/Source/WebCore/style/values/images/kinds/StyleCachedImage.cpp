/*
 * Copyright (C) 2000 Lars Knoll (knoll@kde.org)
 *           (C) 2000 Antti Koivisto (koivisto@kde.org)
 *           (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2003-2023 Apple Inc. All rights reserved.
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
#include "StyleCachedImage.h"

#include "CSSImageValue.h"
#include "CachedImage.h"
#include "CachedImageClient.h"
#include "CachedResourceSlot.h"
#include "ContainerNodeInlines.h"
#include "DeprecatedCSSOMPrimitiveValue.h"
#include "StyleImageCreation.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {
namespace Style {

WTF_MAKE_TZONE_ALLOCATED_IMPL(CachedImage);

Ref<CachedImage> CachedImage::create(URL&& url, Ref<CSSImageValue>&& cssValue, float scaleFactor)
{
    return adoptRef(*new CachedImage(WTF::move(url), WTF::move(cssValue), scaleFactor));
}

Ref<CachedImage> CachedImage::create(const URL& url, const Ref<CSSImageValue>& cssValue, float scaleFactor)
{
    return CachedImage::create(URL { url }, cssValue.copyRef(), scaleFactor);
}

Ref<CachedImage> CachedImage::create(WebCore::CachedImage& cachedImage, float scaleFactor)
{
    return CachedImage::create(URL { .resolved = cachedImage.url(), .modifiers = { } }, CSSImageValue::create(cachedImage), scaleFactor);
}

Ref<CachedImage> CachedImage::copyOverridingScaleFactor(CachedImage& other, float scaleFactor)
{
    if (other.m_scaleFactor == scaleFactor)
        return other;
    return CachedImage::create(other.m_url, other.m_cssValue, scaleFactor);
}

CachedImage::CachedImage(URL&& url, Ref<CSSImageValue>&& cssValue, float scaleFactor)
    : Image { Type::CachedImage }
    , m_url { WTF::move(url) }
    , m_cssValue { WTF::move(cssValue) }
    , m_scaleFactor { scaleFactor }
{
    if (RefPtr resourceSlot = m_cssValue->resourceSlot())
        m_cachedImage = WebCore::cachedImage(*resourceSlot);
    if (m_cachedImage)
        m_isPending = false;
}

CachedImage::~CachedImage() = default;

bool CachedImage::operator==(const Image& other) const
{
    auto* otherCachedImage = dynamicDowncast<CachedImage>(other);
    return otherCachedImage && equals(*otherCachedImage);
}

bool CachedImage::equals(const CachedImage& other) const
{
    if (&other == this)
        return true;
    if (m_scaleFactor != other.m_scaleFactor)
        return false;
    if (m_cssValue.ptr() == other.m_cssValue.ptr() || m_cssValue->equals(other.m_cssValue.get()))
        return true;
    if (m_cachedImage && m_cachedImage == other.m_cachedImage)
        return true;
    return false;
}

URL CachedImage::url() const
{
    return m_url;
}

void CachedImage::load(ResourceRequester& loader, const ResourceLoaderOptions& options)
{
    ASSERT(m_isPending);
    m_isPending = false;
    m_cachedImage = Style::loadImage(m_cssValue.get(), loader, options);
}

WebCore::CachedImage* CachedImage::cachedImage() const
{
    return m_cachedImage.get();
}

Ref<CSSValue> CachedImage::computedStyleValue(const Style::ComputedStyle& style) const
{
    return m_cssValue->copyForComputedStyle(toCSS(m_url, style));
}

Ref<DeprecatedCSSOMValue> CachedImage::computedStyleDeprecatedCSSOMValue(CSSValuePool& pool, const Style::ComputedStyle& style, CSSStyleDeclaration& owner) const
{
    // We expose CachedImage as just the URI primitive values in the DeprecatedCSSOM to maintain existing behavior.
    return createDeprecatedCSSOMValue(pool, style, owner, m_url);
}

bool CachedImage::isPending() const
{
    return m_isPending;
}

bool CachedImage::errorOccurred() const
{
    if (!m_cachedImage)
        return false;
    return m_cachedImage->errorOccurred();
}

void CachedImage::intrinsicDimensions(float& width, float& height, FloatSize& ratio) const
{
    if (m_cachedImage)
        protect(m_cachedImage)->computeIntrinsicDimensions(width, height, ratio);
}

bool CachedImage::imageHasRelativeWidth() const
{
    if (!m_cachedImage)
        return false;
    return protect(m_cachedImage)->imageHasRelativeWidth();
}

bool CachedImage::imageHasRelativeHeight() const
{
    if (!m_cachedImage)
        return false;
    return protect(m_cachedImage)->imageHasRelativeHeight();
}

bool CachedImage::imageHasNaturalAspectRatio() const
{
    if (!m_cachedImage)
        return false;
    return m_cachedImage->imageHasNaturalAspectRatio();
}

bool CachedImage::usesImageContainerSize() const
{
    if (!m_cachedImage)
        return false;
    return protect(m_cachedImage)->usesImageContainerSize();
}

void CachedImage::addClient(StyleImageClient& renderer)
{
    ASSERT(!m_isPending);
    if (!m_cachedImage)
        return;
    protect(m_cachedImage)->addClient(protect(renderer.resourceClient()));
}

void CachedImage::removeClient(StyleImageClient& renderer)
{
    ASSERT(!m_isPending);
    if (!m_cachedImage)
        return;
    protect(m_cachedImage)->removeClient(protect(renderer.resourceClient()));
}

bool CachedImage::hasClient(StyleImageClient& renderer) const
{
    ASSERT(!m_isPending);
    if (!m_cachedImage)
        return false;
    return m_cachedImage->hasClient(renderer.resourceClient());
}

bool CachedImage::hasImage() const
{
    if (!m_cachedImage)
        return false;
    return m_cachedImage->hasImage();
}

float CachedImage::imageScaleFactor() const
{
    return m_scaleFactor;
}

bool CachedImage::usesDataProtocol() const
{
    return m_url.resolved.protocolIsData();
}

} // namespace Style
} // namespace WebCore
