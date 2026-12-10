// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/LayoutUnit.h>
#include <cstdint>
#include <optional>
#include <wtf/Forward.h>

namespace WebCore {

class Color;
class HostWindow;
class IntRect;
class IntSize;
class Node;
class RenderBox;

namespace Style {
class ComputedStyle;
}

// G3 H2 (P0b): which specialised form-control renderer class a node's renderer is. dom/html asks this where it
// reads the renderer's class today (dynamicDowncast<RenderListBox>(renderer()), is<RenderProgress>(renderer())).
enum class FormControlRendererClass : uint8_t { ListBox, MenuList, Progress, Meter };

// G3 H2 (P0b): the select, progress and meter renderer operations that html/HTMLSelectElement and its siblings
// call on RenderListBox, RenderMenuList, RenderProgress and RenderMeter today and that RendererHandle does not
// carry (they take arguments or return values). Reached through DOMRenderLayer::formControlRenderers(); the render
// layer implements it in rendering/RenderFormControlDOMUpdates.cpp and the null implementation (no render layer, so
// no renderer exists) answers "no such renderer". Every operation acts on the node's own renderer, as the
// dynamicDowncast it replaces did, and does nothing (or answers nothing) when the node has no renderer of that class.
// Notifications without arguments are RendererHandle::elementStateDidChange() updates, not operations here.
class FormControlRendererOperations {
public:
    virtual bool hasRendererOfClass(const Node&, FormControlRendererClass) = 0;

    // RenderListBox.
    virtual std::optional<unsigned> listBoxSize(const Node&) = 0;                              // RenderListBox::size()
    virtual int listBoxIndexAtOffset(const Node&, const IntSize&) = 0;                         // RenderListBox::listIndexAtOffset(); -1 without a list box
    virtual bool listBoxCanBeScrolledAndHasScrollableArea(const Node&) = 0;                    // RenderListBox::canBeScrolledAndHasScrollableArea()
    virtual void listBoxScrollToRevealItem(const Node&, int listIndex) = 0;                    // RenderListBox::scrollToRevealElementAtListIndex()

    // RenderMenuList.
    virtual void menuListItemBackgroundColor(const Node&, unsigned listIndex, Color&, bool& itemHasCustomBackgroundColor) = 0; // RenderMenuList::getItemBackgroundColor()
    virtual LayoutUnit menuListClientPaddingLeft(const Node&) = 0;                             // RenderMenuList::clientPaddingLeft(); 0 without a menu list
    virtual LayoutUnit menuListClientPaddingRight(const Node&) = 0;                            // RenderMenuList::clientPaddingRight(); 0 without a menu list

    // Geometry of the node's renderer (RenderObject::absoluteBoundingBoxRect*); an empty rect without a renderer.
    virtual IntRect absoluteBoundingBoxRect(const Node&) = 0;
    virtual IntRect absoluteBoundingBoxRectIgnoringTransforms(const Node&) = 0;

    // RenderText.h applyTextTransform(): a renderer's text-transform applied to a string (HTMLSelectElement::itemText()).
    virtual String applyTextTransform(const Style::ComputedStyle&, const String&) = 0;

    // RenderObject::hostWindow() of the node's renderer (HTMLSelectElement::hostWindow(), WPE); null without a renderer.
    virtual HostWindow* hostWindow(const Node&) = 0;

    // Whether the node's renderer is the box that the autoscroll controller is scrolling (DocumentInteraction::autoscrollRenderer()).
    virtual bool isAutoscrollRenderer(const Node&, const RenderBox* autoscrollRenderer) = 0;

protected:
    ~FormControlRendererOperations() = default;
};

} // namespace WebCore
