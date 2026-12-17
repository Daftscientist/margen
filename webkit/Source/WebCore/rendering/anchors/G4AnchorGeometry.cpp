/*
 * Copyright (C) 2024-2025 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "G4AnchorGeometry.h"
#include "Document.h"
#include "Element.h"
#include "FrameViewHost.h"
#include "LocalFrameViewBase.h"
#include "NodeRenderStyle.h"
#include "PositionedLayoutConstraints.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderFragmentedFlow.h"
#include "RenderInline.h"
#include "RenderLayer.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleDocumentScope.h"
#include "StyleableRenderAdapter.h"

namespace WebCore {

static bool isFixed(const RenderBoxModelObject& box)
{
    return box.layer() && box.layer()->behavesAsFixed();
}

static LayoutRect boxBoundingBoxInContainer(const RenderBoxModelObject& box, const RenderLayerModelObject& container)
{
    bool wasFixed = false;
    // FIXME: figure out if OverscrollClamp is still needed.
    auto boxQuadInContainer = box.localToContainerQuad(FloatQuad { box.borderBoundingBox() }, &container, { MapCoordinatesMode::UseTransforms, MapCoordinatesMode::ClampOverscroll }, &wasFixed);
    LayoutRect boundingBox { boxQuadInContainer.boundingBox() };

    if (CheckedPtr view = box.document().frameView(); wasFixed && view) {
        // Undo the scrolling transform applied by RenderView when the box is fixed positioned.
        boundingBox.moveBy(-view->host().scrollPositionRespectingCustomFixedPosition());
    }

    if (CheckedPtr descendantInline = dynamicDowncast<RenderInline>(&box)) {
        // RenderInline objects do not automatically account for their offset above,
        // so we incorporate this offset here.
        boundingBox.moveBy(descendantInline->linesBoundingBox().location());
    }
    if (box.containingBlock() == container.containingBlock()) {
        // Account for 'position: relative' inline containing blocks by shifting back down into them.
        if (CheckedPtr ancestorInline = dynamicDowncast<RenderInline>(&container))
            boundingBox.moveBy(-ancestorInline->firstInlineBoxTopLeft()); // FIXME: Handle RTL.
    }

    if (auto ancestorBox = dynamicDowncast<RenderBox>(container)) // Zero out containing block scroll position.
        boundingBox.moveBy(ancestorBox->constrainedScrollPosition());

    return boundingBox;
}

static LayoutRect boundingRectForFragmentedAnchor(const RenderBoxModelObject& anchorBox, const RenderLayerModelObject& containingBlock, const RenderFragmentedFlow& fragmentedFlow)
{
    // Compute the bounding box of the fragments.
    // Location is relative to the fragmented flow.
    CheckedPtr anchorRenderBox = dynamicDowncast<RenderBox>(&anchorBox);
    if (!anchorRenderBox)
        anchorRenderBox = anchorBox.containingBlock();

    LayoutPoint offsetRelativeToFragmentedFlow = fragmentedFlow.mapFromLocalToFragmentedFlow(anchorRenderBox.get(), { }).location();
    auto unfragmentedBorderBox = anchorBox.borderBoundingBox();
    unfragmentedBorderBox.moveBy(offsetRelativeToFragmentedFlow);
    fragmentedFlow.flipForWritingMode(unfragmentedBorderBox); // Convert to RenderLayer coords.

    auto fragmentsBoundingBox = fragmentedFlow.fragmentsBoundingBox(unfragmentedBorderBox);
    fragmentedFlow.flipForWritingMode(fragmentsBoundingBox); // Convert to RenderBox coords.

    // Now convert to physical coordinates (top/left origin) and walk up.
    // RenderFragmentedFlow doesn't have a usable frame rect, so use its container's content rect.
    CheckedPtr fragmentedFlowContainer = fragmentedFlow.containingBlock();
    if (!fragmentedFlowContainer) {
        ASSERT_NOT_REACHED();
        return fragmentsBoundingBox;
    }
    auto fragmentedFlowRect = fragmentedFlowContainer->contentBoxRect();
    if (fragmentedFlow.writingMode().isBlockFlipped()) {
        if (fragmentedFlow.writingMode().isHorizontal())
            fragmentsBoundingBox.setY(fragmentedFlowRect.height() - fragmentsBoundingBox.maxY());
        else
            fragmentsBoundingBox.setX(fragmentedFlowRect.width() - fragmentsBoundingBox.maxX());
    }
    fragmentsBoundingBox.moveBy(fragmentedFlowRect.location());

    // Change the location to be relative to the anchor's containing block.
    if (fragmentedFlowContainer.get() != &containingBlock) {
        auto fragmentedFlowContainerInContainingBlock = boxBoundingBoxInContainer(*fragmentedFlowContainer, containingBlock);
        fragmentsBoundingBox.moveBy(fragmentedFlowContainerInContainingBlock.location());
    }

    return fragmentsBoundingBox;
}

// This computes the top left location, physical width, and physical height of the specified
// anchor element. The location is computed relative to the specified containing block.
LayoutRect G4AnchorGeometry::computeAnchorRectRelativeToContainingBlock(CheckedRef<const RenderBoxModelObject> anchor, const RenderLayerModelObject& containingBlock, const RenderBox& anchoredBox)
{
    // Fragmented flows are a little tricky to deal with. One example of a fragmented
    // flow is a block anchor element that is "fragmented" or split across multiple columns
    // as a result of multi-column layout. In this case, we need to compute "the axis-aligned
    // bounding rectangle of the fragments' border boxes" and make that our anchorHeight/Width.
    // We also need to adjust the anchor's top left location to match that of the bounding box
    // instead of the first fragment.
    if (CheckedPtr fragmentedFlow = anchor->enclosingFragmentedFlow();
        fragmentedFlow && fragmentedFlow->isDescendantOf(&containingBlock))
        return boundingRectForFragmentedAnchor(anchor, containingBlock, *fragmentedFlow);

    auto anchorBox = boxBoundingBoxInContainer(anchor, containingBlock);

    // Handle fixed positioning x scrolling anchor or vice versa.
    if (&containingBlock == &containingBlock.view()) {
        bool anchoredFixed = isFixed(anchoredBox);
        bool anchorFixed = isFixed(anchor);
        if (CheckedPtr view = anchor->document().frameView(); anchoredFixed != anchorFixed && view) {
            auto offset = view->constrainedScrollPosition(ScrollPosition(view->host().scrollPositionRespectingCustomFixedPosition()));
            if (anchoredFixed)
                anchorBox.moveBy(-offset);
            else
                anchorBox.moveBy(offset);
        }
    }

    if (CheckedPtr containingBox = dynamicDowncast<RenderBox>(containingBlock)) {
        if (containingBox->shouldPlaceVerticalScrollbarOnLeft())
            anchorBox.move(-containingBox->verticalScrollbarWidth(), 0);
    }

    return anchorBox;
}

namespace Style {

namespace {

class AnchorPositionedToAnchorMapState final : public AnchorPositioningState {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(AnchorPositionedToAnchorMapState);
public:
    void removeElementsWithoutAnchors() final
    {
        map.removeIf([](auto& elementAndState) {
            return elementAndState.value.anchors.isEmpty();
        });
    }

    AnchorPositionedToAnchorMap map;
};

} // namespace

AnchorPositionedToAnchorMap& anchorPositionedToAnchorMap(Document& document)
{
    auto& scope = documentScope(document);
    if (!scope.anchorPositioningState())
        scope.setAnchorPositioningState(makeUnique<AnchorPositionedToAnchorMapState>());
    // Only this file stores an anchor positioning state.
    return static_cast<AnchorPositionedToAnchorMapState&>(*scope.anchorPositioningState()).map;
}

} // namespace Style

auto G4AnchorGeometry::makeAnchorPositionedForAnchorMap(Style::AnchorPositionedToAnchorMap& toAnchorMap) -> Style::AnchorToAnchorPositionedMap
{
    Style::AnchorToAnchorPositionedMap map;

    for (auto& [weakStyleable, anchors] : toAnchorMap) {
        auto styleable = weakStyleable.styleable();
        if (!styleable)
            continue;

        for (auto& anchor : anchors.anchors) {
            if (!anchor.renderer)
                continue;

            // FIXME: change Style::AnchorToAnchorPositionedMap to use Styleable instead.
            RefPtr element = &styleable->element;
            if (styleable->pseudoElementIdentifier)
                element = element->pseudoElementIfExists(*styleable->pseudoElementIdentifier);
            if (!element)
                continue;

            map.ensure(*anchor.renderer, [&] {
                return Vector<Ref<Element>> { };
            }).iterator->value.append(*element);
        }
    }
    return map;
}

bool G4AnchorGeometry::overflowsInsetModifiedContainingBlock(const RenderBox& anchoredBox)
{
    if (!anchoredBox.isOutOfFlowPositioned())
        return false;

    auto inlineConstraints = PositionedLayoutConstraints { anchoredBox, LogicalBoxAxis::Inline };
    auto blockConstraints = PositionedLayoutConstraints { anchoredBox, LogicalBoxAxis::Block };
    inlineConstraints.computeInsets();
    blockConstraints.computeInsets();

    auto anchorInlineSize = anchoredBox.logicalWidth() + anchoredBox.marginStart() + anchoredBox.marginEnd();
    auto anchorBlockSize = anchoredBox.logicalHeight() + anchoredBox.marginBefore() + anchoredBox.marginAfter();

    return inlineConstraints.insetModifiedContainingSize() < anchorInlineSize
        || blockConstraints.insetModifiedContainingSize() < anchorBlockSize;
}

bool G4AnchorGeometry::isDefaultAnchorInvisibleOrClippedByInterveningBoxes(const RenderBox& anchoredBox)
{
    CheckedPtr defaultAnchor = defaultAnchorForBox(anchoredBox);
    if (!defaultAnchor)
        return false;

    if (defaultAnchor->style().usedVisibility() == Visibility::Hidden)
        return true;

    CheckedPtr anchorBox = dynamicDowncast<RenderBox>(*defaultAnchor);

    // https://drafts.csswg.org/css-anchor-position-1/#position-visibility
    // "An anchor box anchor is clipped by intervening boxes relative to a positioned box abspos relying on it if anchor’s ink overflow
    // rectangle is fully clipped by a box which is an ancestor of anchor but a descendant of abspos’s containing block."

    auto localAnchorRect = [&] {
        if (anchorBox)
            return anchorBox->visualOverflowRect();
        return downcast<RenderInline>(*defaultAnchor).linesVisualOverflowBoundingBox();
    }();
    auto* anchoredContainingBlock = anchoredBox.container();

    auto anchorRect = defaultAnchor->localToAbsoluteQuad(FloatQuad { localAnchorRect }).boundingBox();

    for (auto* anchorAncestor = defaultAnchor->container(); anchorAncestor && anchorAncestor != anchoredContainingBlock; anchorAncestor = anchorAncestor->container()) {
        if (!anchorAncestor->hasNonVisibleOverflow())
            continue;
        auto* clipAncestor = dynamicDowncast<RenderBox>(*anchorAncestor);
        if (!clipAncestor)
            continue;
        auto localClipRect = clipAncestor->overflowClipRect({ });
        auto clipRect = clipAncestor->localToAbsoluteQuad(FloatQuad { localClipRect }).boundingBox();
        if (!clipRect.intersects(anchorRect))
            return true;
    }

    if (anchorBox) {
        // Test for chained anchors.
        if (isDefaultAnchorInvisibleOrClippedByInterveningBoxes(*anchorBox))
            return true;
    }

    return false;
}

CheckedPtr<RenderBoxModelObject> G4AnchorGeometry::defaultAnchorForBox(const RenderBox& box)
{
    if (!box.element())
        return nullptr;

    auto styleable = StyleableRenderAdapter::fromRenderer(box);
    if (!styleable)
        return nullptr;

    auto& anchorPositionedMap = Style::anchorPositionedToAnchorMap(box.document());
    auto it = anchorPositionedMap.find(*styleable);
    if (it == anchorPositionedMap.end())
        return nullptr;
    auto& anchors = it->value;

    if (!anchors.allAnchorsPositioned)
        return nullptr;

    auto anchorName = Style::ResolvedScopedName::createFromScopedName(protect(styleable->element), Style::AnchorPositionEvaluator::defaultAnchorName(box.style()));

    for (auto& anchor : anchors.anchors) {
        if (anchorName == anchor.name)
            return anchor.renderer.get();
    }
    return nullptr;
}


} // namespace WebCore
