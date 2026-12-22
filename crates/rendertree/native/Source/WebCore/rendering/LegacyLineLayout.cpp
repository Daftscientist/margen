/*
 * Copyright (C) 2000 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2003-2023 Apple Inc. All right reserved.
 * Copyright (C) 2010 Google Inc. All rights reserved.
 * Copyright (C) 2013 ChangSeok Oh <shivamidow@gmail.com>
 * Copyright (C) 2013 Adobe Systems Inc. All right reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 */

// LegacyLineLayout's tree half (G5 modern, I2): the one line of an SVG text block as stored state. It
// owns the root inline box, says whether there is a line, and tears the line down. Building the line
// (bidi runs, the inline boxes, their positions and overflow) moved unchanged to
// layout/algorithms/g5/modern/LegacyLineLayoutLayout.cpp; every caller of those members is layout code,
// so they keep their names and need no forwarder.

#include "config.h"
#include "LegacyLineLayout.h"

#include "LegacyRootInlineBox.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(LegacyLineLayout);

LegacyLineLayout::LegacyLineLayout(RenderBlockFlow& flow)
    : m_flow(flow)
{
}

LegacyLineLayout::~LegacyLineLayout()
{
    deleteLegacyRootBox(true);
}

size_t LegacyLineLayout::lineCount() const
{
    return legacyRootBox() ? 1 : 0;
}

void LegacyLineLayout::deleteLegacyRootBox(bool runCleanup)
{
    if (!m_legacyRootInlineBox)
        return;

    if (!runCleanup) {
        m_legacyRootInlineBox = { };
        return;
    }

    auto* rootInlineBoxToDestroy = m_legacyRootInlineBox.release();
    rootInlineBoxToDestroy->deleteLine();
}

}
