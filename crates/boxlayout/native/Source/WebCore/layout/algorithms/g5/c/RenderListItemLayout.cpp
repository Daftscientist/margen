/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2018 Apple Inc. All rights reserved.
 * Copyright (C) 2006 Andrew Wellington (proton@wiretapped.net)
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

// RenderListItem's layout half (G5 C1): the item brings its marker's inline margins and content up to date
// before its own intrinsic width contributions are computed. This is a RenderListItem member definition moved
// here unchanged from rendering/RenderListItem.cpp, which forwards to it through
// IntegratedNativeControlLayout (layout/algorithms/g5/c/NativeControlLayoutFamily.cpp), where it is
// RenderListItem::computeIntrinsicLogicalWidthContributionsImplementation.

#include "config.h"
#include "RenderListItem.h"

#include "ContainerNodeInlines.h"
#include "CSSFontSelector.h"
#include "ElementInlines.h"
#include "ElementTraversal.h"
#include "HTMLNames.h"
#include "HTMLOListElement.h"
#include "HTMLUListElement.h"
#include "PseudoElement.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderObjectInlines.h"
#include "RenderTreeBuilder.h"
#include "RenderView.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "UnicodeBidi.h"
#include <wtf/StackStats.h>
#include <wtf/StdLibExtras.h>
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/NativeControlStageClients.h>

namespace WebCore {

void RenderListItem::computeIntrinsicLogicalWidthContributionsImplementation()
{
    // FIXME: RenderListMarker::updateInlineMargins() mutates margin style which affects preferred widths.
    if (m_marker && m_marker->hasInvalidContentLogicalWidths())
        m_marker->updateInlineMarginsAndContent();

    RenderBlockFlow::computeIntrinsicLogicalWidthContributions();
}

} // namespace WebCore
