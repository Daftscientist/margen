/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2000 Dirk Mueller (mueller@kde.org)
 *           (C) 2006 Allan Sandfeld Jensen (kde@carewolf.com)
 *           (C) 2006 Samuel Weinig (sam.weinig@gmail.com)
 * Copyright (C) 2003-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2010 Google Inc. All rights reserved.
 * Copyright (C) Research In Motion Limited 2011-2012. All rights reserved.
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

// RenderImage's layout half (G5 E): the image's layout and replaced sizes.
// These are RenderImage member definitions moved here unchanged from rendering/RenderImage.cpp. The members it forwards are defined
// here as RenderImage::<name>Implementation and reached through IntegratedRenderReplacedLayout; the ones only layout code calls keep
// their names.

#include "config.h"
#include "RenderImage.h"

#include "AXNotificationSink.h"
#include "BitmapImage.h"
#include "CachedImage.h"
#include "CachedImageRendererInputs.h"
#include "FontCache.h"
#include "FontCascadeInlines.h"
#include "DocumentEditing.h"
#include "GeometryUtilities.h"
#include "GraphicsContext.h"
#include "HTMLAreaElement.h"
#include "HTMLImageElement.h"
#include "HTMLInputElement.h"
#include "HTMLMapElement.h"
#include "HTMLNames.h"
#include "HitTestResult.h"
#include "ImageOverlay.h"
#include "InlineIteratorBoxInlines.h"
#include "InlineIteratorInlineBox.h"
#include "InlineIteratorLineBox.h"
#include "LineSelection.h"
#include "LogicalSelectionOffsetCachesInlines.h"
#include "PaintInfo.h"
#include "PlatformRenderTheme.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderChildIterator.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderFragmentedFlow.h"
#include "RenderImageResource.h"
#include "RenderObjectInlines.h"
#include "RenderTheme.h"
#include "RenderView.h"
#include "SVGElementTypeHelpers.h"
#include "SVGSVGElement.h"
#include "SelectionGeometry.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+InitialInlines.h"
#include "TextPainter.h"
#include <wtf/StackStats.h>
#include <wtf/TypeCasts.h>
#include <wtf/TZoneMallocInlines.h>
#if ENABLE(MULTI_REPRESENTATION_HEIC)
#include "MultiRepresentationHEICMetrics.h"
#endif
#if USE(CG)
#include "PDFDocumentImage.h"
#endif
#if ENABLE(SPATIAL_IMAGE_CONTROLS)
#include "SpatialImageControls.h"
#endif
#include <WebCore/RenderReplacedStageClients.h>

namespace WebCore {

using namespace HTMLNames;

LayoutUnit RenderImage::computeReplacedLogicalWidthImplementation(IsComputingIntrinsicSize isComputingIntrinsicSize) const
{
    if (shouldCollapseToEmpty())
        return { };
    return RenderReplaced::computeReplacedLogicalWidth(isComputingIntrinsicSize);
}

LayoutUnit RenderImage::computeReplacedLogicalHeightImplementation(std::optional<LayoutUnit> estimatedUsedWidth) const
{
    if (shouldCollapseToEmpty())
        return { };
    return RenderReplaced::computeReplacedLogicalHeight(estimatedUsedWidth);
}

void RenderImage::layoutImplementation()
{
    // Recomputing overflow is required only when child content is present.
    if (needsSimplifiedNormalFlowLayoutOnly() && !hasShadowContent()) {
        clearNeedsLayout();
        return;
    }

    StackStats::LayoutCheckPoint layoutCheckPoint;

    LayoutSize oldSize = contentBoxRect().size();
    RenderReplaced::layout();

    updateInnerContentRect();

    if (hasShadowContent())
        layoutShadowContent(oldSize);

    if (contentBoxRect().size().width() == oldSize.width())
        return;

    // https://html.spec.whatwg.org/multipage/images.html#relevant-mutations
    // "If the element allows auto-sizes: ... its concrete object size width changes"
    if (RefPtr imageElement = dynamicDowncast<HTMLImageElement>(element())) {
        if (imageElement->hasAutoSizes() && imageElement->isLazyLoadable())
            imageElement->scheduleAutoSizesResolution();
    }
}

FloatSize RenderImage::preferredAspectRatioAsSizeImplementation() const
{
    // Size containment suppresses intrinsic dimensions from content, but the
    // aspect ratio from the CSS aspect-ratio property is still available via the
    // base class (which doesn't query image data).
    if (shouldApplySizeOrInlineSizeContainment())
        return RenderReplaced::preferredAspectRatioAsSize();

    // Don't compute an intrinsic ratio to preserve historical WebKit behavior if we're painting alt text and/or a broken image.
    if (shouldDisplayBrokenImageIcon()) {
        if (style().aspectRatio().isAutoAndRatio() && !isShowingAltText())
            return FloatSize::narrowPrecision(style().aspectRatioLogicalWidth().value, style().aspectRatioLogicalHeight().value);
        return { 1.0, 1.0 };
    }

    if (CheckedPtr svgRoot = embeddedSVGRoot()) {
        auto ratio = svgRoot->preferredAspectRatioAsSize();
        if (!isHorizontalWritingMode() && !ratio.isEmpty())
            ratio = ratio.transposedSize();

        if (style().aspectRatio().isRatio() || (style().aspectRatio().isAutoAndRatio() && ratio.isEmpty()))
            ratio = FloatSize::narrowPrecision(style().aspectRatioLogicalWidth().value, style().aspectRatioLogicalHeight().value);

        return ratio;
    }

    return RenderReplaced::preferredAspectRatioAsSize();
}

} // namespace WebCore
