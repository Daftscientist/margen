/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2001 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2008 Nokia Corporation and/or its subsidiary(-ies)
 * Copyright (C) 2009 Torch Mobile Inc. All rights reserved. (http://www.torchmobile.com/)
 * Copyright (C) 2010, 2011, 2012, 2013 Google Inc. All rights reserved.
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

#include "config.h"
#include "EventDispatcher.h"
#include "FrameViewRetention.h" // keeps the view alive across dispatch (dom code never names the view type)

#include "CompositionEvent.h"
#include "EventContext.h"
#include "EventNames.h"
#include "EventPath.h"
#include "HTMLButtonElement.h"
#include "HTMLInputElement.h"
#include "HTMLLabelElement.h"
#include "HTMLSummaryElement.h"
#include "InputEvent.h"
#include "KeyboardEvent.h"
#include "Logging.h"
#include "MouseEvent.h"
#include "NodeDocument.h"
#include "NodeInlinesLight.h"
#include "ScopedEventQueue.h"
#include "ScriptDisallowedScope.h"
#include "Settings.h"
#include "ShadowRoot.h"
#include "TextEvent.h"
#include "TouchEvent.h"
#include <wtf/Scope.h>
#include <wtf/text/TextStream.h>

namespace WebCore {

void EventDispatcher::dispatchScopedEvent(Node& node, Event& event)
{
    // Need to set the target here so the scoped event queue knows which node to dispatch to.
    RefPtr target = EventPath::eventTargetRespectingTargetRules(node);
    ASSERT(target);
    event.setTarget(target.copyRef());
    ScopedEventQueue::singleton().enqueueEvent({ event, *target });
}

static bool hasActivationBehavior(Element& element)
{
    // The controls that an element makes for itself, such as the button of a file input, act for that element.
    if (element.isInUserAgentShadowTree() && !is<HTMLSummaryElement>(element))
        return false;
    if (auto* label = dynamicDowncast<HTMLLabelElement>(element))
        return !!label->control();
    if (auto* summary = dynamicDowncast<HTMLSummaryElement>(element))
        return summary->isActiveSummary();
    return element.isLink() || isAnyOf<HTMLButtonElement, HTMLInputElement>(element);
}

// The one element that acts on a click: the nearest in the path with an activation behavior ("activationTarget" in
// https://dom.spec.whatwg.org/#concept-event-dispatch). It is chosen before the listeners run, which may change the tree.
static RefPtr<Element> findActivationTarget(const Event& event, const EventPath& path)
{
    // Not for auxclick: its default handlers all run, as the one of a link around the target, which opens it.
    if (event.type() != eventNames().clickEvent && event.type() != eventNames().DOMActivateEvent)
        return nullptr;

    size_t size = event.bubbles() ? path.size() : std::min<size_t>(path.size(), 1);
    for (size_t i = 0; i < size; ++i) {
        if (RefPtr element = dynamicDowncast<Element>(path.contextAt(i).node()); element && hasActivationBehavior(*element))
            return element;
    }
    return nullptr;
}

static void callDefaultEventHandlersInBubblingOrder(Event& event, const EventPath& path, const Element* activationTarget)
{
    if (path.isEmpty())
        return;

    // Non-bubbling events call only one default event handler, the one for the target.
    Ref rootNode { *path.contextAt(0).node() };
    rootNode->defaultEventHandler(event);

    if (event.defaultHandled() || !event.bubbles() || event.defaultPrevented() || rootNode.ptr() == activationTarget)
        return;

    size_t size = path.size();
    for (size_t i = 1; i < size; ++i) {
        Ref currentNode { *path.contextAt(i).node() };
        currentNode->defaultEventHandler(event);
        if (event.defaultPrevented() || event.defaultHandled() || currentNode.ptr() == activationTarget)
            return;
    }
}

static bool NODELETE isInShadowTree(EventTarget* target)
{
    auto* node = dynamicDowncast<Node>(target);
    return node && node->isInShadowTree();
}

static void dispatchEventInDOM(Event& event, const EventPath& path, const Document::EventListenerCounts& listenerCounts)
{
    if (listenerCounts.hasCapturing()) {
        // Invoke capturing event listeners in the reverse order.
        for (size_t i = path.size(); i > 0; --i) {
            const EventContext& eventContext = path.contextAt(i - 1);
            if (eventContext.currentTarget() == eventContext.target())
                event.setEventPhase(Event::AT_TARGET);
            else
                event.setEventPhase(Event::CAPTURING_PHASE);
            eventContext.handleLocalEvents(event, EventTarget::EventInvokePhase::Capturing);
            if (event.propagationStopped())
                return;
        }
    }

    // Invoke bubbling event listeners. (We don't use listenerCounts here as handleLocalEvents()
    // needs to update event and it's highly unlikely there's no bubble listeners.)
    size_t size = path.size();
    for (size_t i = 0; i < size; ++i) {
        const EventContext& eventContext = path.contextAt(i);
        if (eventContext.currentTarget() == eventContext.target())
            event.setEventPhase(Event::AT_TARGET);
        else if (event.bubbles())
            event.setEventPhase(Event::BUBBLING_PHASE);
        else
            continue;
        eventContext.handleLocalEvents(event, EventTarget::EventInvokePhase::Bubbling);
        if (event.propagationStopped())
            return;
    }
}

static bool shouldSuppressEventDispatchInDOM(Node& node, Event& event)
{
    if (!event.isTrusted())
        return false;

    RefPtr host = node.document().host();
    if (!host || !host->mainFrameShouldSuppressTextInputFromEditing())
        return false;

    if (auto* textEvent = dynamicDowncast<TextEvent>(event))
        return textEvent->isKeyboard() || textEvent->isComposition();

    return isAnyOf<CompositionEvent, InputEvent, KeyboardEvent>(event);
}

static Document::EventListenerCounts eventListenerCounts(const Document& document, const Event& event)
{
    auto counts = document.eventListenerCountsOfType(event.type());
    if (counts.capturing && counts.bubbling)
        return counts;

    auto legacyType = EventTarget::legacyTypeForEvent(event);
    if (legacyType.isNull())
        return counts;

    auto legacyCounts = document.eventListenerCountsOfType(legacyType);
    if (!counts.capturing)
        counts.capturing = legacyCounts.capturing;
    if (!counts.bubbling)
        counts.bubbling = legacyCounts.bubbling;

    return counts;
}

static void resetAfterDispatchInShadowTree(Event& event)
{
    event.setTarget(nullptr);
    event.setRelatedTarget(nullptr);
    // FIXME: We should also clear the event's touch target list.
}

void EventDispatcher::dispatchEvent(Node& node, Event& event)
{
    ASSERT_WITH_SECURITY_IMPLICATION(ScriptDisallowedScope::InMainThread::isEventDispatchAllowedInSubtree(node));

    LOG_WITH_STREAM(Events, stream << "EventDispatcher::dispatchEvent " << event << " on node " << node);

    Ref protectedNode { node };
    Ref document = node.document();
    FrameViewRetention protectedView { document->boundHost() };

    auto typeInfo = eventNames().typeInfoForEvent(event.type());
    auto listenerCounts = eventListenerCounts(document, event);


    bool targetOrRelatedTargetIsInShadowTree = node.isInShadowTree() || isInShadowTree(event.relatedTarget());
    // FIXME: We should also check touch target list.
    bool hasNoEventListenerOrDefaultEventHandler = !listenerCounts.hasAny() && !typeInfo.hasDefaultEventHandler() && !node.document().hasConnectedPluginElements();
    if (hasNoEventListenerOrDefaultEventHandler && !targetOrRelatedTargetIsInShadowTree) {
        event.resetBeforeDispatch();
        event.setTarget(RefPtr { EventPath::eventTargetRespectingTargetRules(node) });
        return;
    }

    EventPath eventPath { node, event };

    if (event.isTrusted() && is<MouseEvent>(event)
        && (typeInfo.type() == EventType::mousedown || typeInfo.type() == EventType::mouseup || typeInfo.type() == EventType::click || typeInfo.type() == EventType::dblclick)) {
        eventPath.adjustForDisabledFormControl();
    }

    bool shouldClearTargetsAfterDispatch = false;
    for (size_t i = eventPath.size(); i > 0; --i) {
        const EventContext& eventContext = eventPath.contextAt(i - 1);
        // FIXME: We should also set shouldClearTargetsAfterDispatch to true if an EventTarget object in eventContext's touch target list
        // is a node and its root is a shadow root.
        if (eventContext.target()) {
            shouldClearTargetsAfterDispatch = isInShadowTree(eventContext.target()) || isInShadowTree(eventContext.relatedTarget());
            break;
        }
    }

    if (hasNoEventListenerOrDefaultEventHandler) {
        event.resetBeforeDispatch();
        // Use the retargeted target from the outermost event path context,
        // since the EventPath applies retargeting across shadow boundaries.
        // The path may be empty if adjustForDisabledFormControl() truncated it.
        if (!eventPath.isEmpty()) {
            event.setTarget(RefPtr { eventPath.last().target() });
            if (shouldClearTargetsAfterDispatch)
                resetAfterDispatchInShadowTree(event);
        }
        return;
    }

    event.resetBeforeDispatch();

    event.setTarget(RefPtr { EventPath::eventTargetRespectingTargetRules(node) });
    if (!event.target())
        return;

    InputElementClickState clickHandlingState;
    clickHandlingState.trusted = event.isTrusted();

    RefPtr inputForLegacyPreActivationBehavior = dynamicDowncast<HTMLInputElement>(node);
    RefPtr activationTarget = findActivationTarget(event, eventPath);
    if (!inputForLegacyPreActivationBehavior && isAnyClick(event))
        inputForLegacyPreActivationBehavior = dynamicDowncast<HTMLInputElement>(activationTarget.get());
    if (inputForLegacyPreActivationBehavior
        && (!event.isTrusted() || !inputForLegacyPreActivationBehavior->isDisabledFormControl())) {
        inputForLegacyPreActivationBehavior->willDispatchEvent(event, clickHandlingState);
    }

    if (!event.propagationStopped() && !eventPath.isEmpty() && !shouldSuppressEventDispatchInDOM(node, event) && listenerCounts.hasAny()) {
        event.setEventPath(eventPath);
        dispatchEventInDOM(event, eventPath, listenerCounts);
    }

    event.resetAfterDispatch();

    if (clickHandlingState.stateful)
        inputForLegacyPreActivationBehavior->didDispatchClickEvent(event, clickHandlingState);

    // Call default event handlers. While the DOM does have a concept of preventing
    // default handling, the detail of which handlers are called is an internal
    // implementation detail and not part of the DOM.
    if (typeInfo.hasDefaultEventHandler() && !event.defaultPrevented() && !event.defaultHandled() && !event.isDefaultEventHandlerIgnored()) {
        // FIXME: Not clear why we need to reset the target for the default event handlers.
        // We should research this, and remove this code if possible.
        RefPtr finalTarget = event.target();
        event.setTarget(RefPtr { EventPath::eventTargetRespectingTargetRules(node) });
        callDefaultEventHandlersInBubblingOrder(event, eventPath, activationTarget.get());
        event.setTarget(WTF::move(finalTarget));
    }

    if (shouldClearTargetsAfterDispatch)
        resetAfterDispatchInShadowTree(event);
}

template<typename T>
static void dispatchEventWithType(std::span<T* const> targets, Event& event)
{
    ASSERT(targets.size() >= 1);
    ASSERT(targets.front());

    EventPath eventPath { targets };
    event.setTarget(RefPtr { targets.front() });
    event.setEventPath(eventPath);
    event.resetBeforeDispatch();
    // Listeners are not tracked through document so pass { 1, 1 } as listener counts.
    dispatchEventInDOM(event, eventPath, { 1, 1 });
    event.resetAfterDispatch();
}

void EventDispatcher::dispatchEvent(std::span<EventTarget* const> targets, Event& event)
{
    dispatchEventWithType<EventTarget>(targets, event);
}

}
