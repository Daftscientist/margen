// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"

#include "Color.h"
#include "FormControlRendererOperations.h"
#include "IntRect.h"
#include "IntSize.h"
#include "Node.h"
#include "ElementRendererUpdate.h"
#include "RenderButton.h"
#include "RenderDOMServices.h"
#include "RenderListBox.h"
#include "RenderMenuList.h"
#include "RenderMeter.h"
#include "RenderProgress.h"
#include "RenderText.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

// G3 H2 (C4b): the render-layer side of the select, progress and meter element -> renderer interaction. Every operation is the
// renderer call that html/HTMLSelectElement and its siblings made on the node's renderer, with the same downcast guard.

namespace {

class RenderFormControlOperations final : public FormControlRendererOperations {
public:
    bool hasRendererOfClass(const Node& node, FormControlRendererClass rendererClass) final
    {
        switch (rendererClass) {
        case FormControlRendererClass::ListBox:
            return is<RenderListBox>(node.renderer());
        case FormControlRendererClass::MenuList:
            return is<RenderMenuList>(node.renderer());
        case FormControlRendererClass::Progress:
            return is<RenderProgress>(node.renderer());
        case FormControlRendererClass::Meter:
            return is<RenderMeter>(node.renderer());
        }
        RELEASE_ASSERT_NOT_REACHED();
    }

    std::optional<unsigned> listBoxSize(const Node& node) final
    {
        if (CheckedPtr renderListBox = dynamicDowncast<RenderListBox>(node.renderer()))
            return renderListBox->size();
        return std::nullopt;
    }

    int listBoxIndexAtOffset(const Node& node, const IntSize& offset) final
    {
        if (CheckedPtr renderListBox = dynamicDowncast<RenderListBox>(node.renderer()))
            return renderListBox->listIndexAtOffset(offset);
        return -1;
    }

    bool listBoxCanBeScrolledAndHasScrollableArea(const Node& node) final
    {
        if (CheckedPtr renderListBox = dynamicDowncast<RenderListBox>(node.renderer()))
            return renderListBox->canBeScrolledAndHasScrollableArea();
        return false;
    }

    void listBoxScrollToRevealItem(const Node& node, int listIndex) final
    {
        if (CheckedPtr renderListBox = dynamicDowncast<RenderListBox>(node.renderer()))
            renderListBox->scrollToRevealElementAtListIndex(listIndex);
    }

    void menuListItemBackgroundColor(const Node& node, unsigned listIndex, Color& color, bool& itemHasCustomBackgroundColor) final
    {
        if (CheckedPtr menuList = dynamicDowncast<RenderMenuList>(node.renderer()))
            menuList->getItemBackgroundColor(listIndex, color, itemHasCustomBackgroundColor);
    }

    // RenderMenuList declares clientPaddingLeft/Right on Windows only, and so does the only element-side caller.
    LayoutUnit menuListClientPaddingLeft(const Node& node) final
    {
#if PLATFORM(WIN)
        if (CheckedPtr renderer = dynamicDowncast<RenderMenuList>(node.renderer()))
            return renderer->clientPaddingLeft();
#else
        UNUSED_PARAM(node);
#endif
        return 0_lu;
    }

    LayoutUnit menuListClientPaddingRight(const Node& node) final
    {
#if PLATFORM(WIN)
        if (CheckedPtr renderer = dynamicDowncast<RenderMenuList>(node.renderer()))
            return renderer->clientPaddingRight();
#else
        UNUSED_PARAM(node);
#endif
        return 0_lu;
    }

    IntRect absoluteBoundingBoxRect(const Node& node) final
    {
        CheckedPtr renderer = node.renderer();
        return renderer ? renderer->absoluteBoundingBoxRect() : IntRect { };
    }

    IntRect absoluteBoundingBoxRectIgnoringTransforms(const Node& node) final
    {
        CheckedPtr renderer = node.renderer();
        return renderer ? renderer->absoluteBoundingBoxRectIgnoringTransforms() : IntRect { };
    }

    bool isAutoscrollRenderer(const Node& node, const RenderBox* autoscrollRenderer) final
    {
        return autoscrollRenderer == node.renderer();
    }

    String applyTextTransform(const Style::ComputedStyle& style, const String& text) final
    {
        return WebCore::applyTextTransform(style, text);
    }

    HostWindow* hostWindow(const Node& node) final
    {
        CheckedPtr renderer = node.renderer();
        return renderer ? renderer->hostWindow() : nullptr;
    }
};

} // namespace

FormControlRendererOperations& RenderDOMServices::formControlRenderers()
{
    static NeverDestroyed<RenderFormControlOperations> operations;
    return operations.get();
}

// G3 C4b: the element -> renderer notifications of the form controls (HTMLSelectElement, HTMLFormControlElement, HTMLProgressElement,
// HTMLMeterElement, HTMLButtonElement), delivered through RendererHandle::elementStateDidChange(). Each case is the renderer member
// the element called before; everything else goes to RenderElement (top layer changes) as before.

void RenderListBox::elementStateDidChange(ElementRendererUpdate update)
{
    switch (update) {
    case ElementRendererUpdate::SelectionChanged:
        selectionChanged();
        return;
    case ElementRendererUpdate::OptionsChanged:
        setOptionsChanged(true);
        return;
    case ElementRendererUpdate::UpdateFromElement:
        updateFromElement();
        return;
    default:
        RenderBlockFlow::elementStateDidChange(update);
        return;
    }
}

void RenderMenuList::elementStateDidChange(ElementRendererUpdate update)
{
    switch (update) {
    case ElementRendererUpdate::OptionsChanged:
        setOptionsChanged(true);
        return;
    case ElementRendererUpdate::UpdateFromElement:
        updateFromElement();
        return;
    default:
        RenderFlexibleBox::elementStateDidChange(update);
        return;
    }
}

void RenderProgress::elementStateDidChange(ElementRendererUpdate update)
{
    switch (update) {
    case ElementRendererUpdate::ProgressValue:
    case ElementRendererUpdate::UpdateFromElement:
        updateFromElement();
        return;
    default:
        RenderBlockFlow::elementStateDidChange(update);
        return;
    }
}

void RenderMeter::elementStateDidChange(ElementRendererUpdate update)
{
    switch (update) {
    case ElementRendererUpdate::UpdateFromElement:
        updateFromElement();
        return;
    default:
        RenderBlockFlow::elementStateDidChange(update);
        return;
    }
}

void RenderButton::elementStateDidChange(ElementRendererUpdate update)
{
    switch (update) {
    case ElementRendererUpdate::UpdateFromElement:
        updateFromElement();
        return;
    default:
        RenderFlexibleBox::elementStateDidChange(update);
        return;
    }
}

} // namespace WebCore
