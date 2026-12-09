// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <wtf/OptionSet.h>

namespace WebCore {
namespace Style {

// G3 Z: the value half of style/StyleChange.h (the enum of what a style resolution changed), which dom and html read in
// didRecalcStyle(OptionSet<Style::Change>); style/StyleChange.h includes this header and keeps determineChanges and the logging.
enum class Change : uint8_t {
    NonInherited = 1 << 0,
    Inherited = 1 << 1,
    FastPathInherited = 1 << 2,
    Container = 1 << 3,
    Renderer = 1 << 4
};

constexpr OptionSet<Change> inheritedChanges() { return { Change::Inherited, Change::FastPathInherited }; }

} // namespace Style
} // namespace WebCore
