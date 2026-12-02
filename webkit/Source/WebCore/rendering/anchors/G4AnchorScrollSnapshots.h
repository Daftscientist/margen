// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/AnchorPositionEvaluator.h>
#include <WebCore/LayoutRect.h>

// Upper entry points initially forward to the existing implementation so the
// build wiring and mechanical caller handoff remain independently buildable.
namespace WebCore {
class G4AnchorScrollSnapshots {
public:
    static void captureScrollSnapshots(RenderBox& box, bool invalidate = true) { return Style::AnchorPositionEvaluator::captureScrollSnapshots(box, invalidate); }
    static void updateScrollAdjustments(RenderView& view) { return Style::AnchorPositionEvaluator::updateScrollAdjustments(view); }
};
} // namespace WebCore
