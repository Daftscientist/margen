// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 C1. Constants and small measurements that the tree, layout and paint halves of a native control
// all need, so that none of them keeps a private copy. They were file-local in RenderFileUploadControl.cpp
// and RenderListBox.cpp and are unchanged.

#include "NodeRendererInlines.h"
#include "RenderBoxInlines.h"
#include <wtf/Platform.h>

namespace WebCore {

// RenderFileUploadControl: the space after the upload button, around the icon and below the button.
constexpr int afterButtonSpacing = 4;
constexpr int buttonShadowHeight = 2;

#if !PLATFORM(COCOA)
// On Cocoa platforms the icon height matches the button height, to maximize the icon size.
constexpr int iconLogicalHeight = 16;
constexpr int iconLogicalWidth = 16;
#endif

#if !PLATFORM(IOS_FAMILY)
constexpr int iconFilenameSpacing = 2;
#else
constexpr int iconFilenameSpacing = afterButtonSpacing;
#endif

inline int NODELETE nodeLogicalWidth(Node* node)
{
    return (node && node->renderBox()) ? roundToInt(node->renderBox()->logicalSize().width()) : 0;
}

#if PLATFORM(COCOA)
inline int NODELETE nodeLogicalHeight(Node* node)
{
    return (node && node->renderBox()) ? roundToInt(node->renderBox()->logicalSize().height()) : 0;
}
#endif

// RenderListBox: the gap between two rows and the gap before the text of a row.
const int itemBlockSpacing = 1;
const int optionsSpacingInlineStart = 2;

} // namespace WebCore
