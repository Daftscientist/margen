// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleGridLanesDirection.h"

#include "CSSKeywordValue.h"
#include "StyleBuilderChecking.h"

namespace WebCore {
namespace Style {

// MARK: - Conversion

auto CSSValueConversion<GridLanesDirection>::operator()(BuilderState& state, const CSSValue& value) -> GridLanesDirection
{
    using Axis = GridLanesDirection::Axis;

    auto axisFromKeyword = [&](const CSSKeywordValue& keyword) {
        switch (keyword.valueID()) {
        case CSSValueNormal:
            return Axis::Normal;
        case CSSValueRow:
            return Axis::Row;
        case CSSValueColumn:
            return Axis::Column;
        default:
            state.setCurrentPropertyInvalidAtComputedValueTime();
            return Axis::Normal;
        }
    };

    if (auto* keyword = dynamicDowncast<CSSKeywordValue>(value))
        return { axisFromKeyword(*keyword), false, false };

    auto list = requiredListDowncast<CSSValueList, CSSKeywordValue, 2>(state, value);
    if (!list)
        return CSS::Keyword::Normal { };

    bool isFillReversed = false;
    bool isTrackReversed = false;
    for (unsigned i = 1; i < list->size(); ++i) {
        switch (list->item(i).valueID()) {
        case CSSValueFillReverse:
            isFillReversed = true;
            break;
        case CSSValueTrackReverse:
            isTrackReversed = true;
            break;
        default:
            state.setCurrentPropertyInvalidAtComputedValueTime();
            return CSS::Keyword::Normal { };
        }
    }
    return { axisFromKeyword(list->item(0)), isFillReversed, isTrackReversed };
}

} // namespace Style
} // namespace WebCore
