/*
 * Copyright (C) 2004 Zack Rusin <zack@kde.org>
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2007 Alexey Proskuryakov <ap@webkit.org>
 * Copyright (C) 2007 Nicholas Shanks <webkit@nickshanks.com>
 * Copyright (C) 2011 Sencha, Inc. All rights reserved.
 * Copyright (C) 2013 Adobe Systems Incorporated. All rights reserved.
 * Copyright (C) 2025-2026 Samuel Weinig <sam@webkit.org>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once
#include "StyleExtractorCustom.h"
#include <WebCore/G4AnchorGeometry.h>
#include "RenderBlock.h"
#include "RenderBoxInlines.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderGrid.h"
#include "RenderInline.h"
#include "RenderSVGModelObject.h"
#include "SVGElement.h"
#include "SVGLengthContext.h"
#include "StyleTransformResolver.h"

namespace WebCore::StyleCompose {
using namespace Style;
struct UsedValueState : ExtractorState {
    const RenderElement* renderer;
    Ref<Element> element;
};
class UsedValueCustom {
public:
    static Ref<CSSValue> extractTransform(UsedValueState&);
    static void extractTransformSerialization(UsedValueState&, StringBuilder&, const CSS::SerializationContext&);
};
template<CSSPropertyID> struct UsedPropertyAdaptor;
template<CSSPropertyID propertyID> struct InsetEdgeSharedAdaptor {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, const InsetEdge& value, F&& functor) const
    {
        // If the element is not displayed; return the "computed value".
        CheckedPtr box = dynamicDowncast<RenderBox>(state.renderer);
        if (!box)
            return functor(value);

        auto* containingBlock = dynamicDowncast<RenderBoxModelObject>(box->container());

        // Resolve a "computed value" percentage if the element is positioned.
        if (containingBlock && value.isPercentOrCalculated() && box->isPositioned()) {
            constexpr bool isVerticalProperty = (propertyID == CSSPropertyTop || propertyID == CSSPropertyBottom);

            LayoutUnit containingBlockSize;
            if (box->isStickilyPositioned()) {
                auto& enclosingClippingBox = box->enclosingClippingBoxForStickyPosition().first;
                if (isVerticalProperty == enclosingClippingBox.isHorizontalWritingMode())
                    containingBlockSize = enclosingClippingBox.contentBoxLogicalHeight();
                else
                    containingBlockSize = enclosingClippingBox.contentBoxLogicalWidth();
            } else {
                if (box->isOutOfFlowPositioned()) {
                    if (isVerticalProperty)
                        containingBlockSize = box->containingBlockRangeForPositioned(*containingBlock, BoxAxis::Vertical).size();
                    else
                        containingBlockSize = box->containingBlockRangeForPositioned(*containingBlock, BoxAxis::Horizontal).size();
                } else {
                    if (isVerticalProperty == containingBlock->isHorizontalWritingMode())
                        containingBlockSize = box->containingBlockLogicalHeightForContent(AvailableLogicalHeightType::ExcludeMarginBorderPadding);
                    else
                        containingBlockSize = box->containingBlockLogicalWidthForContent();
                }
            }
            return functor(unzoomedLengthIfEvaluationTimeZoomEnabled(state, evaluate<LayoutUnit>(value, containingBlockSize, state.style.usedZoomForLength())));
        }

        // Return a "computed value" length.
        if (!value.isAuto())
            return functor(value);

        auto insetUsedStyleRelative = [&](const RenderBox& box) -> LayoutUnit {
            // For relatively positioned boxes, the inset is with respect to the top edges
            // of the box itself. This ties together top/bottom and left/right to be
            // opposites of each other.
            //
            // See http://www.w3.org/TR/CSS2/visuren.html#relative-positioning
            //
            // Specifically;
            //   Since boxes are not split or stretched as a result of 'left' or
            //   'right', the used values are always: left = -right.
            // and
            //   Since boxes are not split or stretched as a result of 'top' or
            //   'bottom', the used values are always: top = -bottom.

            if constexpr (propertyID == CSSPropertyTop)
                return box.relativePositionOffset().height();
            else if constexpr (propertyID == CSSPropertyRight)
                return -(box.relativePositionOffset().width());
            else if constexpr (propertyID == CSSPropertyBottom)
                return -(box.relativePositionOffset().height());
            else if constexpr (propertyID == CSSPropertyLeft)
                return box.relativePositionOffset().width();
        };

        // The property won't be over-constrained if its computed value is "auto", so the "used value" can be returned.
        if (box->isRelativelyPositioned())
            return functor(unzoomedLengthIfEvaluationTimeZoomEnabled(state, insetUsedStyleRelative(*box)));

        auto insetUsedStyleOutOfFlowPositioned = [&](auto& container, auto& box) {
            // For out-of-flow positioned boxes, the inset is how far an box's margin
            // edge is inset below the edge of the box's containing block.
            // See http://www.w3.org/TR/CSS2/visuren.html#position-props
            //
            // Margins are included in offsetTop/offsetLeft so we need to remove them here.

            // Per spec, when position-area or anchor-center is used, the used value
            // of any auto inset properties and auto margin properties resolves to 0.
            // See https://drafts.csswg.org/css-anchor-position-1/#position-area.
            if (AnchorPositionEvaluator::isLayoutTimeAnchorPositioned(box.style()) && G4AnchorGeometry::defaultAnchorForBox(box)) [[unlikely]]
                return LayoutUnit { };

            auto paddingBoxWidth = [&]() -> LayoutUnit {
                if (CheckedPtr renderBlock = dynamicDowncast<RenderBlock>(container))
                    return renderBlock->paddingBoxWidth();
                if (CheckedPtr inlineBox = dynamicDowncast<RenderInline>(container))
                    return inlineBox->innerPaddingBoxWidth();
                ASSERT_NOT_REACHED();
                return { };
            };
            auto paddingBoxHeight = [&]() -> LayoutUnit {
                if (CheckedPtr renderBlock = dynamicDowncast<RenderBlock>(container))
                    return renderBlock->paddingBoxHeight();
                if (CheckedPtr inlineBox = dynamicDowncast<RenderInline>(container))
                    return inlineBox->innerPaddingBoxHeight();
                ASSERT_NOT_REACHED();
                return { };
            };
            if constexpr (propertyID == CSSPropertyTop)
                return box.offsetTop() - box.marginTop();
            else if constexpr (propertyID == CSSPropertyRight)
                return paddingBoxWidth() - (box.offsetLeft() + box.offsetWidth()) - box.marginRight();
            else if constexpr (propertyID == CSSPropertyBottom)
                return paddingBoxHeight() - (box.offsetTop() + box.offsetHeight()) - box.marginBottom();
            else if constexpr (propertyID == CSSPropertyLeft)
                return box.offsetLeft() - box.marginLeft();
        };

        if (containingBlock && box->isOutOfFlowPositioned())
            return functor(unzoomedLengthIfEvaluationTimeZoomEnabled(state, insetUsedStyleOutOfFlowPositioned(*containingBlock, *box)));

        return functor(CSS::Keyword::Auto { });
    }
};

template<CSSPropertyID propertyID> struct MarginEdgeSharedAdaptor {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, const MarginEdge& value, F&& functor) const
    {
        auto rendererCanHaveTrimmedMargin = [](const RenderBox& renderer) {
            auto marginTrimSide = [] -> MarginTrimSide {
                if constexpr (propertyID == CSSPropertyMarginTop)
                    return MarginTrimSide::BlockStart;
                else if constexpr (propertyID == CSSPropertyMarginRight)
                    return MarginTrimSide::InlineEnd;
                else if constexpr (propertyID == CSSPropertyMarginBottom)
                    return MarginTrimSide::BlockEnd;
                else if constexpr (propertyID == CSSPropertyMarginLeft)
                    return MarginTrimSide::InlineStart;
            };

            // A renderer will have a specific margin marked as trimmed by setting its rare data bit if:
            // 1.) The layout system the box is in has this logic (setting the rare data bit for this
            // specific margin) implemented
            // 2.) The block container/flexbox/grid has this margin specified in its margin-trim style
            // If marginTrimSide is empty we will check if any of the supported margins are in the style
            if (renderer.isFlexItem() || renderer.isGridItem())
                return renderer.parent()->style().marginTrim().contains(marginTrimSide());

            // Even though margin-trim is not inherited, it is possible for nested block level boxes
            // to get placed at the block-start of an containing block ancestor which does have margin-trim.
            // In this case it is not enough to simply check the immediate containing block of the child. It is
            // also probably too expensive to perform an arbitrary walk up the tree to check for the existence
            // of an ancestor containing block with the property, so we will just return true and let
            // the rest of the logic in RenderBox::hasTrimmedMargin to determine if the rare data bit
            // were set at some point during layout
            if (renderer.isBlockLevelBox()) {
                auto containingBlock = renderer.containingBlock();
                return containingBlock && containingBlock->isHorizontalWritingMode();
            }
            return false;
        };

        auto toMarginTrimSide = [](const RenderBox& renderer) -> MarginTrimSide {
            auto formattingContextRootStyle = [](const RenderBox& renderer) -> const ComputedStyle& {
                if (auto* ancestorToUse = (renderer.isFlexItem() || renderer.isGridItem()) ? renderer.parent() : renderer.containingBlock())
                    return ancestorToUse->style();
                ASSERT_NOT_REACHED();
                return renderer.style();
            };

            auto boxSide = [] -> BoxSide {
                if constexpr (propertyID == CSSPropertyMarginTop)
                    return BoxSide::Top;
                else if constexpr (propertyID == CSSPropertyMarginRight)
                    return BoxSide::Right;
                else if constexpr (propertyID == CSSPropertyMarginBottom)
                    return BoxSide::Bottom;
                else if constexpr (propertyID == CSSPropertyMarginLeft)
                    return BoxSide::Left;
            };

            switch (mapSidePhysicalToLogical(formattingContextRootStyle(renderer).writingMode(), boxSide())) {
            case LogicalBoxSide::BlockStart:
                return MarginTrimSide::BlockStart;
            case LogicalBoxSide::BlockEnd:
                return MarginTrimSide::BlockEnd;
            case LogicalBoxSide::InlineStart:
                return MarginTrimSide::InlineStart;
            case LogicalBoxSide::InlineEnd:
                return MarginTrimSide::InlineEnd;
            default:
                ASSERT_NOT_REACHED();
                return MarginTrimSide::BlockStart;
            }
        };

        auto usedValue = [](auto& box) {
            if constexpr (propertyID == CSSPropertyMarginTop)
                return box.marginTop();
            else if constexpr (propertyID == CSSPropertyMarginRight)
                return box.marginRight();
            else if constexpr (propertyID == CSSPropertyMarginBottom)
                return box.marginBottom();
            else if constexpr (propertyID == CSSPropertyMarginLeft)
                return box.marginLeft();
        };

        CheckedPtr box = dynamicDowncast<RenderBox>(state.renderer);
        if (!box)
            return functor(value);

        if constexpr (propertyID == CSSPropertyMarginRight) {
            if (rendererCanHaveTrimmedMargin(*box) && box->hasTrimmedMargin(toMarginTrimSide(*box)))
                return functor(unzoomedLengthIfEvaluationTimeZoomEnabled(state, usedValue(*box)));

            if (value.isFixed())
                return functor(value);

            if (value.isPercentOrCalculated()) {
                // RenderBox gives a marginRight() that is the distance between the right-edge of the child box
                // and the right-edge of the containing box, when display == DisplayType::BlockFlow. Let's calculate the absolute
                // value of the specified margin-right % instead of relying on RenderBox's marginRight() value.
                return functor(unzoomedLengthIfEvaluationTimeZoomEnabled(state, evaluateMinimum<float>(value, box->containingBlockLogicalWidthForContent(), state.style.usedZoomForLength())));
            }
        }

        return functor(unzoomedLengthIfEvaluationTimeZoomEnabled(state, usedValue(*box)));
    }
};

template<CSSPropertyID propertyID> struct PaddingEdgeSharedAdaptor {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, const PaddingEdge& value, F&& functor) const
    {
        auto* box = dynamicDowncast<RenderBox>(state.renderer);
        if (!box || value.value.isFixed())
            return functor(value);

        auto usedValue = [&](auto& box) {
            if constexpr (propertyID == CSSPropertyPaddingTop)
                return box.computedCSSPaddingTop();
            else if constexpr (propertyID == CSSPropertyPaddingRight)
                return box.computedCSSPaddingRight();
            else if constexpr (propertyID == CSSPropertyPaddingBottom)
                return box.computedCSSPaddingBottom();
            else if constexpr (propertyID == CSSPropertyPaddingLeft)
                return box.computedCSSPaddingLeft();
        };

        return functor(unzoomedLengthIfEvaluationTimeZoomEnabled(state, usedValue(*box)));
    }
};

template<CSSPropertyID propertyID> struct PreferredSizeSharedAdaptor {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, const PreferredSize& value, F&& functor) const
    {
        auto sizingBox = [](auto& renderer) -> LayoutRect {
            if (auto* svgModelObject = dynamicDowncast<RenderSVGModelObject>(renderer))
                return svgModelObject->borderBoxRectEquivalent();
            auto* box = dynamicDowncast<RenderBox>(renderer);
            if (box)
                return box->style().boxSizing() == BoxSizing::BorderBox ? box->borderBoxRect() : box->computedCSSContentBoxRect();
            return LayoutRect();
        };

        auto isNonReplacedInline = [](auto& renderer) {
            return renderer.isInline() && !renderer.isBlockLevelReplacedOrAtomicInline();
        };

        // In SVG, width/height are geometry properties that only apply to specific elements
        // (svg, rect, image, foreignObject, inner svg). For those, the resolved value is the
        // used value. For other SVG elements (text, g, etc.), the resolved value is the computed value.
        // SVG shapes and inner svg elements that are not RenderBox subclasses need their CSS
        // values resolved directly via SVGLengthContext rather than from the bounding box.
        auto isSVGNonBoxGeometryElement = [](auto& renderer) {
            return renderer.isRenderOrLegacyRenderSVGImage()
                || renderer.isRenderOrLegacyRenderSVGRect();
        };

        if (state.renderer) {
            if (state.renderer->isSVGRenderer() && isSVGNonBoxGeometryElement(*state.renderer)) {
                // For SVG geometry elements that are not RenderBox subclasses, resolve the CSS
                // value directly using SVGLengthContext rather than reading from the bounding box,
                // because the bounding box may be empty when only one dimension is set. Per the
                // SVG2 sizing spec, keywords like 'auto' resolve to 0 for these elements; that
                // happens via SVGLengthContext's non-numeric fallback path.
                if (RefPtr svgElement = dynamicDowncast<SVGElement>(state.element.get())) {
                    SVGLengthContext lengthContext(svgElement.get());
                    if (!state.style.evaluationTimeZoomEnabled()) {
                        // When evaluationTimeZoomEnabled() is false, Length<> will be unconditionally
                        // divided by usedZoom on serialization so pre-multiply to round-trip the value.
                        if constexpr (propertyID == CSSPropertyWidth)
                            return functor(Length<CSS::AllUnzoomed> { lengthContext.valueForLength(state.style.width(), ZoomFactor::none(), SVGLengthMode::Width) * state.style.usedZoom() });
                        else if constexpr (propertyID == CSSPropertyHeight)
                            return functor(Length<CSS::AllUnzoomed> { lengthContext.valueForLength(state.style.height(), ZoomFactor::none(), SVGLengthMode::Height) * state.style.usedZoom() });
                    } else {
                        if constexpr (propertyID == CSSPropertyWidth)
                            return functor(Length<CSS::AllUnzoomed> { lengthContext.valueForLength(state.style.width(), ZoomFactor::none(), SVGLengthMode::Width) });
                        else if constexpr (propertyID == CSSPropertyHeight)
                            return functor(Length<CSS::AllUnzoomed> { lengthContext.valueForLength(state.style.height(), ZoomFactor::none(), SVGLengthMode::Height) });
                    }
                }
            } else if (!state.renderer->isSVGRenderer() || state.renderer->isRenderOrLegacyRenderSVGRoot() || state.renderer->isRenderOrLegacyRenderSVGForeignObject()) {
                // For non-SVG elements (and SVG root / foreignObject which are proper RenderBox
                // subclasses), use the sizing box. Per CSS2 the "height"/"width" property does
                // not apply for non-replaced inline elements.
                if (!isNonReplacedInline(*state.renderer)) {
                    if constexpr (propertyID == CSSPropertyHeight)
                        return functor(unzoomedLengthIfEvaluationTimeZoomEnabled(state, sizingBox(*state.renderer).height()));
                    else if constexpr (propertyID == CSSPropertyWidth)
                        return functor(unzoomedLengthIfEvaluationTimeZoomEnabled(state, sizingBox(*state.renderer).width()));
                }
            }
        }
        return functor(value);
    }
};

template<CSSPropertyID> struct MinimumSizeSharedAdaptor {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, const MinimumSize& value, F&& functor) const
    {
        auto isFlexOrGridItem = [](auto renderer) {
            auto* box = dynamicDowncast<RenderBox>(renderer);
            return box && (box->isFlexItem() || box->isGridItem());
        };

        if (value.isAuto()) {
            if (isFlexOrGridItem(state.renderer))
                return functor(CSS::Keyword::Auto { });
            return functor(Length<CSS::AllUnzoomed> { 0 });
        }
        return functor(value);
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyRotate> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        if (is<RenderInline>(state.renderer))
            return functor(CSS::Keyword::None { });
        return functor(state.style.rotate());
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyScale> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        if (is<RenderInline>(state.renderer))
            return functor(CSS::Keyword::None { });
        return functor(state.style.scale());
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyTranslate> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        if (is<RenderInline>(state.renderer))
            return functor(CSS::Keyword::None { });
        return functor(state.style.translate());
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyPerspectiveOrigin> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        if (state.renderer) {
            auto box = state.renderer->transformReferenceBoxRect(state.style);
            auto zoom = state.style.usedZoomForLength();

            auto perspectiveOriginX = unzoomedLengthIfEvaluationTimeZoomEnabled(state, evaluate<float>(state.style.perspectiveOriginX(), box.width(), zoom));
            auto perspectiveOriginY = unzoomedLengthIfEvaluationTimeZoomEnabled(state, evaluate<float>(state.style.perspectiveOriginY(), box.height(), zoom));

            return functor(SpaceSeparatedTuple { perspectiveOriginX, perspectiveOriginY });
        }

        return functor(SpaceSeparatedTuple { state.style.perspectiveOriginX(), state.style.perspectiveOriginY() });
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyTransformOrigin> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        if (state.renderer) {
            auto box = state.renderer->transformReferenceBoxRect(state.style);
            auto zoom = state.style.usedZoomForLength();

            auto transformOriginX = unzoomedLengthIfEvaluationTimeZoomEnabled(state, evaluate<float>(state.style.transformOriginX(), box.width(), zoom));
            auto transformOriginY = unzoomedLengthIfEvaluationTimeZoomEnabled(state, evaluate<float>(state.style.transformOriginY(), box.height(), zoom));

            if (auto transformOriginZ = state.style.transformOriginZ(); !transformOriginZ.isZero())
                return functor(SpaceSeparatedTuple { transformOriginX, transformOriginY, transformOriginZ });
            return functor(SpaceSeparatedTuple { transformOriginX, transformOriginY });
        }

        if (auto transformOriginZ = state.style.transformOriginZ(); !transformOriginZ.isZero())
            return functor(SpaceSeparatedTuple { state.style.transformOriginX(), state.style.transformOriginY(), transformOriginZ });
        return functor(SpaceSeparatedTuple { state.style.transformOriginX(), state.style.transformOriginY() });
    }
};

template<GridTrackSizingDirection direction> Ref<CSSValue> extractGridTemplateValue(UsedValueState& state)
{
    auto addValuesForNamedGridLinesAtIndex = [&](auto& list, auto& collector, auto i, auto renderEmpty) {
        if (collector.isEmpty() && !renderEmpty)
            return;

        GridLineNames lineNames;
        collector.collectLineNamesForIndex(lineNames, i);
        if (!lineNames.isEmpty() || renderEmpty)
            list.append(toCSS(lineNames, state.style));
    };

    auto* renderGrid = dynamicDowncast<RenderGrid>(state.renderer);

    auto& tracks = state.style.gridTemplateList(direction);
    auto& trackSizes = tracks.sizes;
    auto& autoRepeatTrackSizes = tracks.autoRepeatSizes;

    // Handle the 'none' case.
    bool trackListIsEmpty = trackSizes.isEmpty() && autoRepeatTrackSizes.isEmpty();
    if (renderGrid && trackListIsEmpty) {
        // For grids we should consider every listed track, whether implicitly or explicitly
        // created. Empty grids have a sole grid line per axis.
        auto& positions = renderGrid->positions(direction);
        trackListIsEmpty = positions.size() == 1;
    }

    bool isSubgrid = tracks.subgrid;

    if (trackListIsEmpty && !isSubgrid)
        return createCSSValue(state.pool, state.style, CSS::Keyword::None { });

    // If the element is a grid container, the resolved value is the used value,
    // specifying track sizes in pixels and expanding the repeat() notation.
    // If subgrid was specified, but the element isn't a subgrid (due to not having
    // an appropriate grid parent), then we fall back to using the specified value.
    if (renderGrid && (!isSubgrid || renderGrid->isSubgrid(direction))) {
        if (isSubgrid) {
            CSS::GridSubgrid subgrid;

            OrderedNamedLinesCollectorInSubgridLayout collector(state, tracks, renderGrid->numTracks(direction));
            for (int i = 0; i < collector.namedGridLineCount(); i++)
                addValuesForNamedGridLinesAtIndex(subgrid.value.value, collector, i, true);

            return CSS::createCSSValue(state.pool, CSS::GridTemplateList { WTF::move(subgrid) });
        }

        CSS::GridTrackList trackList;

        OrderedNamedLinesCollectorInGridLayout collector(state, tracks, renderGrid->autoRepeatCountForDirection(direction), autoRepeatTrackSizes.size());
        auto& computedTrackSizes = renderGrid->trackSizesForComputedStyle(direction);
        // Named grid line indices are relative to the explicit grid, but we are including all tracks.
        // So we need to subtract the number of leading implicit tracks in order to get the proper line index.
        int offset = -renderGrid->explicitGridStartForDirection(direction);

        int start = 0;
        int end = computedTrackSizes.size();
        ASSERT(start <= end);
        ASSERT(static_cast<unsigned>(end) <= computedTrackSizes.size());
        for (int i = start; i < end; ++i) {
            if (i + offset >= 0)
                addValuesForNamedGridLinesAtIndex(trackList.value.value, collector, i + offset, false);

            trackList.value.value.append(CSS::GridTrackSize { CSS::GridTrackBreadth {
                toCSS(LengthPercentage<CSS::Nonnegative> { Length<CSS::Nonnegative> { computedTrackSizes[i] } }, state.style)
            } });
        }
        if (end + offset >= 0)
            addValuesForNamedGridLinesAtIndex(trackList.value.value, collector, end + offset, false);

        return CSS::createCSSValue(state.pool, CSS::GridTemplateList { WTF::move(trackList) });
    }

    return Style::extractGridTemplateValue<direction>(state);
}

inline Ref<CSSValue> UsedValueCustom::extractTransform(UsedValueState& state)
{
    if (state.style.transform().isNone() && state.style.offsetPath().isNone())
        return createCSSValue(state.pool, state.style, CSS::Keyword::None { });

    if (state.renderer) {
        auto transform = TransformResolver::computeTransform(state.style, TransformOperationData(state.renderer->transformReferenceBoxRect(state.style), state.renderer), { });
        transform.unzoom(state.style.usedZoomForLength().value);

        return CSSTransformListValue::create(createCSSValue(state.pool, state.style, transform));
    }

    // https://w3c.github.io/csswg-drafts/css-transforms-1/#serialization-of-the-computed-value
    // If we don't have a renderer, then the value should be "none" if we're asking for the
    // resolved value (such as when calling getComputedStyle()).
    if (state.valueType == ExtractorState::PropertyValueType::Resolved)
        return createCSSValue(state.pool, state.style, CSS::Keyword::None { });

    return createCSSValue(state.pool, state.style, state.style.transform());
}

inline void UsedValueCustom::extractTransformSerialization(UsedValueState& state, StringBuilder& builder, const CSS::SerializationContext& context)
{
    if (state.style.transform().isNone() && state.style.offsetPath().isNone()) {
        Style::serializationForCSS(builder, context, state.style, CSS::Keyword::None { });
        return;
    }

    if (state.renderer) {
        auto transform = TransformResolver::computeTransform(state.style, TransformOperationData(state.renderer->transformReferenceBoxRect(state.style), state.renderer), { });
        transform.unzoom(state.style.usedZoomForLength().value);

        Style::serializationForCSS(builder, context, state.style, transform);
        return;
    }

    // https://w3c.github.io/csswg-drafts/css-transforms-1/#serialization-of-the-computed-value
    // If we don't have a renderer, then the value should be "none" if we're asking for the
    // resolved value (such as when calling getComputedStyle()).
    if (state.valueType == ExtractorState::PropertyValueType::Resolved) {
        Style::serializationForCSS(builder, context, state.style, CSS::Keyword::None { });
        return;
    }

    Style::serializationForCSS(builder, context, state.style, state.style.transform());
}

template<> struct UsedPropertyAdaptor<CSSPropertyTop> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return InsetEdgeSharedAdaptor<CSSPropertyTop> { }.computedValue(state, state.style.top(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyRight> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return InsetEdgeSharedAdaptor<CSSPropertyRight> { }.computedValue(state, state.style.right(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyBottom> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return InsetEdgeSharedAdaptor<CSSPropertyBottom> { }.computedValue(state, state.style.bottom(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyLeft> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return InsetEdgeSharedAdaptor<CSSPropertyLeft> { }.computedValue(state, state.style.left(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyMarginTop> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return MarginEdgeSharedAdaptor<CSSPropertyMarginTop> { }.computedValue(state, state.style.marginTop(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyMarginRight> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return MarginEdgeSharedAdaptor<CSSPropertyMarginRight> { }.computedValue(state, state.style.marginRight(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyMarginBottom> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return MarginEdgeSharedAdaptor<CSSPropertyMarginBottom> { }.computedValue(state, state.style.marginBottom(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyMarginLeft> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return MarginEdgeSharedAdaptor<CSSPropertyMarginLeft> { }.computedValue(state, state.style.marginLeft(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyPaddingTop> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return PaddingEdgeSharedAdaptor<CSSPropertyPaddingTop> { }.computedValue(state, state.style.paddingTop(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyPaddingRight> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return PaddingEdgeSharedAdaptor<CSSPropertyPaddingRight> { }.computedValue(state, state.style.paddingRight(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyPaddingBottom> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return PaddingEdgeSharedAdaptor<CSSPropertyPaddingBottom> { }.computedValue(state, state.style.paddingBottom(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyPaddingLeft> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return PaddingEdgeSharedAdaptor<CSSPropertyPaddingLeft> { }.computedValue(state, state.style.paddingLeft(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyWidth> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return PreferredSizeSharedAdaptor<CSSPropertyWidth> { }.computedValue(state, state.style.width(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyHeight> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return PreferredSizeSharedAdaptor<CSSPropertyHeight> { }.computedValue(state, state.style.height(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyMinWidth> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return MinimumSizeSharedAdaptor<CSSPropertyMinWidth> { }.computedValue(state, state.style.minWidth(), std::forward<F>(functor));
    }
};

template<> struct UsedPropertyAdaptor<CSSPropertyMinHeight> {
    template<typename F> decltype(auto) computedValue(UsedValueState& state, F&& functor) const
    {
        return MinimumSizeSharedAdaptor<CSSPropertyMinHeight> { }.computedValue(state, state.style.minHeight(), std::forward<F>(functor));
    }
};
} // namespace WebCore::StyleCompose
