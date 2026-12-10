// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 D6: renderer-free image client identity and sizing/context facts. Style keeps
// descriptors, loading and selection; stylecompose's StyleImageRenderer realizes,
// filters and draws (P8). Cached resource ownership stays in resload (CSSResourceSlot).

#include <WebCore/Color.h>
#include <WebCore/FloatSize.h>
#include <WebCore/IntRect.h>
#include "StyleRenderInputs.h"
#include <wtf/ObjectIdentifier.h>
#include <wtf/RefCounted.h>
#include <wtf/WeakPtr.h>
#include <wtf/URL.h>

namespace WebCore { class CachedImageClient; }

namespace WebCore::Style {

// Same representation as RenderObject.h's WrappedImagePtr (the image's identity).
using StyleWrappedImagePtr = const void*;

// Stable across resource callbacks; neither a castable renderer pointer nor an inline
// renderer refcount.
struct StyleImageClientIdentifierType;
using StyleImageClientIdentifier = AtomicObjectIdentifier<StyleImageClientIdentifierType>;

enum class StyleImageSizeRequest : bool { Intrinsic, Used };

struct StyleSVGImageContext {
    std::optional<WebCore::FloatSize> viewportSize;
    std::optional<WebCore::FloatSize> intrinsicSize;
    WebCore::Color currentColor;
    float zoom { 1 };
};

struct StyleImageInputs {
    std::optional<StyleImageClientIdentifier> client;
    const ComputedStyle* style { nullptr };
    const ComputedStyle* firstLineStyle { nullptr };
    WebCore::Color currentColor;
    StyleImageSizeRequest sizeRequest { StyleImageSizeRequest::Intrinsic };
    std::optional<WebCore::FloatSize> intrinsicSize;
    std::optional<WebCore::FloatSize> resourceSize;
    std::optional<WebCore::FloatSize> containerSize;
    float scaleFactor { 1 };
    WTF::URL url;
    std::optional<StyleSVGImageContext> svgContext;
};

// Replaces RenderElement as the image client (RenderObject::imageChanged signature).
class StyleImageClient : public CanMakeSingleThreadWeakPtr<StyleImageClient>, public RefCounted<StyleImageClient> {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(StyleImageClient);
public:
    virtual ~StyleImageClient() = default;
    virtual StyleImageClientIdentifier identifier() const = 0;
    virtual WebCore::CachedImageClient& resourceClient() const = 0;
    virtual void imageChanged(StyleWrappedImagePtr, const WebCore::IntRect* changeRect = nullptr) = 0;
};

// Neutral, virtually destroyed per-image render-cache attachment. Its concrete
// creators live above style.
class StyleImageAttachment {
public:
    virtual ~StyleImageAttachment() = default;
};

} // namespace WebCore::Style
