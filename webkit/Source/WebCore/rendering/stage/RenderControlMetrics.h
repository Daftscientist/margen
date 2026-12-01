// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include "RenderStageServices.h"
namespace WebCore {
class RenderBox;
class RenderControlMetrics : public RenderStageClient {
public:
    // Additional control families preserve exact native enums/geometry in their
    // own package header; this contract never includes RenderTheme or drawing.
    virtual int baselinePosition(const RenderBox&) const = 0;
};
} // namespace WebCore
