/*
 * Copyright (C) 2006-2024 Apple Inc. All rights reserved.
 * Copyright (C) 2013-2014 Google Inc. All rights reserved.
 * Copyright (C) 2019 Adobe. All rights reserved.
 * Copyright (c) 2020, 2021, 2022, 2026 Igalia S.L.
 *
 * Portions are Copyright (C) 1998 Netscape Communications Corporation.
 *
 * Other contributors:
 *   Robert O'Callahan <roc+@cs.cmu.edu>
 *   David Baron <dbaron@fas.harvard.edu>
 *   Christian Biesinger <cbiesinger@web.de>
 *   Randall Jesup <rjesup@wgate.com>
 *   Roland Mainz <roland.mainz@informatik.med.uni-giessen.de>
 *   Josh Soref <timeless@mac.com>
 *   Boris Zbarsky <bzbarsky@mit.edu>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Alternatively, the contents of this file may be used under the terms
 * of either the Mozilla Public License Version 1.1, found at
 * http://www.mozilla.org/MPL/ (the "MPL") or the GNU General Public
 * License Version 2.0, found at http://www.fsf.org/copyleft/gpl.html
 * (the "GPL"), in which case the provisions of the MPL or the GPL are
 * applicable instead of those above.  If you wish to allow use of your
 * version of this file only under the terms of one of those two
 * licenses (the MPL or the GPL) and not to allow others to use your
 * version of this file under the LGPL, indicate your decision by
 * deletingthe provisions above and replace them with the notice and
 * other provisions required by the MPL or the GPL, as the case may be.
 * If you do not delete the provisions above, a recipient may use your
 * version of this file under any of the LGPL, the MPL or the GPL.
 */

// RenderLayer's compositing half (G5 H): creating and destroying the layer's backing, the compositor's
// removal and content notifications, backing repaints, and the facts the compositor asks a layer for
// (whether it can render 3D transforms, composites its clip path, has a composited mask, holds only a
// bitmap). Compositing (RenderLayerBacking, RenderLayerCompositor) has no crate owner yet and is its own
// stage, not paint. These are RenderLayer member definitions moved here unchanged from
// rendering/RenderLayer.cpp, which keeps the layer tree and its stored state (including the backing it
// owns). The members RenderLayer.cpp forwards are defined here as RenderLayer::<name>Implementation and
// reached through IntegratedRenderLayerCompositing (end of file); the others keep their names.

#include "config.h"
#include "RenderLayer.h"

#include "AccessibilityRegionContext.h"
#include "BitmapImage.h"
#include "BorderShape.h"
#include "BoxLayoutShape.h"
#include "CSSFilterRenderer.h"
#include "CSSPropertyNames.h"
#include "ContainerNodeInlines.h"
#include "DebugOverlayRegions.h"
#include "Document.h"
#include "DocumentInteraction.h"
#include "DocumentMarkerController.h"
#include "Element.h"
#include "ElementInlines.h"
#include "FEColorMatrix.h"
#include "FEMerge.h"
#include "FloatConversion.h"
#include "FloatPoint3D.h"
#include "FloatRect.h"
#include "FloatRoundedRect.h"
#include "Gradient.h"
#include "GraphicsContext.h"
#include "GraphicsLayer.h"
#include "HTMLFormControlElement.h"
#include "HTMLFrameOwnerElement.h"
#include "HTMLNames.h"
#include "HitTestRequest.h"
#include "HitTestResult.h"
#include "HitTestingTransformState.h"
#include "ImageDocument.h"
#include "LegacyRenderSVGForeignObject.h"
#include "LegacyRenderSVGImage.h"
#include "LegacyRenderSVGResourceClipper.h"
#include "LegacyRenderSVGRoot.h"
#include "LocalFrameViewBase.h"
#include "Logging.h"
#include "NodeRendererInlines.h"
#include "OverlapTestRequestClient.h"
#include "PlatformMouseEvent.h"
#include "ReferencedSVGResources.h"
#include "RenderAncestorIterator.h"
#include "RenderBoxInlines.h"
#include "RenderDescendantIterator.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderFragmentContainer.h"
#include "RenderFragmentedFlow.h"
#include "RenderImage.h"
#include "RenderInline.h"
#include "RenderIterator.h"
#include "RenderLayerBacking.h"
#include "RenderLayerCompositor.h"
#include "RenderLayerFilters.h"
#include "RenderLayerInlines.h"
#include "RenderLayerModelObjectInlines.h"
#include "RenderLayerSVGAdditionsInlines.h"
#include "RenderLayerScrollableArea.h"
#include "RenderMultiColumnFlow.h"
#include "RenderObjectInlines.h"
#include "RenderReplica.h"
#include "RenderSVGForeignObject.h"
#include "RenderSVGHiddenContainer.h"
#include "RenderSVGInline.h"
#include "RenderSVGModelObject.h"
#include "RenderSVGResourceClipper.h"
#include "RenderSVGResourceContainer.h"
#include "RenderSVGRoot.h"
#include "RenderSVGText.h"
#include "RenderSVGViewportContainer.h"
#include "RenderScrollbar.h"
#include "RenderScrollbarPart.h"
#include "RenderTableCell.h"
#include "RenderTableRow.h"
#include "RenderText.h"
#include "RenderTheme.h"
#include "RenderTreeAsText.h"
#include "RenderTreeMutationDisallowedScope.h"
#include "RenderView.h"
#include "SVGClipPathElement.h"
#include "SVGFilterElement.h"
#include "SVGNames.h"
#include "ScrollAnimator.h"
#include "ScrollSnapOffsetsInfo.h"
#include "Scrollbar.h"
#include "ScrollbarTheme.h"
#include "ScrollbarUpdateScope.h"
#include "ScrollingNodeRegistry.h"
#include "Settings.h"
#include "ShadowRoot.h"
#include "SourceGraphic.h"
#include "StyleAnimationCoordinator.h"
#include "StyleAttributeMutationScope.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleProperties.h"
#include "StyleResolver.h"
#include "StyleScaleTransformFunction.h"
#include "StyleTransformResolver.h"
#include "StyleTranslateTransformFunction.h"
#include "Styleable.h"
#include "StyleableRenderAdapter.h"
#include "TransformOperationData.h"
#include "TransformPaintScope.h"
#include "TransformationMatrix.h"
#include "ViewTransition.h"
#include <WebCore/RenderLayerStageClients.h>
#include <ranges>
#include <stdio.h>
#include <wtf/HexNumber.h>
#include <wtf/MonotonicTime.h>
#include <wtf/StdLibExtras.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/CString.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/TextStream.h>

namespace WebCore {

using namespace HTMLNames;

bool RenderLayer::willCompositeClipPathImplementation() const
{
    if (!isComposited())
        return false;

    if (!renderer().hasClipPath())
        return false;

    if (renderer().hasMask())
        return false;

    return GraphicsLayer::supportsLayerType(GraphicsLayer::Type::Shape);
}

void RenderLayer::removeSelfFromCompositorImplementation()
{
    if (parent())
        compositor().layerWillBeRemoved(*parent(), *this);
    clearBacking({ });
}

void RenderLayer::removeDescendantsFromCompositorImplementation()
{
    for (RenderLayer* child = firstChild(); child; child = child->nextSibling()) {
        child->removeSelfFromCompositor();
        child->removeDescendantsFromCompositor();
    }
}

void RenderLayer::contentChangedImplementation(ContentChangeType changeType, const std::optional<FloatRect>& dirtyRect)
{
    if (changeType == ContentChangeType::Canvas || changeType == ContentChangeType::Video || changeType == ContentChangeType::FullScreen || changeType == ContentChangeType::Model || changeType == ContentChangeType::HDRImage) {
        setNeedsPostLayoutCompositingUpdate();
        setNeedsCompositingConfigurationUpdate();
    }

    if (auto* backing = this->backing())
        backing->contentChanged(changeType, dirtyRect);
}

bool RenderLayer::canRender3DTransformsImplementation() const
{
    // With or without a compositor: the painters place, sort and project layers themselves (RenderLayerPaint.cpp).
    return true;
}

void RenderLayer::disconnectFromBackingProviderLayerImplementation(OptionSet<UpdateBackingSharingFlags> flags)
{
    if (!m_backingProviderLayer)
        return;
    
    ASSERT(m_backingProviderLayer->isComposited());
    if (m_backingProviderLayer->isComposited())
        m_backingProviderLayer->backing()->removeBackingSharingLayer(*this, flags);
}

RenderLayerBacking* RenderLayer::ensureBackingImplementation()
{
    if (!m_backing) {
        m_backing = makeUnique<RenderLayerBacking>(*this);
        compositor().layerBecameComposited(*this);

        updateFilterPaintingStrategy();
    }
    return m_backing.get();
}

void RenderLayer::clearBackingImplementation(OptionSet<UpdateBackingSharingFlags> flags, bool layerBeingDestroyed)
{
    if (!m_backing)
        return;

    if (!renderer().renderTreeBeingDestroyed())
        compositor().layerBecameNonComposited(*this);
    
    m_backing->willBeDestroyed(flags);
    m_backing = nullptr;

    if (!layerBeingDestroyed)
        updateFilterPaintingStrategy();
}

bool RenderLayer::hasCompositedMaskImplementation() const
{
    return m_backing && m_backing->hasMaskLayer();
}

void RenderLayer::setBackingNeedsRepaintImplementation(GraphicsLayer::ShouldClipToLayer shouldClip)
{
    ASSERT(isComposited());
    if (backing()->paintsIntoWindow()) {
        // If we're trying to repaint the placeholder document layer, propagate the
        // repaint to the native view system.
        renderer().view().repaintViewRectangle(absoluteBoundingBox());
    } else
        backing()->setContentsNeedDisplay(shouldClip);
}

void RenderLayer::setBackingNeedsRepaintInRectImplementation(const LayoutRect& r, GraphicsLayerShouldClipToLayer shouldClip)
{
    // https://bugs.webkit.org/show_bug.cgi?id=61159 describes an unreproducible crash here,
    // so assert but check that the layer is composited.
    ASSERT(isComposited());
    if (!isComposited() || backing()->paintsIntoWindow()) {
        // If we're trying to repaint the placeholder document layer, propagate the
        // repaint to the native view system.
        LayoutRect absRect(r);
        absRect.move(offsetFromAncestor(root()));

        renderer().view().repaintViewRectangle(absRect);
    } else
        backing()->setContentsNeedDisplayInRect(r, shouldClip);
}

#if ENABLE(RE_DYNAMIC_CONTENT_SCALING)
bool RenderLayer::allowsDynamicContentScalingImplementation() const
{
    if (isBitmapOnly())
        return false;

    return true;
}
#endif

bool RenderLayer::isBitmapOnlyImplementation() const
{
    if (hasVisibleBoxDecorationsOrBackground())
        return false;

    if (CheckedPtr imageRenderer = dynamicDowncast<RenderImage>(renderer())) {
        if (auto* cachedImage = imageRenderer->cachedImage()) {
            if (!cachedImage->hasImage())
                return false;
            return is<BitmapImage>(cachedImage->imageForRenderer(imageRenderer.get()));
        }
        return false;
    }

    return false;
}

void RenderLayer::simulateFrequentPaint()
{
    m_paintFrequencyTracker.track(viewHost().lastRenderingUpdateTimestamp());
}

void RenderLayer::purgeFrontBufferForTesting()
{
    if (backing())
        backing()->purgeFrontBufferForTesting();
}

void RenderLayer::purgeBackBufferForTesting()
{
    if (backing())
        backing()->purgeBackBufferForTesting();
}

void RenderLayer::markFrontBufferVolatileForTesting()
{
    if (backing())
        backing()->markFrontBufferVolatileForTesting();
}

class IntegratedRenderLayerCompositing final : public RenderLayerCompositingClient, public RefCounted<IntegratedRenderLayerCompositing> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the layers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    RenderLayerBacking* ensureBacking(RenderLayer& layer) final { return layer.ensureBackingImplementation(); }
    void clearBacking(RenderLayer& layer, OptionSet<UpdateBackingSharingFlags> flags, bool layerBeingDestroyed) final { layer.clearBackingImplementation(flags, layerBeingDestroyed); }
    void removeSelfFromCompositor(RenderLayer& layer) final { layer.removeSelfFromCompositorImplementation(); }
    void removeDescendantsFromCompositor(RenderLayer& layer) final { layer.removeDescendantsFromCompositorImplementation(); }
    void disconnectFromBackingProviderLayer(RenderLayer& layer, OptionSet<UpdateBackingSharingFlags> flags) final { layer.disconnectFromBackingProviderLayerImplementation(flags); }
    void contentChanged(RenderLayer& layer, ContentChangeType changeType, const std::optional<FloatRect>& dirtyRect) final { layer.contentChangedImplementation(changeType, dirtyRect); }
    void setBackingNeedsRepaint(RenderLayer& layer, GraphicsLayerShouldClipToLayer shouldClip) final { layer.setBackingNeedsRepaintImplementation(shouldClip); }
    void setBackingNeedsRepaintInRect(RenderLayer& layer, const LayoutRect& rect, GraphicsLayerShouldClipToLayer shouldClip) final { layer.setBackingNeedsRepaintInRectImplementation(rect, shouldClip); }
    bool canRender3DTransforms(const RenderLayer& layer) final { return layer.canRender3DTransformsImplementation(); }
    bool willCompositeClipPath(const RenderLayer& layer) final { return layer.willCompositeClipPathImplementation(); }
    bool hasCompositedMask(const RenderLayer& layer) final { return layer.hasCompositedMaskImplementation(); }
    bool isBitmapOnly(const RenderLayer& layer) final { return layer.isBitmapOnlyImplementation(); }
#if ENABLE(RE_DYNAMIC_CONTENT_SCALING)
    bool allowsDynamicContentScaling(const RenderLayer& layer) final { return layer.allowsDynamicContentScalingImplementation(); }
#endif
};

// Compositing is its own stage, but its family is gated on the paint service: the integrated engine
// installs no RenderCompositingClient (it composites nothing, the CPU path), and a compositor needs the
// paint service of the same context (DECISIONS.md, G5 B2 and G5 H).
void installRenderLayerCompositingFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderLayerCompositingClient>(adoptRef(*new IntegratedRenderLayerCompositing), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
