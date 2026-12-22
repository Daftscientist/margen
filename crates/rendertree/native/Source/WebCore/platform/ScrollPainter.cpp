// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "ScrollPainter.h"

namespace WebCore {

static ScrollPainter* installedPainter;

void ScrollPainter::install(ScrollPainter& painter)
{
    installedPainter = &painter;
}

ScrollPainter* ScrollPainter::installed()
{
    return installedPainter;
}

} // namespace WebCore
