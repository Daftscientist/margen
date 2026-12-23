// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/VisiblePosition.h>

namespace WebCore {

class HTMLTextFormControlElement;

// G3 Z36 (was HTMLTextFormControlElement::indexForVisiblePosition and visiblePositionForIndex, declared in the domtree header
// and defined in rendering/editing/TextControlEditing.cpp): the conversions between a text control's character index and a
// VisiblePosition. Their callers (accessibility, the editing commands) are above render.
int textControlIndexForVisiblePosition(const HTMLTextFormControlElement&, const VisiblePosition&);
WEBCORE_EXPORT VisiblePosition textControlVisiblePositionForIndex(const HTMLTextFormControlElement&, int index);

} // namespace WebCore
