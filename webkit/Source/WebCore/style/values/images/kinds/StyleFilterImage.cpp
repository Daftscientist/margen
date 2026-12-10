/*
 * Copyright (C) 2022-2023 Apple Inc. All rights reserved.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDER "AS IS" AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY,
 * OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF
 * THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include "config.h"
#include "StyleFilterImage.h"

#include "CSSFilterImageValue.h"
#include "CSSValuePool.h"
#include "CachedImage.h"
#include "ResourceRequester.h"
#include "DeprecatedCSSOMValue.h"
#include "StyleFilter.h"
#include <wtf/PointerComparison.h>

namespace WebCore {
namespace Style {

FilterImage::FilterImage(RefPtr<Image>&& image, Filter&& filter)
    : GeneratedImage { Type::FilterImage, FilterImage::isFixedSize }
    , m_image { WTF::move(image) }
    , m_filter { WTF::move(filter) }
    , m_inputImageIsReady { false }
{
}

FilterImage::~FilterImage()
{
    if (RefPtr cachedImage = m_cachedImage)
        cachedImage->removeClient(*this);
}

bool FilterImage::operator==(const Image& other) const
{
    auto* otherFilterImage = dynamicDowncast<FilterImage>(other);
    return otherFilterImage && equals(*otherFilterImage);
}

bool FilterImage::equals(const FilterImage& other) const
{
    return equalInputImages(other) && m_filter == other.m_filter;
}

bool FilterImage::equalInputImages(const FilterImage& other) const
{
    return arePointingToEqualData(m_image, other.m_image);
}

Ref<CSSValue> FilterImage::computedStyleValue(const Style::ComputedStyle& style) const
{
    RefPtr image = m_image;
    return CSSFilterImageValue::create(
        image ? image->computedStyleValue(style) : upcast<CSSValue>(CSSKeywordValue::create(CSSValueNone)),
        toCSS(m_filter, style)
    );
}

Ref<DeprecatedCSSOMValue> FilterImage::computedStyleDeprecatedCSSOMValue(CSSValuePool&, const Style::ComputedStyle& style, CSSStyleDeclaration& owner) const
{
    return computedStyleValue(style)->createDeprecatedCSSOMWrapper(owner);
}

bool FilterImage::isPending() const
{
    RefPtr image = m_image;
    return image && image->isPending();
}

void FilterImage::load(ResourceRequester& cachedResourceLoader, const ResourceLoaderOptions& options)
{
    RefPtr oldCachedImage = m_cachedImage;

    if (RefPtr image = m_image) {
        image->load(cachedResourceLoader, options);
        m_cachedImage = image->cachedImage();
    } else
        m_cachedImage = nullptr;

    if (m_cachedImage != oldCachedImage) {
        if (oldCachedImage)
            oldCachedImage->removeClient(*this);
        if (RefPtr cachedImage = m_cachedImage)
            cachedImage->addClient(*this);
    }

    for (auto& value : m_filter) {
        WTF::switchOn(value,
            [&](FilterReference& filterReference) {
                filterReference.loadExternalDocumentIfNeeded(cachedResourceLoader, options);
            },
            []<CSSValueID C, typename T>(FunctionNotation<C, T>&) { }
        );
    }

    m_inputImageIsReady = true;
}

void FilterImage::imageChanged(WebCore::CachedImage*, const IntRect*)
{
    if (!m_inputImageIsReady)
        return;

    for (auto entry : clients()) {
        auto& client = entry.key;
        client->imageChanged(static_cast<WrappedImagePtr>(this));
    }
}

} // namespace Style
} // namespace WebCore
