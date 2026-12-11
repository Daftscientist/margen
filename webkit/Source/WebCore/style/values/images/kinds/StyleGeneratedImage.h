/*
 * Copyright (C) 2000 Lars Knoll (knoll@kde.org)
 *           (C) 2000 Antti Koivisto (koivisto@kde.org)
 *           (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2003-2021 Apple Inc. All rights reserved.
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

#include <WebCore/FloatSize.h>
#include <WebCore/FloatSizeHash.h>
#include <WebCore/StyleImage.h>
#include <wtf/HashMap.h>
#include <wtf/WeakHashCountedSet.h>

namespace WebCore {
namespace StyleCompose { class StyleImageRenderer; }

class CSSValue;
class CachedImage;
class CachedResourceLoader;
class GeneratedImage;
struct ResourceLoaderOptions;

namespace Style {

class GeneratedImage : public Image {
    friend class StyleCompose::StyleImageRenderer;
public:
    const SingleThreadWeakHashCountedSet<StyleImageClient>& clients() const LIFETIME_BOUND { return m_clients; }

protected:
    explicit GeneratedImage(Image::Type, bool fixedSize);
    virtual ~GeneratedImage();

    WrappedImagePtr data() const final { return this; }

    bool imageHasRelativeWidth() const final { return !m_fixedSize; }
    bool imageHasRelativeHeight() const final { return !m_fixedSize; }
    bool usesImageContainerSize() const final { return !m_fixedSize; }
    bool imageHasNaturalDimensions() const final { return !usesImageContainerSize(); }
    bool imageHasNaturalAspectRatio() const final { return !usesImageContainerSize(); }

    void addClient(StyleImageClient&) final;
    void removeClient(StyleImageClient&) final;
    bool hasClient(StyleImageClient&) const final;

    // Allow subclasses to react to clients being added/removed.
    virtual void didAddClient(StyleImageClient&) = 0;
    virtual void didRemoveClient(StyleImageClient&) = 0;

    bool m_fixedSize;
    SingleThreadWeakHashCountedSet<StyleImageClient> m_clients;
};

} // namespace Style
} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_STYLE_IMAGE(GeneratedImage, isGeneratedImage)
