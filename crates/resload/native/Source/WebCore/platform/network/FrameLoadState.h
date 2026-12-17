// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>
#include <wtf/OptionSet.h>

namespace WebCore {

enum class FrameState : uint8_t {
Provisional,
// This state indicates we are ready to commit to a page,
// which means the view will transition to use the new data source.
CommittedPage,
Complete
};

using FrameLoadState = FrameState;

} // namespace WebCore
