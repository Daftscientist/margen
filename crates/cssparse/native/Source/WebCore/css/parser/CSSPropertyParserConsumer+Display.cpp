/*
 * Copyright (C) 2016-2023 Apple Inc. All rights reserved.
 * Copyright (C) 2024-2026 Samuel Weinig <sam@webkit.org>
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "CSSPropertyParserConsumer+Display.h"

#include "CSSParserContext.h"
#include "CSSParserMode.h"
#include "CSSParserTokenRange.h"
#include "CSSParserTokenRangeGuard.h"
#include "CSSPrimitiveValue.h"
#include "CSSPropertyParserConsumer+Ident.h"
#include "CSSPropertyParserState.h"
#include "CSSValueKeywords.h"
#include "CSSValueList.h"
#include "CSSValuePair.h"
#include <wtf/EnumeratedArray.h>

namespace WebCore {
namespace CSSPropertyParserHelpers {

using DisplayOutsideInsideMap = EnumeratedArray<DisplayOutside, EnumeratedArray<DisplayInside, std::pair<CSSValueID, CSSValueID>>>;

consteval DisplayOutsideInsideMap NODELETE makeDisplayOutsideInsideMap()
{
    using enum DisplayOutside;
    using enum DisplayInside;

    DisplayOutsideInsideMap result;

    // One of either <display-inside> or <display-outside> is needed, so this is case is invalid.
    result[NoOutside][NoInside]  = { CSSValueInvalid, CSSValueInvalid };

    // Aliasing `block <display-inside>`.
    //
    // Everything shortens to be just `<display-inside>` except:
    //   - `block` on its own is aliased to `block flow`, thus stays `block`.
    //   - `block flow` is aliased to `block`, not `flow`.
    //   - `block ruby` is not aliased to anything.

    result[Block][NoInside]      = { CSSValueBlock,     CSSValueInvalid };
    result[Block][Flow]          = { CSSValueBlock,     CSSValueInvalid };
    result[Block][FlowRoot]      = { CSSValueFlowRoot,  CSSValueInvalid };
    result[Block][Table]         = { CSSValueTable,     CSSValueInvalid };
    result[Block][Flex]          = { CSSValueFlex,      CSSValueInvalid };
    result[Block][Grid]          = { CSSValueGrid,      CSSValueInvalid };
    result[Block][GridLanes]     = { CSSValueGridLanes, CSSValueInvalid };
    result[Block][Ruby]          = { CSSValueBlock,     CSSValueRuby };

    // Aliasing `inline <display-inside>`.
    //
    // Everything shortens to `inline-<display-inside>` except:
    //   - `inline` on its own is the same as `inline flow`, thus stays `inline`.
    //   - `inline flow` is aliased to `inline`. not `inline-flow`.
    //   - `inline flow-root` is aliased to `inline-block`. not `inline-flow-root`.
    //   - `inline ruby` is aliased to `ruby`, not `inline-ruby`.

    result[Inline][NoInside]     = { CSSValueInline,          CSSValueInvalid };
    result[Inline][Flow]         = { CSSValueInline,          CSSValueInvalid };
    result[Inline][FlowRoot]     = { CSSValueInlineBlock,     CSSValueInvalid };
    result[Inline][Table]        = { CSSValueInlineTable,     CSSValueInvalid };
    result[Inline][Flex]         = { CSSValueInlineFlex,      CSSValueInvalid };
    result[Inline][Grid]         = { CSSValueInlineGrid,      CSSValueInvalid };
    result[Inline][GridLanes]    = { CSSValueInlineGridLanes, CSSValueInvalid };
    result[Inline][Ruby]         = { CSSValueRuby,            CSSValueInvalid };

    // Aliasing `<display-inside>` on its own.
    //
    // Everything aliases to `block <display-inside>` (and then recursively to what that aliases to) except:
    //   - `ruby` on its own is aliased to `inline ruby`, not `block ruby`, which ultimately aliases back to `ruby`.

    result[NoOutside][Flow]      = result[Block][Flow];
    result[NoOutside][FlowRoot]  = result[Block][FlowRoot];
    result[NoOutside][Table]     = result[Block][Table];
    result[NoOutside][Flex]      = result[Block][Flex];
    result[NoOutside][Grid]      = result[Block][Grid];
    result[NoOutside][GridLanes] = result[Block][GridLanes];
    result[NoOutside][Ruby]      = result[Inline][Ruby];

    return result;
}

constexpr auto displayOutsideInsideMap = makeDisplayOutsideInsideMap();

static Ref<CSSValue> keywordList(std::initializer_list<CSSValueID> keywords)
{
    CSSValueListBuilder list;
    for (auto keyword : keywords)
        list.append(CSSKeywordValue::create(keyword));
    return CSSValueList::createSpaceSeparated(WTF::move(list));
}

// The shortest form of `<display-outside>? && [ flow | flow-root ]? && list-item`: `block` and `flow` are left out.
static Ref<CSSValue> listItemDisplayValue(std::optional<CSSValueID> outside, DisplayInside inside)
{
    bool isFlowRoot = inside == DisplayInside::FlowRoot;
    switch (outside.value_or(CSSValueBlock)) {
    case CSSValueInline:
        return isFlowRoot ? keywordList({ CSSValueInline, CSSValueFlowRoot, CSSValueListItem }) : keywordList({ CSSValueInline, CSSValueListItem });
    case CSSValueRunIn:
        return isFlowRoot ? keywordList({ CSSValueRunIn, CSSValueFlowRoot, CSSValueListItem }) : keywordList({ CSSValueRunIn, CSSValueListItem });
    default:
        if (isFlowRoot)
            return keywordList({ CSSValueFlowRoot, CSSValueListItem });
        return CSSKeywordValue::create(CSSValueListItem);
    }
}

// The shortest form of `run-in <display-inside>?`: `run-in flow` is `run-in`.
static Ref<CSSValue> runInDisplayValue(DisplayInside inside, CSSValueID insideKeyword)
{
    if (inside == DisplayInside::NoInside || inside == DisplayInside::Flow)
        return CSSKeywordValue::create(CSSValueRunIn);
    return keywordList({ CSSValueRunIn, insideKeyword });
}

// [ <display-outside> || <display-inside> ] and <display-listitem>, whose keywords may come in any order.
static RefPtr<CSSValue> consumeDisplayOutsideInsideOrListItem(CSSParserTokenRange& range, CSS::PropertyParserState& state)
{
    // <display-outside>  = block | inline | run-in
    // <display-inside>   = flow | flow-root | table | flex | grid | grid-lanes | ruby
    // <display-listitem> = <display-outside>? && [ flow | flow-root ]? && list-item

    CSSParserTokenRangeGuard guard { range };

    std::optional<CSSValueID> outside;
    auto inside = DisplayInside::NoInside;
    auto insideKeyword = CSSValueInvalid;
    bool isListItem = false;

    while (!range.atEnd()) {
        auto keyword = range.peek().id();
        switch (keyword) {
        case CSSValueBlock:
        case CSSValueInline:
        case CSSValueRunIn:
            if (outside)
                return nullptr;
            outside = keyword;
            break;

        case CSSValueFlow:
        case CSSValueFlowRoot:
        case CSSValueTable:
        case CSSValueFlex:
        case CSSValueGrid:
        case CSSValueGridLanes:
        case CSSValueRuby:
            if (inside != DisplayInside::NoInside)
                return nullptr;
            if (keyword == CSSValueGridLanes && !state.context.gridLanesEnabled)
                return nullptr;
            if (keyword == CSSValueRuby && !state.context.cssRubyDisplayTypesEnabled)
                return nullptr;
            inside = [&] {
                switch (keyword) {
                case CSSValueFlow: return DisplayInside::Flow;
                case CSSValueFlowRoot: return DisplayInside::FlowRoot;
                case CSSValueTable: return DisplayInside::Table;
                case CSSValueFlex: return DisplayInside::Flex;
                case CSSValueGrid: return DisplayInside::Grid;
                case CSSValueGridLanes: return DisplayInside::GridLanes;
                default: return DisplayInside::Ruby;
                }
            }();
            insideKeyword = keyword;
            break;

        case CSSValueListItem:
            if (isListItem)
                return nullptr;
            isListItem = true;
            break;

        default:
            return nullptr;
        }
        range.consumeIncludingWhitespace();
    }

    if (isListItem) {
        if (inside != DisplayInside::NoInside && inside != DisplayInside::Flow && inside != DisplayInside::FlowRoot)
            return nullptr;
        guard.commit();
        return listItemDisplayValue(outside, inside);
    }

    if (outside == CSSValueRunIn) {
        guard.commit();
        return runInDisplayValue(inside, insideKeyword);
    }

    auto displayOutside = !outside ? DisplayOutside::NoOutside : *outside == CSSValueBlock ? DisplayOutside::Block : DisplayOutside::Inline;
    auto [first, second] = displayOutsideInsideMap[displayOutside][inside];
    if (first == CSSValueInvalid)
        return nullptr;

    guard.commit();
    if (second == CSSValueInvalid)
        return CSSKeywordValue::create(first);
    return CSSValuePair::createNoncoalescing(CSSKeywordValue::create(first), CSSKeywordValue::create(second));
}

// Keep in sync with the single keyword value fast path of CSSParserFastPaths's parseDisplay.
RefPtr<CSSValue> consumeDisplay(CSSParserTokenRange& range, CSS::PropertyParserState& state)
{
    // <'display'>        = [ <display-outside> || <display-inside> ] | <display-listitem> | <display-internal> | <display-box> | <display-legacy> | <display-non-standard>
    // <display-outside>  = block | inline | run-in
    // <display-inside>   = flow | flow-root | table | flex | grid | grid-lanes | ruby
    // <display-listitem> = <display-outside>? && [ flow | flow-root ]? && list-item
    // <display-internal> = table-row-group | table-header-group |
    //                      table-footer-group | table-row | table-cell |
    //                      table-column-group | table-column | table-caption |
    //                      ruby-base | ruby-text | ruby-base-container |
    //                      ruby-text-container
    // <display-box>      = contents | none
    // <display-legacy>   = inline-block | inline-table | inline-flex | inline-grid | inline-grid-lanes
    // <display-non-standard> = -webkit-box | -webkit-inline-box | -webkit-flex | -webkit-inline-flex
    // https://drafts.csswg.org/css-display/#propdef-display
    //  and
    // https://drafts.csswg.org/css-grid-3/#grid-lanes-containers (for additions of grid-lanes and inline-grid-lanes)

    switch (range.peek().id()) {
    // <display-outside>, <display-inside> and <display-listitem>, in any order
    case CSSValueBlock:
    case CSSValueInline:
    case CSSValueRunIn:
    case CSSValueFlow:
    case CSSValueFlowRoot:
    case CSSValueTable:
    case CSSValueFlex:
    case CSSValueGrid:
    case CSSValueGridLanes:
    case CSSValueRuby:
    case CSSValueListItem:
        return consumeDisplayOutsideInsideOrListItem(range, state);

    // <display-internal>
    // FIXME: Add support for `ruby-base-container` and `ruby-text-container`.
    case CSSValueTableCaption:
    case CSSValueTableCell:
    case CSSValueTableColumnGroup:
    case CSSValueTableColumn:
    case CSSValueTableHeaderGroup:
    case CSSValueTableFooterGroup:
    case CSSValueTableRow:
    case CSSValueTableRowGroup:
        return CSSKeywordValue::create(range.consumeIncludingWhitespace().id());
    case CSSValueRubyBase:
    case CSSValueRubyText:
        if (!state.context.cssRubyDisplayTypesEnabled)
            return nullptr;
        return CSSKeywordValue::create(range.consumeIncludingWhitespace().id());

    // <display-box>
    case CSSValueContents:
    case CSSValueNone:
        return CSSKeywordValue::create(range.consumeIncludingWhitespace().id());

    // <display-legacy>
    case CSSValueInlineBlock:
    case CSSValueInlineTable:
    case CSSValueInlineFlex:
    case CSSValueInlineGrid:
        return CSSKeywordValue::create(range.consumeIncludingWhitespace().id());
    case CSSValueInlineGridLanes:
        if (!state.context.gridLanesEnabled)
            return nullptr;
        return CSSKeywordValue::create(range.consumeIncludingWhitespace().id());

    // <display-non-standard>
    case CSSValueWebkitBox:
    case CSSValueWebkitInlineBox:
        return CSSKeywordValue::create(range.consumeIncludingWhitespace().id());
    case CSSValueWebkitFlex:
        // `-webkit-flex` is aliased to `flex`.
        range.consumeIncludingWhitespace();
        return CSSKeywordValue::create(CSSValueFlex);
    case CSSValueWebkitInlineFlex:
        // `-webkit-inline-flex` is aliased to `inline-flex`.
        range.consumeIncludingWhitespace();
        return CSSKeywordValue::create(CSSValueInlineFlex);

    default:
        return nullptr;
    }
}

} // namespace CSSPropertyParserHelpers
} // namespace WebCore
