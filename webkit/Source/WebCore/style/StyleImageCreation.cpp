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

#include "config.h"
#include "StyleImageCreation.h"

#include "CSSColorImageValue.h"
#include "CSSCrossfadeValue.h"
#include "CSSCursorImageValue.h"
#include "CSSFilterImageValue.h"
#include "CSSGradientInlines.h"
#include "CSSGradientValue.h"
#include "CSSImageSetOptionValue.h"
#include "CSSImageSetValue.h"
#include "CSSImageValue.h"
#include "CSSKeywordValue.h"
#include "CSSLightDarkImageValue.h"
#include "CSSNamedImageValue.h"
#include "CSSPaintImageValue.h"
#include "CSSVariableData.h"
#include "CachedImage.h"
#include "CachedResourceRequest.h"
#include "CachedResourceRequestInitiatorTypes.h"
#include "CachedResourceSlot.h"
#include "Document.h"
#include "RenderElement.h"
#include "ResourceRequest.h"
#include "ResourceRequester.h"
#include "StyleBuilderState.h"
#include "StyleCachedImage.h"
#include "StyleColor.h"
#include "StyleColorImage.h"
#include "StyleCrossfadeImage.h"
#include "StyleCursorImage.h"
#include "StyleFilterImage.h"
#include "StyleGradient.h"
#include "StyleGradientImage.h"
#include "StyleImageSet.h"
#include "StyleNamedImage.h"
#include "StylePaintImage.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StyleString.h"
#include "StyleURL.h"
#include <numeric>
#include <wtf/RefCounted.h>

namespace WebCore {
namespace Style {

namespace {

// A style image kept in a CSS value's opaque style-image cache (CSSNamedImageValue, CSSGradientValue).
// The value releases it through AbstractRefCounted, so the model never names a style image type.
class CachedStyleImageHolder final : public AbstractRefCounted, public RefCounted<CachedStyleImageHolder> {
public:
    static Ref<CachedStyleImageHolder> create(Ref<Image>&& image)
    {
        return adoptRef(*new CachedStyleImageHolder(WTF::move(image)));
    }

    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    Image& image() const { return m_image; }

private:
    explicit CachedStyleImageHolder(Ref<Image>&& image)
        : m_image(WTF::move(image))
    {
    }

    const Ref<Image> m_image;
};

} // namespace (anonymous)

// Only CachedStyleImageHolder is ever stored in the caches read here.
static RefPtr<Image> cachedStyleImage(AbstractRefCounted* holder)
{
    if (!holder)
        return nullptr;
    return &static_cast<CachedStyleImageHolder*>(holder)->image();
}

RefPtr<Image> createStyleImage(const CSSImageValue& value, const BuilderState& state)
{
    auto styleLocation = toStyle(value.url(), state);
    if (styleLocation.resolved == value.url().resolved)
        return CachedImage::create(WTF::move(styleLocation), const_cast<CSSImageValue&>(value));

    // FIXME: This case can only happen when a element from a document with no baseURL has an inline style with a relative image URL in it and has been moved to a document with a non-null baseURL. Instead of re-resolving in this case, moved elements with this kind of inline style should have their inline style re-parsed.

    auto result = value.copyWithResolvedURL(styleLocation.resolved);
    return CachedImage::create(WTF::move(styleLocation), WTF::move(result));
}

RefPtr<Image> createStyleImage(const CSSImageSetValue& value, const BuilderState& state)
{
    size_t length = value.length();

    Vector<ImageWithScale> images(length, [&](size_t i) {
        RefPtr<const CSSImageSetOptionValue> option = downcast<CSSImageSetOptionValue>(value.item(i));
        return ImageWithScale {
            .image = state.createStyleImage(option->image()),
            .scaleFactor = toStyle(option->resolution(), state),
            .mimeType = toStyle(option->type(), state),
        };
    });

    // Sort the images so that they are stored in order from lowest resolution to highest.
    // We want to maintain the authored order for serialization so we create a sorted indexing vector.
    Vector<size_t> sortedIndices(length);
    std::iota(sortedIndices.begin(), sortedIndices.end(), 0);

    std::stable_sort(sortedIndices.begin(), sortedIndices.end(), [&images](size_t lhs, size_t rhs) {
        return images[lhs].scaleFactor.value < images[rhs].scaleFactor.value;
    });

    return ImageSet::create(WTF::move(images), WTF::move(sortedIndices));
}

RefPtr<CursorImage> createStyleImage(const CSSCursorImageValue& value, const BuilderState& state)
{
    auto styleImage = state.createStyleImage(value.imageValue());
    if (!styleImage)
        return nullptr;
    return CursorImage::create(
        styleImage.releaseNonNull(),
        toStyle(value.hotSpot(), state),
        toStyle(value.originalURL(), state)
    );
}

RefPtr<Image> createStyleImage(const CSSNamedImageValue& value, const BuilderState& state)
{
    if (RefPtr image = cachedStyleImage(value.cachedStyleImage()))
        return image;

    Ref<Image> image = NamedImage::create(toStyle(value.name(), state));
    value.setCachedStyleImage(CachedStyleImageHolder::create(image.copyRef()));
    return image;
}

RefPtr<Image> createStyleImage(const CSSCrossfadeValue& value, const BuilderState& state)
{
    return CrossfadeImage::create(
        state.createStyleImage(value.fromValueOrNone()),
        state.createStyleImage(value.toValueOrNone()),
        toStyle(value.progress(), state),
        value.isPrefixed()
    );
}

RefPtr<Image> createStyleImage(const CSSFilterImageValue& value, const BuilderState& state)
{
    return FilterImage::create(
        state.createStyleImage(value.imageValueOrNone()),
        toStyle(value.filter(), state)
    );
}

RefPtr<Image> createStyleImage(const CSSGradientValue& value, const BuilderState& state)
{
    if (RefPtr image = cachedStyleImage(value.cachedStyleImage()))
        return image;

    auto styleImage = GradientImage::create(
        toStyle(value.gradient(), state)
    );
    if (value.styleImageIsCacheable())
        value.setCachedStyleImage(CachedStyleImageHolder::create(styleImage.copyRef()));

    return styleImage;
}

RefPtr<Image> createStyleImage(const CSSColorImageValue& value, const BuilderState& state)
{
    return ColorImage::create(toStyle(value.color(), state));
}

static RefPtr<Image> resolveImageOrNone(const CSSValue& value, const BuilderState& state)
{
    if (auto* keyword = dynamicDowncast<CSSKeywordValue>(value); keyword && keyword->valueID() == CSSValueNone)
        return ColorImage::create(Color { WebCore::Color::transparentBlack });
    return state.createStyleImage(value);
}

RefPtr<Image> createStyleImage(const CSSLightDarkImageValue& value, const BuilderState& state)
{
    CheckedRef style = state.style();
    bool isDark = state.document().useDarkAppearance(style.ptr());
    Ref activeValue = isDark ? value.darkValue() : value.lightValue();
    return resolveImageOrNone(activeValue, state);
}

RefPtr<Image> createStyleImage(const CSSPaintImageValue& value, const BuilderState& state)
{
    return PaintImage::create(toStyle(value.name(), state), value.arguments());
}

WebCore::CachedImage* loadImage(CSSImageValue& value, ResourceRequester& loader, const ResourceLoaderOptions& options)
{
    if (!value.loadRequested()) {
        ASSERT(loader.document());

        ResourceLoaderOptions loadOptions = options;
        CSS::applyModifiersToLoaderOptions(value.url().modifiers, loadOptions);

        CachedResourceRequest request(ResourceRequest(WTF::URL { value.url().resolved }), loadOptions);
        if (value.initiatorType().isEmpty())
            request.setInitiatorType(cachedResourceRequestInitiatorTypes().css);
        else
            request.setInitiatorType(value.initiatorType());
        if (options.mode == FetchOptions::Mode::Cors)
            request.updateForAccessControl(*protect(loader.document()));
        auto cachedImage = loader.requestImage(WTF::move(request)).value_or(nullptr);
        RefPtr<CSSResourceSlot> resourceSlot;
        if (cachedImage)
            resourceSlot = CachedResourceSlot<WebCore::CachedImage>::create(CachedResourceHandle<WebCore::CachedImage> { cachedImage.get() });
        value.setLoadedResource(WTF::move(resourceSlot));
    }
    return value.cachedImage();
}

bool knownToBeOpaque(const CSSImageValue& value, const RenderElement& renderer)
{
    if (!value.loadRequested())
        return false;
    RefPtr cacheImage = value.cachedImage();
    return cacheImage && cacheImage->currentFrameKnownToBeOpaque(&renderer);
}

} // namespace Style

// The two CSSImageValue members below name the loaded resource type, so the style layer defines them.

Ref<CSSImageValue> CSSImageValue::create(CachedImage& cachedImage)
{
    return adoptRef(*new CSSImageValue(
        CSS::URL { .specified = cachedImage.url().string(), .resolved = cachedImage.url(), .modifiers = { } },
        AtomString { cachedImage.initiatorType() },
        CachedResourceSlot<CachedImage>::create(CachedResourceHandle<CachedImage> { &cachedImage })));
}

CachedImage* CSSImageValue::cachedImage() const
{
    return m_resourceSlot ? WebCore::cachedImage(*m_resourceSlot) : nullptr;
}

} // namespace WebCore
