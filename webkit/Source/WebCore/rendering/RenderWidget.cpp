/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2004-2022 Apple Inc. All rights reserved.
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

#include "config.h"
#include "RenderWidget.h"

#include "AXNotificationSink.h"
#include "BackgroundPainter.h"
#include "DocumentSecurityOrigin.h"
#include "FloatRoundedRect.h"
#include "HTMLFrameOwnerElement.h"
#include "HitTestResult.h"
#include "LocalFrameViewBase.h"
#include "RenderBox.h"
#include "RenderBoxInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderElementInlines.h"
#include "RenderLayer.h"
#include "RenderLayerBacking.h"
#include "RenderLayerScrollableArea.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "RenderWidgetInlines.h"
#include "SecurityOrigin.h"
#include <WebCore/RenderReplacedStageClients.h>
#include <WebCore/RenderReplacedStageState.h>
#include <wtf/Ref.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderWidget);

static HashMap<SingleThreadWeakRef<const Widget>, SingleThreadWeakRef<RenderWidget>>& NODELETE widgetRendererMap()
{
    static NeverDestroyed<HashMap<SingleThreadWeakRef<const Widget>, SingleThreadWeakRef<RenderWidget>>> staticWidgetRendererMap;
    return staticWidgetRendererMap;
}

unsigned WidgetHierarchyUpdatesSuspensionScope::s_widgetHierarchyUpdateSuspendCount = 0;
bool WidgetHierarchyUpdatesSuspensionScope::s_haveScheduledWidgetToMove = false;

WidgetHierarchyUpdatesSuspensionScope::WidgetToParentMap& WidgetHierarchyUpdatesSuspensionScope::widgetNewParentMap()
{
    static NeverDestroyed<WidgetToParentMap> map;
    return map;
}

void WidgetHierarchyUpdatesSuspensionScope::moveWidgets()
{
    ASSERT(s_haveScheduledWidgetToMove);
    while (!widgetNewParentMap().isEmpty()) {
        auto map = std::exchange(widgetNewParentMap(), { });
        for (auto& entry : map) {
            Ref child = entry.key;
            RefPtr currentParent = child->parent();
            CheckedPtr newParent = entry.value.get();
            if (newParent != currentParent) {
                if (currentParent)
                    currentParent->removeChild(child);
                if (newParent)
                    newParent->addChild(child);
            }
        }
    }
    s_haveScheduledWidgetToMove = false;
}

static void moveWidgetToParentSoon(Widget& child, LocalFrameViewBase* parent)
{
    if (!WidgetHierarchyUpdatesSuspensionScope::isSuspended()) {
        if (parent)
            parent->addChild(child);
        else
            child.removeFromParent();
        return;
    }
    WidgetHierarchyUpdatesSuspensionScope::scheduleWidgetToMove(child, parent);
}

RenderWidget::RenderWidget(Type type, HTMLFrameOwnerElement& element, Style::ComputedStyle&& style)
    : RenderReplaced(type, element, WTF::move(style), ReplacedFlag::IsWidget)
{
    relaxAdoptionRequirement();
    setInline(false);
}

void RenderWidget::willBeDestroyed()
{
    if (CheckedPtr cache = protect(document())->axSink()) {
        if (CheckedPtr parent = this->parent())
            cache->childrenChanged(*parent);
        cache->remove(*this);
    }

    if (renderTreeBeingDestroyed() && document().backForwardCacheState() == Document::NotInBackForwardCache && m_widget)
        protect(m_widget)->willBeDestroyed();

    setWidget(nullptr);

    RenderReplaced::willBeDestroyed();
}

RenderWidget::~RenderWidget() = default;

// Forwarding members (G5 E): the original signatures stay here (vtable slots and every caller outside
// the halves). The bodies are RenderWidget::<name>Implementation in layout/algorithms/g5/e/ and
// paint/g5/e/, reached through the typed families (rendering/stage/e/RenderReplacedStageClients.h).

void RenderWidget::layout()
{
    renderReplacedLayoutClient(*this).layout(*this);
}

void RenderWidget::paint(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    renderReplacedPaintClient(*this).paint(*this, paintInfo, paintOffset);
}

FloatSize RenderWidget::preferredAspectRatioAsSize() const
{
    return renderReplacedLayoutClient(*this).preferredAspectRatioAsSize(*this);
}

// Widgets are always placed on integer boundaries, so rounding the size is actually
// the desired behavior. This function is here because it's otherwise seldom what we
// want to do with a LayoutRect.
static inline IntRect NODELETE roundedIntRect(const LayoutRect& rect)
{
    return IntRect(roundedIntPoint(rect.location()), roundedIntSize(rect.size()));
}

bool RenderWidget::setWidgetGeometry(const LayoutRect& frame)
{
    IntRect clipRect = roundedIntRect(enclosingLayer()->childrenClipRect());
    IntRect newFrameRect = roundedIntRect(frame);
    IntRect oldFrameRect = protect(m_widget)->frameRect();
    bool clipChanged = m_clipRect != clipRect;
    bool boundsChanged = oldFrameRect != newFrameRect;

    if (!boundsChanged && !clipChanged)
        return false;

    m_clipRect = clipRect;

    WeakPtr weakThis { *this };
    // These calls *may* cause this renderer to disappear from underneath...
    if (boundsChanged)
        protect(m_widget)->setFrameRect(newFrameRect);
    else if (clipChanged)
        protect(m_widget)->clipRectChanged();
    // ...so we follow up with a sanity check.
    if (!weakThis)
        return true;

    if (boundsChanged)
        view().compositor().widgetDidChangeSize(*this);

    return oldFrameRect.size() != newFrameRect.size();
}

bool RenderWidget::updateWidgetGeometry()
{
    if (!protect(m_widget)->transformsAffectFrameRect())
        return setWidgetGeometry(absoluteContentBox());

    LayoutRect contentBox = contentBoxRect();
    LayoutRect absoluteContentBox(localToAbsoluteQuad(FloatQuad(contentBox)).boundingBox());
    if (is<FrameView>(m_widget)) {
        contentBox.setLocation(absoluteContentBox.location());
        return setWidgetGeometry(contentBox);
    }

    return setWidgetGeometry(absoluteContentBox);
}

void RenderWidget::setWidget(RefPtr<Widget>&& widget)
{
    if (widget == m_widget)
        return;

    if ((m_widget && m_widget->isRemoteFrameView()) != (widget && widget->isRemoteFrameView()))
        protect(frameOwnerElement())->scheduleInvalidateStyleAndLayerComposition();

    if (RefPtr oldWidget = m_widget) {
        moveWidgetToParentSoon(*oldWidget, nullptr);
        view().frameView().willRemoveWidgetFromRenderTree(*oldWidget);
        widgetRendererMap().remove(*oldWidget);
        m_widget = nullptr;
    }
    m_widget = widget;
    if (widget) {
        widgetRendererMap().add(*widget, *this);
        view().frameView().didAddWidgetToRenderTree(*m_widget);
        // If we've already received a layout, apply the calculated space to the
        // widget immediately, but we have to have really been fully constructed.
        if (hasInitializedStyle()) {
            if (!needsLayout()) {
                WeakPtr weakThis { *this };
                updateWidgetGeometry();
                if (!weakThis)
                    return;
            }

            if (style().usedVisibility() != Visibility::Visible)
                widget->hide();
            else {
                widget->show();
                repaint();
            }
            if (CheckedPtr cache = protect(document())->axSink())
                cache->onWidgetVisibilityChanged(*this);
        }
        moveWidgetToParentSoon(*widget, &view().frameView());
    }

    if (CheckedPtr cache = protect(document())->axSink())
        cache->childrenChanged(*this);
}

void RenderWidget::styleDidChange(Style::Difference diff, const Style::ComputedStyle* oldStyle)
{
    RenderReplaced::styleDidChange(diff, oldStyle);
    if (m_widget) {
        if (style().usedVisibility() != Visibility::Visible)
            protect(m_widget)->hide();
        else
            protect(m_widget)->show();

        if (CheckedPtr cache = protect(document())->axSink())
            cache->onWidgetVisibilityChanged(*this);
    }

    // If this is an iframe and the zoom property changed, notify the iframe's content frame
    // to trigger a resize event since devicePixelRatio will have changed.
    if (oldStyle && oldStyle->zoom() != style().zoom()) {
        if (RefPtr frameView = dynamicDowncast<LocalFrameViewBase>(m_widget.get())) {
            frameView->host().deviceOrPageScaleFactorChanged();
            frameView->host().scheduleResizeEventIfNeeded();
        }
    }
}

void RenderWidget::setOverlapTestResult(bool isOverlapped)
{
    ASSERT(m_widget);
    downcast<LocalFrameViewBase>(*protect(m_widget)).setIsOverlapped(isOverlapped);
}

RenderWidget::ChildWidgetState RenderWidget::updateWidgetPosition()
{
    if (!m_widget)
        return ChildWidgetState::Destroyed;

    WeakPtr weakThis { *this };
    bool widgetSizeChanged = updateWidgetGeometry();
    if (!weakThis || !m_widget)
        return ChildWidgetState::Destroyed;

    // if the frame size got changed, or if view needs layout (possibly indicating
    // content size is wrong) we have to do a layout to set the right widget size.
    if (RefPtr frameView = dynamicDowncast<LocalFrameViewBase>(*m_widget)) {
        // Check the frame's page to make sure that the frame isn't in the process of being destroyed.
        RefPtr protectedHost = frameView->host().documentHost();
        if ((widgetSizeChanged || frameView->needsLayout())
            && frameView->host().pageSettings()
            && frameView->document())
            frameView->layoutContext().layout();
    }
    return ChildWidgetState::Valid;
}

IntRect RenderWidget::windowClipRect() const
{
    Ref frameView = view().frameView();
    return intersection(frameView->contentsToWindow(m_clipRect), frameView->windowClipRect());
}

void RenderWidget::setSelectionState(HighlightState state)
{
    // The selection state for our containing block hierarchy is updated by the base class call.
    RenderReplaced::setSelectionState(state);

    if (m_widget)
        protect(m_widget)->setIsSelected(isSelected());
}

RenderWidget* RenderWidget::find(const Widget& widget)
{
    return widgetRendererMap().get(&widget);
}

bool RenderWidget::nodeAtPoint(const HitTestRequest& request, HitTestResult& result, const HitTestLocation& locationInContainer, const LayoutPoint& accumulatedOffset, HitTestAction action)
{
    auto shouldHitTestChildFrameContent = request.allowsChildFrameContent() || (request.allowsVisibleChildFrameContent() && visibleToHitTesting(request));
    RefPtr childFrameView = dynamicDowncast<LocalFrameViewBase>(widget());
    if (shouldHitTestChildFrameContent && childFrameView && childFrameView->renderView()) {
        LayoutPoint adjustedLocation = accumulatedOffset + location();
        LayoutPoint contentOffset = LayoutPoint(borderLeft() + paddingLeft(), borderTop() + paddingTop()) - toIntSize(childFrameView->scrollPosition());
        HitTestLocation newHitTestLocation(locationInContainer, -adjustedLocation - contentOffset);
        HitTestRequest newHitTestRequest(request.type() | HitTestRequest::Type::ChildFrameHitTest);
        HitTestResult childFrameResult(newHitTestLocation);

        RefPtr document = childFrameView->document();
        if (!document)
            return false;
        bool isInsideChildFrame = document->hitTest(newHitTestRequest, newHitTestLocation, childFrameResult);

        if (request.resultIsElementList())
            result.append(childFrameResult, request);
        else if (isInsideChildFrame)
            result = childFrameResult;

        if (isInsideChildFrame)
            return true;
    }

    bool hadResult = result.innerNode();
    bool inside = RenderReplaced::nodeAtPoint(request, result, locationInContainer, accumulatedOffset, action);

    // Check to see if we are really over the widget itself (and not just in the border/padding area).
    if ((inside || result.isRectBasedTest()) && !hadResult && result.innerNode() == &frameOwnerElement())
        result.setIsOverWidget(contentBoxRect().contains(result.localPoint()));
    return inside;
}

bool RenderWidget::requiresLayer() const
{
    return RenderReplaced::requiresLayer() || requiresAcceleratedCompositing();
}

bool RenderWidget::requiresAcceleratedCompositing() const
{
    // If this is a renderer with a contentDocument and that document needs a layer, then we need a layer.
    if (auto* contentDocument = frameOwnerElement().contentDocument()) {
        if (RenderView* view = renderViewOf(*contentDocument))
            return view->usesCompositing();
    }

    if (widget() && widget()->isRemoteFrameView())
        return true;

    return false;
}

bool RenderWidget::shouldInvalidateContentWidths() const
{
    if (RenderReplaced::shouldInvalidateContentWidths())
        return true;
    return embeddedSVGRoot();
}

RenderReplaced* RenderWidget::embeddedSVGRoot() const
{
    // Only <embed> and <object> hosted an SVG document in a widget, and those elements are no longer created.
    return nullptr;
}

} // namespace WebCore
