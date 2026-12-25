/*
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "StylePathOperationWrappers.h"

#include "AcceleratedEffectOffsetPath.h"
#include "CSSBasicShapeValue.h"
#include "CSSKeywordValue.h"
#include "CSSRayValue.h"
#include "CSSURLValue.h"
#include "CSSValueList.h"
#include "StyleBuilderState.h"
#include "StyleKeyword+CSSValueConversion.h"
#include "StyleKeyword+CSSValueCreation.h"
#include "StyleKeyword+Logging.h"
#include "StyleKeyword+Serialization.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+Logging.h"
#include <WebCore/SVGReferencePathProvider.h>

namespace WebCore {
namespace Style {

// MARK: - Conversion

static Ref<PathOperation> referencePathOperation(BuilderState& state, const CSSURLValue& url)
{
    auto styleURL = toStyle(url.url(), state);

    // FIXME: ReferencePathOperation are not hooked up to support remote URLs yet, so only works with document local references. To see an example of how this should work, see Style::FilterReference which supports both document local and remote URLs.

    Ref treeScope = [&] -> Ref<const TreeScope> {
        if (auto* element = state.element())
            return element->treeScopeForSVGReferences();
        return state.document();
    }();
    auto& iri = styleURL.resolved.string();
    auto fragment = referencePathFragment(iri, state.document().encodingParseURL(iri), state.document().url());
    std::optional<WebCore::Path> referencePath;
    // Create the SVG document extension only when the fragment names an SVG element in this tree scope: other code reads
    // the existence of the extension as "this document has SVG" (ContainerNode::rebuildSVGExtensionsElementsIfNecessary),
    // so creating it for a url() that references nothing would add SVG rebuild work to every child change on the page.
    // Without such an element there is no geometry to reference, so the result is the same (no path).
    RefPtr<Element> fragmentTarget = fragment.isEmpty() ? nullptr : treeScope->getElementById(fragment);
    if (!fragmentTarget || !fragmentTarget->isSVGElement())
        return ReferencePathOperation::create(styleURL, fragment, WTF::move(referencePath));
    if (auto* extension = const_cast<Document&>(state.document()).ensureExtension(DocumentExtensionSlot::SVG))
        referencePath = static_cast<SVGReferencePathProvider&>(*extension).resolveReferencePath(styleURL.resolved.string(), treeScope);
    return ReferencePathOperation::create(styleURL, fragment, WTF::move(referencePath));
}

RefPtr<PathOperation> CSSValueConversion<RefPtr<PathOperation>>::operator()(BuilderState& state, const CSSValue& value, SupportRayPathOperation supportRayPathOperation)
{
    if (auto* keywordValue = dynamicDowncast<CSSKeywordValue>(value)) {
        switch (keywordValue->valueID()) {
        case CSSValueNone:
            return nullptr;
        default:
            state.setCurrentPropertyInvalidAtComputedValueTime();
            return nullptr;
        }
    }

    if (RefPtr url = dynamicDowncast<CSSURLValue>(value))
        return referencePathOperation(state, *url);

    if (RefPtr ray = dynamicDowncast<CSSRayValue>(value)) {
        if (supportRayPathOperation == SupportRayPathOperation::No) {
            state.setCurrentPropertyInvalidAtComputedValueTime();
            return nullptr;
        }
        return RayPathOperation::create(toStyle(ray->ray(), state));
    }

    RefPtr<PathOperation> operation;
    auto referenceBox = CSSBoxType::BoxMissing;
    auto processSingleValue = [&](const CSSValue& singleValue) -> bool {
        ASSERT(!is<CSSValueList>(singleValue));
        if (RefPtr ray = dynamicDowncast<CSSRayValue>(singleValue)) {
            if (supportRayPathOperation == SupportRayPathOperation::No) {
                state.setCurrentPropertyInvalidAtComputedValueTime();
                return false;
            }
            operation = RayPathOperation::create(toStyle(ray->ray(), state));
        } else if (RefPtr url = dynamicDowncast<CSSURLValue>(singleValue))
            operation = referencePathOperation(state, *url);
        else if (RefPtr shape = dynamicDowncast<CSSBasicShapeValue>(singleValue))
            operation = ShapePathOperation::create(toStyle(shape->shape(), state, std::nullopt));
        else
            referenceBox = toStyleFromCSSValue<CSSBoxType>(state, singleValue);
        return true;
    };

    if (RefPtr list = dynamicDowncast<CSSValueList>(value)) {
        for (Ref currentValue : *list) {
            if (!processSingleValue(currentValue))
                return nullptr;
        }
    } else {
        if (!processSingleValue(value))
            return nullptr;
    }

    if (operation)
        operation->setReferenceBox(referenceBox);
    else {
        ASSERT(referenceBox != CSSBoxType::BoxMissing);
        operation = BoxPathOperation::create(referenceBox);
    }

    return operation;
}

Ref<CSSValue> CSSValueCreation<RayPath>::operator()(CSSValuePool&, const Style::ComputedStyle& style, const RayPath& path)
{
    return CSSRayValue::create(toCSS(path.ray(), style), path.referenceBox());
}

Ref<CSSValue> CSSValueCreation<BasicShapePath>::operator()(CSSValuePool& pool, const Style::ComputedStyle& style, const BasicShapePath& path, PathConversion conversion)
{
    if (path.referenceBox() == CSSBoxType::BoxMissing)
        return CSSValueList::createSpaceSeparated(createCSSValue(pool, style, path.shape(), conversion));
    return CSSValueList::createSpaceSeparated(createCSSValue(pool, style, path.shape(), conversion), createCSSValue(pool, style, path.referenceBox()));
}

} // namespace Style
} // namespace WebCore
