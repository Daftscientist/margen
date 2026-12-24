// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// What grid layout keeps for a RenderGrid between its passes. The renderer (crates/rendertree) owns the object without
// knowing its members; RenderGridLayout.cpp creates it the first time the grid is laid out or measured.

#include "GridMasonryLayout.h"
#include "GridTrackSizingAlgorithm.h"
#include <wtf/FastMalloc.h>

namespace WebCore {

struct GridLayoutWork {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(GridLayoutWork);

    GridLayoutWork(RenderGrid& grid, Grid& layoutGrid)
        : trackSizingAlgorithm(&grid, layoutGrid)
        , masonryLayout(grid)
    {
    }

    GridTrackSizingAlgorithm trackSizingAlgorithm;
    GridMasonryLayout masonryLayout;
};

} // namespace WebCore
