/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2004-2022 Apple Inc. All rights reserved.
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

// RenderWidget's layout half (G5 E): the widget's layout.
// These are RenderWidget member definitions moved here unchanged from rendering/RenderWidget.cpp. The members it forwards are defined
// here as RenderWidget::<name>Implementation and reached through IntegratedRenderReplacedLayout; the ones only layout code calls keep
// their names.

#include "config.h"
#include "RenderWidget.h"

#include "AXNotificationSink.h"
#include "BackgroundPainter.h"
#include "DocumentSecurityOrigin.h"
#include "FloatRoundedRect.h"
#include "HTMLFrameOwnerElement.h"
#include "HitTestResult.h"
#include "LocalFrameViewBase.h"
#include "RenderBox.h"
#include "RenderBoxInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderElementInlines.h"
#include "RenderLayer.h"
#include "RenderLayerBacking.h"
#include "RenderLayerScrollableArea.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "RenderWidgetInlines.h"
#include "SecurityOrigin.h"
#include <wtf/Ref.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/RenderReplacedStageClients.h>

namespace WebCore {

void RenderWidget::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    ASSERT(needsLayout());

    clearNeedsLayout();
}

FloatSize RenderWidget::preferredAspectRatioAsSizeImplementation() const
{
    // Size containment suppresses intrinsic dimensions from content, but the
    // aspect ratio from the CSS aspect-ratio property is still available via the
    // base class (which doesn't query image data).
    if (shouldApplySizeOrInlineSizeContainment())
        return RenderReplaced::preferredAspectRatioAsSize();

    CheckedPtr svgRoot = embeddedSVGRoot();
    if (!svgRoot)
        return RenderReplaced::preferredAspectRatioAsSize();

    auto ratio = svgRoot->preferredAspectRatioAsSize();
    if (!isHorizontalWritingMode() && !ratio.isEmpty())
        ratio = ratio.transposedSize();

    if (style().aspectRatio().isRatio() || (style().aspectRatio().isAutoAndRatio() && ratio.isEmpty()))
        ratio = FloatSize::narrowPrecision(style().aspectRatioLogicalWidth().value, style().aspectRatioLogicalHeight().value);

    return ratio;
}

} // namespace WebCore
