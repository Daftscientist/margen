// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// Descriptor-side image identity, subscriptions and opaque attachment lifetime.
// Keep these separate from style realization inputs: CSS model values retain
// image descriptors without including style session or renderer facts.
#include <WebCore/IntRect.h>
#include <wtf/ObjectIdentifier.h>
#include <wtf/RefCounted.h>
#include <wtf/WeakPtr.h>

namespace WebCore { class CachedImageClient; }

namespace WebCore::Style {

// Same representation as RenderObject.h's WrappedImagePtr (the image's identity).
using StyleWrappedImagePtr = const void*;

// Stable across resource callbacks; neither a castable renderer pointer nor an inline
// renderer refcount.
struct StyleImageClientIdentifierType;
using StyleImageClientIdentifier = AtomicObjectIdentifier<StyleImageClientIdentifierType>;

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
