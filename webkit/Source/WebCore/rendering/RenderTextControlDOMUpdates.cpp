// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"

#include "ContainerNodeInlines.h"
#include "CachedImage.h"
#include "Document.h"
#include "Element.h"
#include "InlineIteratorBox.h"
#include "InlineIteratorLineBox.h"
#include "LocalFrameViewBase.h"
#include "NodeInlines.h"
#include "NodeRendererInlines.h"
#include "RenderBlockFlow.h"
#include "RenderBox.h"
#include "RenderBoxInlines.h"
#include "RenderDOMServices.h"
#include "RenderElementInlines.h"
#include "RenderImage.h"
#include "RenderImageResource.h"
#include "RenderLayer.h"
#include "RenderLayerScrollableArea.h"
#include "RenderObjectInlines.h"
#include "RenderSearchField.h"
#include "RenderText.h"
#include "RenderTextControl.h"
#include "RenderTheme.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleZoomPrimitivesInlines.h"

namespace WebCore {

// G3 H1 (C4, C6): the renderer-side halves of the input elements and text controls. The DOM members keep their guards, layout
// updates and DOM work and call these through RendererHandle and DocumentLayoutQueries; every body below is the code the member
// ran against its renderer, moved unchanged.

// MARK: RenderObjectHandle (P0b, H1)

bool RenderObjectHandle::isBoxRenderer() const
{
    return toRenderer(*this).isRenderBox();
}

void RenderObjectHandle::updateSearchPopup(const AtomString& name, const Vector<RecentSearch>& searches)
{
    if (CheckedPtr searchField = dynamicDowncast<RenderSearchField>(toRenderer(*this)))
        searchField->updatePopup(name, searches);
}

bool RenderObjectHandle::isSearchFieldRenderer() const
{
    return is<RenderSearchField>(toRenderer(*this));
}

void RenderObjectHandle::imageInputAltTextDidChange()
{
    if (CheckedPtr renderImage = dynamicDowncast<RenderImage>(toRenderer(*this)))
        renderImage->updateAltText();
}

void RenderObjectHandle::attachImageInputResource(CachedImage* image)
{
    CheckedPtr renderer = dynamicDowncast<RenderImage>(toRenderer(*this));
    if (!renderer)
        return;

    CheckedRef imageResource = renderer->imageResource();
    imageResource->setCachedImage(image);

    // If we have no image at all because we have no src attribute, set
    // image height and width for the alt text instead.
    if (!image && !imageResource->cachedImage())
        renderer->setImageSizeForAltText();
}

// MARK: elementStateDidChange of the text-control renderers

// The notifications SearchInputType and SearchFieldResultsButtonElement used to deliver by calling the renderer.
void RenderSearchField::elementStateDidChange(ElementRendererUpdate update)
{
    switch (update) {
    case ElementRendererUpdate::CancelButtonVisibility:
        updateCancelButtonVisibility();
        return;
    case ElementRendererUpdate::SearchPopupShow:
        showPopup();
        return;
    case ElementRendererUpdate::SearchPopupToggle:
        if (popupIsVisible())
            hidePopup();
        else if (inputElement().maxResults() > 0)
            showPopup();
        return;
    case ElementRendererUpdate::SearchPopupHide:
        hidePopup();
        return;
    case ElementRendererUpdate::SearchPopupDidHide:
        popupDidHide();
        return;
    default:
        RenderTextControlSingleLine::elementStateDidChange(update);
        return;
    }
}

// MARK: DocumentLayoutQueries (P0b, H1)

std::optional<FrameIdentifier> RenderDOMServices::rootFrameID(const Document& document) const
{
    RefPtr view = document.frameView();
    if (!view)
        return std::nullopt;
    return view->rootFrameID();
}

IntRect RenderDOMServices::absoluteBoundingBoxRect(const Element& element)
{
    CheckedPtr renderer = element.renderer();
    return renderer ? renderer->absoluteBoundingBoxRect() : IntRect();
}

std::optional<unsigned> RenderDOMServices::zoomAdjustedContentBoxWidth(Element& element)
{
    CheckedPtr renderer = element.renderer();
    if (!renderer)
        return std::nullopt;
    return Style::adjustForAbsoluteZoom(downcast<RenderBox>(*renderer).contentBoxWidth(), *renderer);
}

std::optional<unsigned> RenderDOMServices::zoomAdjustedContentBoxHeight(Element& element)
{
    CheckedPtr renderer = element.renderer();
    if (!renderer)
        return std::nullopt;
    return Style::adjustForAbsoluteZoom(downcast<RenderBox>(*renderer).contentBoxHeight(), *renderer);
}

std::optional<SliderThumbPosition> RenderDOMServices::sliderThumbPositionFromPoint(Element& input, Element& thumb, Element& track, const LayoutPoint& absolutePoint)
{
    CheckedPtr inputRenderer = input.renderBox();
    if (!inputRenderer)
        return std::nullopt;

    CheckedPtr thumbRenderer = thumb.renderBox();
    if (!thumbRenderer)
        return std::nullopt;

    CheckedPtr trackRenderer = track.renderBox();
    if (!trackRenderer)
        return std::nullopt;

    // Do all the tracking math relative to the input's renderer's box.

    // SliderThumbElement's hasVerticalAppearance(): the input's renderer exists here.
    bool isVertical = !inputRenderer->isHorizontalWritingMode() || inputRenderer->style().usedAppearance() == StyleAppearance::SliderVertical;
    bool isInlineFlipped = thumbRenderer->writingMode().isInlineFlipped() || (isVertical && thumbRenderer->writingMode().isHorizontal());

    auto offset = inputRenderer->absoluteToLocal(absolutePoint, MapCoordinatesMode::UseTransforms);
    auto trackBoundingBox = trackRenderer->localToContainerQuad(FloatRect { { }, trackRenderer->borderBoxSize() }, inputRenderer.get()).enclosingBoundingBox();

    LayoutUnit trackLength;
    LayoutUnit position;
    if (isVertical) {
        trackLength = trackRenderer->contentBoxHeight() - thumbRenderer->borderBoxHeight();
        position = offset.y() - thumbRenderer->borderBoxHeight() / 2 - trackBoundingBox.y();
        position -= !isInlineFlipped ? thumbRenderer->marginTop() : thumbRenderer->marginBottom();
    } else {
        trackLength = trackRenderer->contentBoxWidth() - thumbRenderer->borderBoxWidth();
        position = offset.x() - thumbRenderer->borderBoxWidth() / 2 - trackBoundingBox.x();
        position -= !isInlineFlipped ? thumbRenderer->marginLeft() : thumbRenderer->marginRight();
    }

    return SliderThumbPosition { trackLength, position, isVertical, isInlineFlipped };
}

std::optional<SpinButtonPointerHit> RenderDOMServices::spinButtonPointerHit(Element& spinButton, const DoublePoint& absoluteLocation)
{
    CheckedPtr box = spinButton.renderBox();
    if (!box)
        return std::nullopt;

    IntPoint local = roundedIntPoint(box->absoluteToLocal(absoluteLocation, MapCoordinatesMode::UseTransforms));
    SpinButtonPointerHit hit;
    hit.isInsideBorderBox = box->borderBoxRect().contains(local);
    switch (box->theme().innerSpinButtonLayout(*box)) {
    case RenderTheme::InnerSpinButtonLayout::Vertical:
        hit.isUpPart = local.y() < box->borderBoxHeight() / 2;
        break;
    case RenderTheme::InnerSpinButtonLayout::HorizontalUpLeft:
        hit.isUpPart = local.x() < box->borderBoxWidth() / 2;
        break;
    case RenderTheme::InnerSpinButtonLayout::HorizontalUpRight:
        hit.isUpPart = local.x() > box->borderBoxWidth() / 2;
        break;
    }
    return hit;
}

float RenderDOMServices::spinButtonDecorationWidth(Element& spinButton, float inputWidth)
{
    float width = 0;
    if (CheckedPtr spinRenderer = spinButton.renderBox()) {
        width += spinRenderer->borderAndPaddingLogicalWidth();

        // Since the width of spinRenderer is not calculated yet, spinRenderer->logicalWidth() returns 0.
        // So computedStyle()->logicalWidth() is used instead.

        // FIXME <https://webkit.org/b/294858>: This is incorrect for anything other than fixed widths.
        CheckedPtr computedStyle = spinButton.computedStyle();
        if (auto fixedLogicalWidth = computedStyle->logicalWidth().tryFixed())
            width += fixedLogicalWidth->resolveZoom(computedStyle->usedZoomForLength());
        else if (auto percentageLogicalWidth = spinButton.computedStyle()->logicalWidth().tryPercentage()) {
            auto percentageLogicalWidthValue = percentageLogicalWidth->value;
            if (percentageLogicalWidthValue != 100.f)
                width += inputWidth * percentageLogicalWidthValue / (100 - percentageLogicalWidthValue);
        }
    }
    return width;
}

bool RenderDOMServices::resetTextFieldInnerScrollOnBlur(Element& textField, Element& innerText)
{
    CheckedPtr renderer = textField.renderer();
    if (!renderer)
        return false;

    CheckedPtr innerTextRenderer = downcast<RenderTextControlInnerBlock>(innerText.renderer());
    if (!innerTextRenderer)
        return false;

    CheckedPtr innerLayer = innerTextRenderer->layer();
    if (!innerLayer)
        return false;

    CheckedPtr innerLayerScrollable = innerLayer->ensureLayerScrollableArea();

    auto writingMode = downcast<RenderTextControlSingleLine>(*renderer).style().writingMode();
    int xOffset = 0;
    int yOffset = 0;
    if (writingMode.isInlineFlipped()) {
        if (writingMode.isHorizontal())
            xOffset = innerLayerScrollable->scrollWidth();
        else
            yOffset = innerLayerScrollable->scrollHeight();
    }
    innerLayerScrollable->scrollToOffset(ScrollOffset(xOffset, yOffset));
    return true;
}

std::optional<Vector<SoftLineBreakPosition>> RenderDOMServices::softLineBreakPositions(Element& innerText)
{
    CheckedPtr renderer = downcast<RenderTextControlInnerBlock>(innerText.renderer());
    if (!renderer)
        return std::nullopt;

    auto currentLineBox = InlineIterator::firstLineBoxFor(*renderer);
    if (!currentLineBox)
        return std::nullopt;

    // valueWithHardLineBreaks()'s skipToNextSoftLineBreakPosition(), run to the end: each position it would have produced, in
    // order (the walk over the text nodes only consumes them).
    Vector<SoftLineBreakPosition> positions;
    while (currentLineBox) {
        auto lastRun = currentLineBox->lineRightmostLeafBox();
        ASSERT(lastRun);
        // Skip last line.
        currentLineBox.traverseNext();
        if (currentLineBox && !lastRun->isLineBreak())
            positions.append({ lastRun->renderer().node(), lastRun->maximumCaretOffset() });
    }
    return positions;
}

std::optional<String> RenderDOMServices::renderedTextOfFirstText(Element& textControl)
{
    RenderObject* renderer = textControl.renderer();
    while (renderer && !is<RenderText>(renderer))
        renderer = downcast<RenderElement>(*renderer).firstChild();
    if (CheckedPtr renderText = dynamicDowncast<RenderText>(renderer))
        return renderText->textWithoutConvertingBackslashToYenSymbol();
    return std::nullopt;
}

bool RenderDOMServices::hasNonEmptyBorderBoxHeight(const Node& node)
{
    CheckedPtr box = node.renderBox();
    return box && !!box->borderBoxHeight();
}

std::optional<FloatSize> RenderDOMServices::containingBlockBorderBoxOrigin(Element& element)
{
    CheckedPtr renderer = element.renderer();
    if (!renderer)
        return std::nullopt;
    CheckedPtr container = renderer->containingBlock();
    if (!container)
        return std::nullopt;
    FloatPoint containerLocation = container->localToAbsolute();
    return FloatSize { containerLocation.x() + container->borderLeft(), containerLocation.y() + container->borderTop() };
}

} // namespace WebCore
