/*
 * Copyright (C) 2022 Apple Inc. All rights reserved.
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
#include "StylePaintImage.h"

#include "CSSPaintImageValue.h"
#include "CSSVariableData.h"
#include "DeprecatedCSSOMValue.h"
#include "RenderElement.h"
#include "RenderObjectInlines.h"
#include <wtf/PointerComparison.h>

namespace WebCore {
namespace Style {

PaintImage::PaintImage(CustomIdent&& name, Ref<CSSVariableData>&& arguments)
    : GeneratedImage { Type::PaintImage, PaintImage::isFixedSize }
    , m_name { WTF::move(name) }
    , m_arguments { WTF::move(arguments) }
{
}

PaintImage::~PaintImage() = default;

bool PaintImage::operator==(const Image& other) const
{
    // FIXME: Should probably also compare arguments?
    auto* otherPaintImage = dynamicDowncast<PaintImage>(other);
    return otherPaintImage && otherPaintImage->m_name == m_name;
}

Ref<CSSValue> PaintImage::computedStyleValue(const Style::ComputedStyle& style) const
{
    return CSSPaintImageValue::create(toCSS(m_name, style), m_arguments);
}

Ref<DeprecatedCSSOMValue> PaintImage::computedStyleDeprecatedCSSOMValue(CSSValuePool&, const Style::ComputedStyle& style, CSSStyleDeclaration& owner) const
{
    return computedStyleValue(style)->createDeprecatedCSSOMWrapper(owner);
}

bool PaintImage::isPending() const
{
    return false;
}

void PaintImage::load(CachedResourceLoader&, const ResourceLoaderOptions&)
{
}

RefPtr<WebCore::Image> PaintImage::image(const RenderElement* renderer, const FloatSize& size, const GraphicsContext&, bool) const
{
    if (!renderer)
        return &WebCore::Image::nullImage();

    if (size.isEmpty())
        return nullptr;

    // paint() needs a paint worklet, and worklets went with JavaScript (PROJECT.md 4.2): nothing is drawn.
    return nullptr;
}

bool PaintImage::knownToBeOpaque(const RenderElement&) const
{
    return false;
}

FloatSize PaintImage::fixedSize(const RenderElement&) const
{
    return { };
}

} // namespace Style
} // namespace WebCore
