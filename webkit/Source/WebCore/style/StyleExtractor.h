// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "StyleUsedValueExtractor.h"
namespace WebCore::Style {
// Upper compatibility only; cssstyle exports ComputedStyleSerializer instead.
class Extractor : public StyleCompose::StyleUsedValueExtractor {
public:
    using StyleUsedValueExtractor::StyleUsedValueExtractor;
};
}
