// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/TextIndicator.h>

namespace WebCore {

class LocalFrame;
struct SimpleRange;

// Page-layer TextIndicator factories: they snapshot the frame and use its selection. The data class
// itself is platform/graphics/TextIndicator.h. Defined in page/TextIndicatorCreation.cpp.
WEBCORE_EXPORT RefPtr<TextIndicator> createTextIndicatorWithSelectionInFrame(LocalFrame&, OptionSet<TextIndicatorOption>, TextIndicatorPresentationTransition, FloatSize margin = FloatSize(TextIndicator::defaultHorizontalMargin, TextIndicator::defaultVerticalMargin));
WEBCORE_EXPORT RefPtr<TextIndicator> createTextIndicatorWithRange(const SimpleRange&, OptionSet<TextIndicatorOption>, TextIndicatorPresentationTransition, FloatSize margin = FloatSize(TextIndicator::defaultHorizontalMargin, TextIndicator::defaultVerticalMargin));

} // namespace WebCore
