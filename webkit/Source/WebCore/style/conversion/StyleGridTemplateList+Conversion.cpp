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
#include "StyleGridTemplateList.h"

#include "CSSGridTemplateListValue.h"
#include "CSSKeywordValue.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleKeyword+Logging.h"
#include "StylePrimitiveNumericTypes+Blending.h"
#include "StylePrimitiveNumericTypes+CSSValueConversion.h"
#include "StylePrimitiveNumericTypes+CSSValueCreation.h"
#include "StylePrimitiveNumericTypes+Logging.h"
#include "StylePrimitiveNumericTypes+Serialization.h"
#include <wtf/text/TextStream.h>

namespace WebCore {
namespace Style {

// MARK: - Conversion

auto ToStyle<CSS::GridTemplateList>::operator()(const CSS::GridTemplateList& value, const BuilderState& state) -> GridTemplateList
{
    return WTF::switchOn(value,
        [&](const CSS::Keyword::None&) -> GridTemplateList {
            return CSS::Keyword::None { };
        },
        [&](const CSS::GridTrackList& trackList) -> GridTemplateList {
            GridTrackList result;

            // https://drafts.csswg.org/css-grid-2/#computed-tracks
            // The computed track list of a non-subgrid axis is a list alternating between line name sets
            // and track sections, with the first and last items being line name sets.
            auto ensureLineNames = [&](auto& list) {
                if (list.isEmpty() || !std::holds_alternative<GridLineNames>(list.last()))
                    list.append(GridLineNames { });
            };

            for (auto& entry : trackList.value) {
                WTF::switchOn(entry,
                    [&](const CSS::GridLineNames& lineNames) {
                        result.append(toStyle(lineNames, state));
                    },
                    [&](const CSS::GridTrackSize& trackSize) {
                        ensureLineNames(result);
                        result.append(toStyle(trackSize, state));
                    },
                    [&](const CSS::GridTrackRepeatFunction& trackRepeatFunction) {
                        ensureLineNames(result);

                        auto buildRepeatList = [&](auto& repeated) {
                            RepeatTrackList repeatList;

                            for (auto& value : repeated) {
                                WTF::switchOn(value,
                                    [&](const CSS::GridLineNames& lineNames) {
                                        repeatList.append(toStyle(lineNames, state));
                                    },
                                    [&](const CSS::GridTrackSize& trackSize) {
                                        ensureLineNames(repeatList);
                                        repeatList.append(toStyle(trackSize, state));
                                    }
                                );
                            }
                            if (!repeatList.isEmpty())
                                ensureLineNames(repeatList);

                            return repeatList;
                        };

                        WTF::switchOn(trackRepeatFunction->repetitions,
                            [&](const CSS::Integer<CSS::Positive, unsigned>& value) {
                                result.append(GridTrackEntryRepeat {
                                    .repeats = clampTo<unsigned>(toStyle(value, state).value, 1u, GridPosition::max()),
                                    .list = buildRepeatList(trackRepeatFunction->repeated),
                                });
                            },
                            [&](const CSS::Keyword::AutoFill&) {
                                result.append(GridTrackEntryAutoRepeat {
                                    .type = AutoRepeatType::Fill,
                                    .list = buildRepeatList(trackRepeatFunction->repeated),
                                });
                            },
                            [&](const CSS::Keyword::AutoFit&) {
                                result.append(GridTrackEntryAutoRepeat {
                                    .type = AutoRepeatType::Fit,
                                    .list = buildRepeatList(trackRepeatFunction->repeated),
                                });
                            }
                        );
                    }
                );
            }
            if (!result.isEmpty())
                ensureLineNames(result);

            return result;
        },
        [&](const CSS::GridSubgrid& subgrid) -> GridTemplateList {
            GridTrackList result;
            result.append(GridTrackEntrySubgrid());

            auto buildRepeatList = [&](auto& repeated) {
                RepeatTrackList repeatList;
                for (auto& lineNames : repeated)
                    repeatList.append(toStyle(lineNames, state));
                return repeatList;
            };

            for (auto& entry : subgrid.value) {
                WTF::switchOn(entry,
                    [&](const CSS::GridLineNames& lineNames) {
                        result.append(toStyle(lineNames, state));
                    },
                    [&](const CSS::GridNameRepeatFunction& nameRepeatFunction) {
                        WTF::switchOn(nameRepeatFunction->repetitions,
                            [&](const CSS::Integer<CSS::Positive, unsigned>& value) {
                                result.append(GridTrackEntryRepeat {
                                    .repeats = clampTo<unsigned>(toStyle(value, state).value, 1u, GridPosition::max()),
                                    .list = buildRepeatList(nameRepeatFunction->repeated),
                                });
                            },
                            [&](const CSS::Keyword::AutoFill&) {
                                result.append(GridTrackEntryAutoRepeat {
                                    .type = AutoRepeatType::Fill,
                                    .list = buildRepeatList(nameRepeatFunction->repeated),
                                });
                            }
                        );
                    }
                );
            }

            return result;
        }
    );
}

auto CSSValueConversion<GridTemplateList>::operator()(BuilderState& state, const CSSValue& value) -> GridTemplateList
{
    if (auto* primitiveValue = dynamicDowncast<CSSPrimitiveValue>(value)) {
        return GridTrackList {
            GridTrackEntry { GridLineNames { } },
            GridTrackEntry { GridTrackSize { toStyleFromCSSValue<GridTrackSize::Breadth>(state, *primitiveValue) } },
            GridTrackEntry { GridLineNames { } },
        };
    }

    if (auto* keywordValue = dynamicDowncast<CSSKeywordValue>(value)) {
        if (keywordValue->valueID() == CSSValueNone)
            return CSS::Keyword::None { };

        return GridTrackList {
            GridTrackEntry { GridLineNames { } },
            GridTrackEntry { GridTrackSize { toStyleFromCSSValue<GridTrackSize::Breadth>(state, *keywordValue) } },
            GridTrackEntry { GridLineNames { } },
        };
    }

    RefPtr gridTemplateListValue = requiredDowncast<CSSGridTemplateListValue>(state, value);
    if (!gridTemplateListValue)
        return CSS::Keyword::None { };

    return toStyle(gridTemplateListValue->list(), state);
}

} // namespace Style
} // namespace WebCore
