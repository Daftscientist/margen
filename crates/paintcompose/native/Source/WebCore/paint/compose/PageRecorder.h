// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/PlatformExportMacros.h>

namespace WebCore {

// Makes the painters the page painter of the drawing layer (PagePainter.h, in paintlist), so that
// recordPage(window_or_element) gives the display list of a laid-out page:
//
// - a window gives the part of the document it shows: the viewport at the current scroll position, with the
//   root's background, in the order and with the items WebKit's painters draw into any graphics context. The
//   window's own scrollbars are not in the picture; scrollbars of boxes inside the page are;
// - an element gives what WebKit paints for an element image: the element and what its descendants draw, without
//   the page behind it, with the top left corner of the element's box at the origin. What it draws outside its
//   box and the boxes of its positioned descendants (a shadow, an outline) is cut at the edge.
//
// Both are painted the way WebKit paints a picture of a page (a snapshot): layers a compositor would draw on their
// own are painted in place, and images are decoded before they are drawn.
//
// A program that has the painters calls this once, on the engine thread, when it sets the engine up. Calling it
// again does nothing.
WEBCORE_EXPORT void installPageRecorder();

} // namespace WebCore
