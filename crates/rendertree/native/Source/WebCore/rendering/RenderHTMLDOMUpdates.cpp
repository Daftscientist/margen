// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"

#include "CachedImage.h"
#include "CachedImageRendererInputs.h"
#include "ContainerNodeInlines.h"
#include "Document.h"
#include "ElementInlines.h"
#include "ElementRendererUpdate.h"
#include "HTMLFrameOwnerElement.h"
#include "HTMLOListElement.h"
#include "LocalFrameViewBase.h"
#include "NodeInlines.h"
#include "NodeRendererInlines.h"
#include "RenderBoxInlines.h"
#include "RenderDOMServices.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderImage.h"
#include "RenderImageResource.h"
#include "RenderListItem.h"
#include "RenderObjectInlines.h"
#include "RenderTable.h"
#include "RenderTableCell.h"
#include "RenderTableCol.h"
#include "RenderWidget.h"
#include "StyleRenderValueOverloads.h"

namespace WebCore {

// G3 H3 (C4b, D9): the render-layer halves of the HTML element -> renderer notifications and of the geometry reads in
// HTMLImageElement, HTMLAreaElement, HTMLTableCellElement, HTMLTableColElement, HTMLOListElement, HTMLElement and
// ImageDocument. Each body is the body (or the dynamicDowncast guard and call) that the DOM member ran inline.

// MARK: RendererHandle operations (declared final in RenderObjectHandle; renderers of other classes answer false or ignore).

bool RenderObjectHandle::isImageRenderer() const
{
    return is<RenderImage>(toRenderer(*this));
}

bool RenderObjectHandle::attachImageResource(CachedImage* image, ImageResourceAttach mode)
{
    CheckedPtr renderImage = dynamicDowncast<RenderImage>(toRenderer(*this));
    if (!renderImage)
        return false;

    CheckedRef renderImageResource = renderImage->imageResource();
    if (mode == ImageResourceAttach::OnlyIfNoImage && renderImageResource->cachedImage())
        return false;
    renderImageResource->setCachedImage(protect(image));

    // If we have no image at all because we have no src attribute, set
    // image height and width for the alt text instead.
    if (!image && !renderImageResource->cachedImage())
        renderImage->setImageSizeForAltText();
    return true;
}

void RenderObjectHandle::imageDevicePixelRatioDidChange(float imageDevicePixelRatio)
{
    if (CheckedPtr renderImage = dynamicDowncast<RenderImage>(toRenderer(*this)))
        renderImage->setImageDevicePixelRatio(imageDevicePixelRatio);
}

void RenderObjectHandle::areaElementFocusDidChange(HTMLAreaElement* areaElement)
{
    if (CheckedPtr renderImage = dynamicDowncast<RenderImage>(toRenderer(*this)))
        renderImage->areaElementFocusChanged(areaElement);
}

void RenderObjectHandle::tableColumnWidthAttributeDidChange(int newWidth)
{
    if (CheckedPtr col = dynamicDowncast<RenderTableCol>(toRenderer(*this))) {
        if (newWidth != col->borderBoxWidth())
            col->setNeedsLayoutAndInvalidateContentLogicalWidths();
    }
}

// MARK: elementStateDidChange overrides.

void RenderImage::elementStateDidChange(ElementRendererUpdate update)
{
    switch (update) {
    case ElementRendererUpdate::AltTextChanged:
        updateAltText();
        return;
    case ElementRendererUpdate::ImageSizeForAltText:
        setImageSizeForAltText();
        return;
    case ElementRendererUpdate::ImageShadowControlsAdded:
        setHasShadowControls(true);
        return;
    case ElementRendererUpdate::ImageShadowControlsRemoved:
        setHasShadowControls(false);
        return;
    default:
        RenderReplaced::elementStateDidChange(update);
        return;
    }
}

void RenderTableCell::elementStateDidChange(ElementRendererUpdate update)
{
    if (update == ElementRendererUpdate::TableCellSpanChanged) {
        colSpanOrRowSpanChanged();
        return;
    }
    RenderBlockFlow::elementStateDidChange(update);
}

void RenderTableCol::elementStateDidChange(ElementRendererUpdate update)
{
    if (update == ElementRendererUpdate::UpdateFromElement) {
        updateFromElement();
        return;
    }
    RenderBox::elementStateDidChange(update);
}

// MARK: DOMRenderLayer: ordered lists.

void RenderDOMServices::updateOrderedListItemValues(const HTMLOListElement& list)
{
    RenderListItem::updateItemValuesForOrderedList(list);
}

unsigned RenderDOMServices::orderedListItemCount(const HTMLOListElement& list)
{
    return RenderListItem::itemCountForOrderedList(list);
}

// MARK: DocumentLayoutQueries.

LayoutSize RenderDOMServices::imageSizeForElement(const Element& element, CachedImage& image, float multiplier)
{
    return image.imageSize(cachedImageRendererInputs(protect(element.renderer()).get()), multiplier);
}

LayoutSize RenderDOMServices::unclampedIntrinsicImageSizeForElement(const Element& element, CachedImage& image, float density)
{
    return image.unclampedImageSize(cachedImageRendererInputs(protect(element.renderer()).get()), 1.0f, CachedImage::IntrinsicSize, density);
}

std::optional<IntSize> RenderDOMServices::contentBoxSizeAdjustedForZoom(const Element& element)
{
    CheckedPtr box = element.renderBox();
    if (!box)
        return std::nullopt;
    LayoutRect contentRect = box->contentBoxRect();
    return IntSize { Style::adjustLayoutUnitForAbsoluteZoom(contentRect.width(), *box).round(), Style::adjustLayoutUnitForAbsoluteZoom(contentRect.height(), *box).round() };
}

std::optional<float> RenderDOMServices::contentBoxWidth(const Element& element)
{
    CheckedPtr box = element.renderBox();
    if (!box)
        return std::nullopt;
    return box->contentBoxWidth().toFloat();
}

LayoutSize RenderDOMServices::absoluteOutlineSize(const Node& node)
{
    CheckedPtr renderer = dynamicDowncast<RenderElement>(node.renderer());
    if (!renderer)
        return { };
    return renderer->absoluteOutlineBounds().size();
}

float RenderDOMServices::usedZoom(const Node& node)
{
    CheckedPtr renderer = dynamicDowncast<RenderElement>(node.renderer());
    if (!renderer)
        return 1;
    return renderer->style().usedZoom();
}

Element* RenderDOMServices::tableCellAbove(const Element& element)
{
    CheckedPtr tableCellRenderer = dynamicDowncast<RenderTableCell>(element.renderer());
    if (!tableCellRenderer)
        return nullptr;

    CheckedPtr cellAboveRenderer = protect(tableCellRenderer->table())->cellAbove(tableCellRenderer.get());
    if (!cellAboveRenderer)
        return nullptr;

    return cellAboveRenderer->element();
}

// Determines if two nodes share the same nearest out-of-flow positioned ancestor.
bool RenderDOMServices::haveSameOutOfFlowAncestor(const Node& anchorNode, const Node& targetNode)
{
    const CheckedPtr anchorRenderer = anchorNode.renderer();
    const CheckedPtr targetRenderer = targetNode.renderer();
    if (!anchorRenderer || !targetRenderer)
        return true;

    auto nearestOutOfFlowAncestor = [](CheckedPtr<RenderObject> renderer) -> CheckedPtr<RenderObject> {
        while (renderer) {
            if (renderer->isOutOfFlowPositioned())
                return renderer;
            renderer = renderer->containingBlock();
        }
        return nullptr;
    };

    CheckedPtr anchorOutOfFlowAncestor = nearestOutOfFlowAncestor(anchorRenderer);
    CheckedPtr targetOutOfFlowAncestor = nearestOutOfFlowAncestor(targetRenderer);
    return targetOutOfFlowAncestor == anchorOutOfFlowAncestor;
}

std::optional<IntSize> RenderDOMServices::visibleViewSize(Document& document)
{
    RefPtr view = document.frameView();
    if (!view)
        return std::nullopt;
    return view->visibleSize();
}

void RenderDOMServices::setViewScrollPosition(Document& document, const IntPoint& position)
{
    if (RefPtr view = document.frameView())
        view->setScrollPosition(position);
}

bool RenderDOMServices::frameViewNeedsLayout(const Document& document)
{
    RefPtr view = document.frameView();
    return view && view->needsLayout();
}

std::optional<DocumentLayoutQueries::ViewScrollGeometry> RenderDOMServices::viewScrollGeometry(const Document& document)
{
    RefPtr view = document.frameView();
    if (!view)
        return std::nullopt;
    return ViewScrollGeometry { view->scrollX(), view->scrollY(), view->visibleContentRect().height() };
}

} // namespace WebCore
