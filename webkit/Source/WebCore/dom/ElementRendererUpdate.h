// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>

namespace WebCore {

// G3 C4b: element -> renderer notifications without arguments, delivered through
// RendererHandle::elementStateDidChange(). Each renderer class that reacts overrides it with today's body.
enum class ElementRendererUpdate : uint8_t {
    UpdateFromElement,      // RenderObject subclasses' updateFromElement() (table column, menu list, file upload, text control)
    SelectionChanged,       // RenderListBox::selectionChanged()
    OptionsChanged,         // RenderListBox::setOptionsChanged(true), RenderMenuList::setOptionsChanged(true) (P0b, H2)
    CancelButtonVisibility, // RenderSearchField::updateCancelButtonVisibility()
    SearchPopupShow,        // RenderSearchField::showPopup()
    SearchPopupHide,        // RenderSearchField::hidePopup()
    SearchPopupDidHide,     // RenderSearchField::popupDidHide()
    SearchPopupToggle,      // P0b (H1): RenderSearchField: popupIsVisible() ? hidePopup() : (input.maxResults() > 0 ? showPopup() : nothing)
    AltTextChanged,         // RenderImage::updateAltText()
    ImageSizeForAltText,    // RenderImage::setImageSizeForAltText()
    ProgressValue,          // RenderProgress::updateFromElement()
    TableCellSpanChanged,   // RenderTableCell::colSpanOrRowSpanChanged()
    TopLayerWillChange,     // RenderElement::establishesTopLayerWillChange()
    TopLayerDidChange,      // RenderElement::establishesTopLayerDidChange()
    ImageOverlay,           // image overlay renderer refresh (dom/ImageOverlay.cpp, D2)
    // G3 SV2 (P0b): SVG element -> renderer notifications, delivered to the element's own renderer unless noted
    // (rendering/svg/RenderSVGDOMUpdates.cpp; each keeps the renderer-type guard of the call it replaces).
    SVGRepaintClientsOfReferencedResources,        // RenderElement::repaintClientsOfReferencedSVGResources() (layer based clipPath)
    SVGInvalidateMarker,                           // RenderSVGResourceMarker::invalidateMarker()
    SVGInvalidateFilter,                           // RenderSVGResourceFilter::invalidateFilter()
    SVGInvalidatePattern,                          // RenderSVGResourcePattern::invalidatePattern()
    SVGDirtyVisibleContentStatus,                  // RenderLayer::dirtyVisibleContentStatus() of a renderer inside a hidden container
    SVGInvalidateResourceImageBuffers,             // mask and pattern of the enclosing hidden or resource container
    SVGMarkFilterEffectForRebuild,                 // (Legacy)RenderSVGResourceFilterPrimitive::markFilterEffectForRebuild()
    SVGMarkForLayoutAndParentResourceInvalidation, // LegacyRenderSVGResource::markForLayoutAndParentResourceInvalidation(renderer)
    SVGTextPositioningValuesChanged,               // RenderSVGText::locateRenderSVGTextAncestor(renderer)->setNeedsPositioningValuesUpdate()
    SVGResourceContainerIdChanged,                 // (Legacy)RenderSVGResourceContainer::idChanged()
    SVGMarkAllClientsForRepaint,                   // legacy resource ancestors of the client renderer: markAllClientsForRepaint()
    ImageShadowControlsAdded,   // RenderImage::setHasShadowControls(true) (html/shadow/SpatialImageControls.cpp, P0b H3)
    ImageShadowControlsRemoved, // RenderImage::setHasShadowControls(false) (P0b H3)
};

} // namespace WebCore
