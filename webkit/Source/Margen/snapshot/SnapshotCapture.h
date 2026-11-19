// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "SnapshotModel.h"

namespace WebCore {
class LocalFrame;
}

namespace Margen::Snapshot {

// Copies the laid-out document of `frame` into a Model. `sections` is a mask of Section values; styles and
// fragments imply boxes. The caller has already brought style and layout up to date.
Model capture(WebCore::LocalFrame& frame, uint32_t sections, float viewportWidth, float viewportHeight, float devicePixelRatio);

} // namespace Margen::Snapshot
