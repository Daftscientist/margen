/*
 * Copyright (C) 2007, 2008 Rob Buis <buis@kde.org>
 * Copyright (C) 2007 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2007 Eric Seidel <eric@webkit.org>
 * Copyright (C) 2009 Google, Inc. All rights reserved.
 * Copyright (C) 2009 Dirk Schulze <krit@webkit.org>
 * Copyright (C) Research In Motion Limited 2009-2010. All rights reserved.
 * Copyright (C) 2018 Adobe Systems Incorporated. All rights reserved.
 * Copyright (C) 2022 Apple Inc. All rights reserved.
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
 */

// SVGRenderingContext's paint half (G5 S1A and S2A): setting up and tearing down the clip, mask, filter and opacity of a painted renderer, and rendering a subtree into a buffer.
// These are SVGRenderingContext member definitions moved here unchanged from rendering/svg/SVGRenderingContext.cpp. Only code of this half calls them, so the tree file keeps no forwarder for them.

#include "config.h"
#include "SVGRenderingContext.h"

#include <WebCore/SvgGeometryShared.h>

#include "CSSFilterRenderer.h"
#include "GraphicsContextSwitcher.h"
#include "ImageBuffer.h"
#include "LegacyRenderSVGImage.h"
#include "LegacyRenderSVGResourceClipper.h"
#include "LegacyRenderSVGResourceFilter.h"
#include "LegacyRenderSVGResourceMasker.h"
#include "LegacyRenderSVGRoot.h"
#include "LocalFrameViewBase.h"
#include "PaintInfo.h"
#include "PathOperation.h"
#include "RenderElementInlines.h"
#include "RenderObjectInlines.h"
#include "RenderLayer.h"
#include "RenderSVGText.h"
#include "RenderView.h"
#include "SVGElementTypeHelpers.h"
#include "SVGGraphicsElement.h"
#include "SVGLengthContext.h"
#include "SVGResources.h"
#include "SVGResourcesCache.h"
#include "Settings.h"
#include "StyleFilter.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include <numbers>
#include <wtf/MathExtras.h>

namespace WebCore {

static inline bool NODELETE isRenderingMaskImage(const RenderObject& object)
{
    return object.view().frameView().paintBehavior().contains(PaintBehavior::RenderingSVGClipOrMask);
}

SVGRenderingContext::SVGRenderingContext(SVGRenderingContext&& other)
    : m_renderer { other.m_renderer }
    , m_paintInfo { other.m_paintInfo }
    , m_savedContext { other.m_savedContext }
    , m_filter { other.m_filter }
    , m_filterFunctions { WTF::move(other.m_filterFunctions) }
    , m_savedPaintRect { other.m_savedPaintRect }
    , m_renderingFlags { std::exchange(other.m_renderingFlags, 0) }
    , m_pathClippingIsEntirelyWithinRendererContents { other.m_pathClippingIsEntirelyWithinRendererContents }
{
}

SVGRenderingContext::~SVGRenderingContext()
{
    // Fast path if we don't need to restore anything.
    if (!(m_renderingFlags & ActionsNeeded))
        return;

    ASSERT(m_renderer && m_paintInfo);

    if (m_filterFunctions) {
        m_filterFunctions->endDrawSourceImage(*m_savedContext, DestinationColorSpace::SRGB());
        m_paintInfo->setContext(*m_savedContext);
        m_paintInfo->rect = m_savedPaintRect;
    } else if (m_renderingFlags & EndFilterLayer) {
        ASSERT(m_filter);
        GraphicsContext* contextPtr = &m_paintInfo->context();
        m_filter->postApplyResource(*m_renderer, contextPtr, { }, nullptr, nullptr);
        m_paintInfo->setContext(*m_savedContext);
        m_paintInfo->rect = m_savedPaintRect;
    }

    if (m_renderingFlags & EndOpacityLayer)
        m_paintInfo->context().endTransparencyLayer();

    if (m_renderingFlags & RestoreGraphicsContext)
        m_paintInfo->context().restore();
}

void SVGRenderingContext::prepareToRenderSVGContent(RenderElement& renderer, PaintInfo& paintInfo, NeedsGraphicsContextSave needsGraphicsContextSave)
{
#ifndef NDEBUG
    // This function must not be called twice!
    ASSERT(!(m_renderingFlags & PrepareToRenderSVGContentWasCalled));
    m_renderingFlags |= PrepareToRenderSVGContentWasCalled;
#endif

    m_renderer = &renderer;
    m_paintInfo = &paintInfo;
    m_filter = nullptr;

    // We need to save / restore the context even if the initialization failed.
    if (needsGraphicsContextSave == SaveGraphicsContext) {
        m_paintInfo->context().save();
        m_renderingFlags |= RestoreGraphicsContext;
    }

    auto& style = m_renderer->style();

    // Setup transparency layers before setting up SVG resources!
    bool isRenderingMask = isRenderingMaskImage(*m_renderer);
    // RenderLayer takes care of root opacity.
    float opacity = (renderer.isLegacyRenderSVGRoot() || isRenderingMask) ? 1 : Style::evaluate<float>(style.opacity());
    bool hasBlendMode = style.blendMode() != BlendMode::Normal;
    bool hasIsolation = style.isolation() != Isolation::Auto;
    bool isolateMaskForBlending = false;

    if (style.hasPositionedMask()) {
        if (auto* graphicsElement = dynamicDowncast<SVGGraphicsElement>(*renderer.element()))
            isolateMaskForBlending = graphicsElement->shouldIsolateBlending();
    }

    if (!(renderer.document().settings().layerBasedSVGEngineEnabled() && is<RenderSVGText>(renderer))) {
        if (opacity < 1 || hasBlendMode || isolateMaskForBlending || hasIsolation) {
            FloatRect repaintRect = m_renderer->repaintRectInLocalCoordinates();
            m_paintInfo->context().clip(repaintRect);

            if (hasBlendMode)
                m_paintInfo->context().setCompositeOperation(m_paintInfo->context().compositeOperation(), style.blendMode());

            m_paintInfo->context().beginTransparencyLayer(opacity);

            if (hasBlendMode)
                m_paintInfo->context().setCompositeOperation(m_paintInfo->context().compositeOperation(), BlendMode::Normal);

            m_renderingFlags |= EndOpacityLayer;
        }
    }

    bool hasSimpleClip = WTF::holdsAlternative<Style::BasicShapePath>(style.clipPath()) || WTF::holdsAlternative<Style::BoxPath>(style.clipPath());
    if (hasSimpleClip && !is<LegacyRenderSVGRoot>(renderer))
        SVGRenderSupport::clipContextToCSSClippingArea(m_paintInfo->context(), renderer);

    // FIXME: Text painting under LBSE reaches this code path, since all text painting code is shared between legacy / LBSE.
    SVGResources* resources = nullptr;
    if (!renderer.document().settings().layerBasedSVGEngineEnabled())
        resources = SVGResourcesCache::cachedResourcesForRenderer(*m_renderer);

    if (!resources) {
        beginFilterFunctions();
        m_renderingFlags |= RenderingPrepared;
        return;
    }

    if (!isRenderingMask) {
        if (auto* masker = resources->masker()) {
            GraphicsContext* contextPtr = &m_paintInfo->context();
            auto result = masker->applyResource(*m_renderer, style, contextPtr, { });
            m_paintInfo->setContext(*contextPtr);
            if (!resourceWasApplied(result))
                return;
        }
    }

    auto* clipper = resources->clipper();
    if (!hasSimpleClip && clipper && !is<LegacyRenderSVGRoot>(renderer)) {
        GraphicsContext* contextPtr = &m_paintInfo->context();
        auto result = clipper->applyResource(*m_renderer, style, contextPtr, { });
        m_paintInfo->setContext(*contextPtr);
        if (!resourceWasApplied(result))
            return;

        m_pathClippingIsEntirelyWithinRendererContents = result.contains(LegacyRenderSVGResource::ApplyResult::ClipContainsRendererContent);
    }

    if (!isRenderingMask) {
        m_filter = resources->filter();
        if (m_filter && !m_filter->isIdentity()) {
            m_savedContext = &m_paintInfo->context();
            m_savedPaintRect = m_paintInfo->rect;
            // Return with false here may mean that we don't need to draw the content
            // (because it was either drawn before or empty) but we still need to apply the filter.
            m_renderingFlags |= EndFilterLayer;
            GraphicsContext* contextPtr = &m_paintInfo->context();
            auto result = m_filter->applyResource(*m_renderer, style, contextPtr, { });
            m_paintInfo->setContext(*contextPtr);
            if (!resourceWasApplied(result))
                return;

            // Since we're caching the resulting bitmap and do not invalidate it on repaint rect
            // changes, we need to paint the whole filter region. Otherwise, elements not visible
            // at the time of the initial paint (due to scrolling, window size, etc.) will never
            // be drawn.
            m_paintInfo->rect = IntRect(m_filter->drawingRegion(*m_renderer));
        } else if (!m_filter)
            beginFilterFunctions();
    }

    m_renderingFlags |= RenderingPrepared;
}

// A single url() is the element's filter resource. Everything else that `filter` can hold is drawn here: the element goes
// into a picture of its own, which the destructor draws through the filter.
void SVGRenderingContext::beginFilterFunctions()
{
    auto& filter = m_renderer->style().filter();
    if (filter.isNone() || filter.isReferenceFilter())
        return;

    // The layer of the root has its filter. The other elements have a layer only in the layer-based SVG engine.
    if (m_renderer->isLegacyRenderSVGRoot() || isRenderingMaskImage(*m_renderer) || m_renderer->settings().layerBasedSVGEngineEnabled())
        return;

    auto sourceRect = m_renderer->strokeBoundingBox();
    auto absoluteTransform = calculateTransformationToOutermostCoordinateSystem(*m_renderer);
    if (sourceRect.isEmpty() || !absoluteTransform.isInvertible())
        return;

    FloatSize scale(absoluteTransform.xScale(), absoluteTransform.yScale());
    ImageBuffer::sizeNeedsClamping(sourceRect.size(), scale);

    auto referenceBox = m_renderer->objectBoundingBox();
    auto outsets = CSSFilterRenderer::calculateOutsets(*m_renderer, filter, referenceBox);
    auto filterRegion = sourceRect;
    filterRegion.expand({ static_cast<float>(outsets.top()), static_cast<float>(outsets.right()), static_cast<float>(outsets.bottom()), static_cast<float>(outsets.left()) });

    auto& context = m_paintInfo->context();
    RefPtr filterRenderer = CSSFilterRenderer::create(*m_renderer, filter, { .referenceBox = referenceBox, .filterRegion = filterRegion, .scale = scale }, m_renderer->viewHost().preferredFilterRenderingModes(context), { }, context);
    if (!filterRenderer)
        return;

    m_filterFunctions = GraphicsContextSwitcher::create(context, sourceRect, DestinationColorSpace::SRGB(), WTF::move(filterRenderer));
    m_savedContext = &context;
    m_savedPaintRect = m_paintInfo->rect;
    m_renderingFlags |= EndFilterLayer;
    m_filterFunctions->beginDrawSourceImage(context);
    m_paintInfo->setContext(*m_filterFunctions->drawingContext(context));
    // The filter can bring a part of the element into view that is not in the painted rectangle.
    m_paintInfo->rect = enclosingIntRect(sourceRect);
}

void SVGRenderingContext::renderSubtreeToContext(GraphicsContext& context, RenderElement& item, const AffineTransform& subtreeContentTransformation)
{
    // Rendering into a buffer implies we're being used for masking, clipping, patterns or filters. In each of these
    // cases we don't want to paint the selection.
    PaintInfo info(context, LayoutRect::infiniteRect(), PaintPhase::Foreground, PaintBehavior::SkipSelectionHighlight);

    AffineTransform& contentTransformation = currentContentTransformation();
    AffineTransform savedContentTransformation = contentTransformation;
    contentTransformation = subtreeContentTransformation * contentTransformation;

    ASSERT(!item.needsLayout());
    item.paint(info, { });

    contentTransformation = savedContentTransformation;
}

void SVGRenderingContext::clipToImageBuffer(GraphicsContext& context, const FloatRect& targetRect, const FloatSize& scale, StageOwnedPtr<ImageBuffer>& imageBuffer, bool safeToClear)
{
    if (!imageBuffer)
        return;

    AffineTransform absoluteTransform;
    absoluteTransform.scale(scale.width(), scale.height());

    auto absoluteTargetRect = calculateImageBufferRect(targetRect, absoluteTransform);

    // The mask image has been created in the absolute coordinate space, as the image should not be scaled.
    // So the actual masking process has to be done in the absolute coordinate space as well.
    context.concatCTM(valueOrDefault(absoluteTransform.inverse()));
    context.clipToImageBuffer(*imageBuffer, absoluteTargetRect);
    context.concatCTM(absoluteTransform);

    // When nesting resources, with objectBoundingBox as content unit types, there's no use in caching the
    // resulting image buffer as the parent resource already caches the result.
    if (safeToClear && !currentContentTransformation().isIdentity())
        imageBuffer = nullptr;
}

bool SVGRenderingContext::bufferForeground(StageOwnedPtr<ImageBuffer>& imageBuffer)
{
    ASSERT(m_paintInfo);
    ASSERT(is<LegacyRenderSVGImage>(*m_renderer));
    FloatRect boundingBox = m_renderer->objectBoundingBox();

    // Invalidate an existing buffer if the scale is not correct.
    if (imageBuffer) {
        AffineTransform transform = m_paintInfo->context().getCTM(GraphicsContext::DefinitelyIncludeDeviceScale);
        IntSize expandedBoundingBox = expandedIntSize(boundingBox.size());
        IntSize bufferSize(static_cast<int>(ceil(expandedBoundingBox.width() * transform.xScale())), static_cast<int>(ceil(expandedBoundingBox.height() * transform.yScale())));
        if (bufferSize != imageBuffer->backendSize())
            imageBuffer = nullptr;
    }

    // Create a new buffer and paint the foreground into it.
    if (!imageBuffer) {
        imageBuffer = m_paintInfo->context().createAlignedImageBuffer(expandedIntSize(boundingBox.size()));
        if (!imageBuffer)
            return false;
    }

    GraphicsContext& bufferedRenderingContext = imageBuffer->context();
    bufferedRenderingContext.translate(-boundingBox.location());
    PaintInfo bufferedInfo(*m_paintInfo);
    bufferedInfo.setContext(bufferedRenderingContext);
    downcast<LegacyRenderSVGImage>(*m_renderer).paintForeground(bufferedInfo);

    m_paintInfo->context().drawImageBuffer(*imageBuffer, boundingBox);
    return true;
}

} // namespace WebCore
