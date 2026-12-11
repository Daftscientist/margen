/*
 * Copyright (C) 2000 Lars Knoll (knoll@kde.org)
 *           (C) 2000 Antti Koivisto (koivisto@kde.org)
 *           (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2003-2025 Apple Inc. All rights reserved.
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

#pragma once

#include "CachedImage.h"
#include "CachedResourceHandle.h"
#include "StyleImage.h"
#include <wtf/TZoneMalloc.h>

namespace WebCore {
namespace StyleCompose { class StyleImageRenderer; }

class CSSValue;
class CSSImageValue;
class CachedImage;
class Document;
class TreeScope;

namespace Style {

class CachedImage final : public Image {
    friend class StyleCompose::StyleImageRenderer;
    WTF_MAKE_TZONE_ALLOCATED(CachedImage);
public:
    static Ref<CachedImage> create(URL&&, Ref<CSSImageValue>&&, float scaleFactor = 1);
    static Ref<CachedImage> create(const URL&, const Ref<CSSImageValue>&, float scaleFactor = 1);
    static Ref<CachedImage> create(WebCore::CachedImage&, float scaleFactor = 1);
    static Ref<CachedImage> copyOverridingScaleFactor(CachedImage&, float scaleFactor);
    virtual ~CachedImage();

    bool operator==(const Image&) const final;
    bool equals(const CachedImage&) const;

    WebCore::CachedImage* NODELETE cachedImage() const final;

    WrappedImagePtr data() const final { return m_cachedImage.get(); }

    Ref<CSSValue> computedStyleValue(const Style::ComputedStyle&) const final;
    Ref<DeprecatedCSSOMValue> computedStyleDeprecatedCSSOMValue(CSSValuePool&, const Style::ComputedStyle&, CSSStyleDeclaration&) const final;

    bool isPending() const final;
    void load(ResourceRequester&, const ResourceLoaderOptions&) final;
    bool errorOccurred() const final;
    void intrinsicDimensions(float&, float&, FloatSize&) const final;
    bool imageHasRelativeWidth() const final;
    bool imageHasRelativeHeight() const final;
    bool imageHasNaturalAspectRatio() const final;
    bool usesImageContainerSize() const final;
    void addClient(StyleImageClient&) final;
    void removeClient(StyleImageClient&) final;
    bool hasClient(StyleImageClient&) const final;
    bool hasImage() const final;
    float imageScaleFactor() const final;
    bool usesDataProtocol() const final;

    URL url() const final;

private:
    CachedImage(URL&&, Ref<CSSImageValue>&&, float);

    URL m_url;
    const Ref<CSSImageValue> m_cssValue;
    bool m_isPending { true };
    mutable float m_scaleFactor { 1 };
    mutable CachedResourceHandle<WebCore::CachedImage> m_cachedImage;
};

} // namespace Style
} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_STYLE_IMAGE(CachedImage, isCachedImage)
