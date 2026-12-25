// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "CSSGapRuleShorthand.h"

#include "CSSFunctionValue.h"
#include "CSSKeywordValueInlines.h"
#include "CSSValueKeywords.h"
#include "CSSValueList.h"

namespace WebCore {

static Ref<CSSValue> createSingleRule(const CSSValue& width, const CSSValue& style, const CSSValue& color, GapRuleShorthandValues values)
{
    bool computed = values == GapRuleShorthandValues::Computed;

    CSSValueListBuilder parts;
    auto appendUnlessLeftOut = [&](const CSSValue& part, bool leaveOut) {
        if (!leaveOut)
            parts.append(Ref { const_cast<CSSValue&>(part) });
    };
    appendUnlessLeftOut(width, !computed && isValueID(width, CSSValueMedium));
    appendUnlessLeftOut(style, isValueID(style, CSSValueNone));
    appendUnlessLeftOut(color, !computed && isValueID(color, CSSValueCurrentcolor));

    // Something has to be written; an all-initial rule is its width.
    if (parts.isEmpty())
        return const_cast<CSSValue&>(width);
    if (parts.size() == 1)
        return WTF::move(parts[0]);
    return CSSValueList::createSpaceSeparated(WTF::move(parts));
}

static const CSSFunctionValue* repeatFunction(const CSSValue& value)
{
    auto* function = dynamicDowncast<CSSFunctionValue>(value);
    return function && function->name() == CSSValueRepeat ? function : nullptr;
}

// One entry of the three lists: a rule, or a repeat() of the same number of rules in all three.
static RefPtr<CSSValue> createEntry(const CSSValue& width, const CSSValue& style, const CSSValue& color, GapRuleShorthandValues values)
{
    RefPtr widthRepeat = repeatFunction(width);
    RefPtr styleRepeat = repeatFunction(style);
    RefPtr colorRepeat = repeatFunction(color);
    if (!widthRepeat && !styleRepeat && !colorRepeat)
        return createSingleRule(width, style, color, values);
    if (!widthRepeat || !styleRepeat || !colorRepeat)
        return nullptr;

    unsigned size = widthRepeat->size();
    if (size < 2 || styleRepeat->size() != size || colorRepeat->size() != size)
        return nullptr;

    // The first argument is the number of repetitions, or auto.
    Ref count = *widthRepeat->item(0);
    if (!count->equals(*styleRepeat->item(0)) || !count->equals(*colorRepeat->item(0)))
        return nullptr;

    CSSValueListBuilder arguments;
    arguments.append(const_cast<CSSValue&>(count.get()));
    for (unsigned i = 1; i < size; ++i)
        arguments.append(createSingleRule(*widthRepeat->item(i), *styleRepeat->item(i), *colorRepeat->item(i), values));
    return CSSFunctionValue::create(CSSValueRepeat, WTF::move(arguments));
}

RefPtr<CSSValue> createGapRuleShorthandValue(const CSSValue& widths, const CSSValue& styles, const CSSValue& colors, GapRuleShorthandValues values)
{
    RefPtr widthList = dynamicDowncast<CSSValueList>(widths);
    RefPtr styleList = dynamicDowncast<CSSValueList>(styles);
    RefPtr colorList = dynamicDowncast<CSSValueList>(colors);
    if (!widthList && !styleList && !colorList)
        return createEntry(widths, styles, colors, values);
    if (!widthList || !styleList || !colorList)
        return nullptr;

    unsigned size = widthList->size();
    if (styleList->size() != size || colorList->size() != size)
        return nullptr;

    CSSValueListBuilder entries;
    for (unsigned i = 0; i < size; ++i) {
        RefPtr entry = createEntry(*widthList->item(i), *styleList->item(i), *colorList->item(i), values);
        if (!entry)
            return nullptr;
        entries.append(entry.releaseNonNull());
    }
    return CSSValueList::createCommaSeparated(WTF::move(entries));
}

} // namespace WebCore
