// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/AbstractThreadSafeRefCountedAndCanMakeWeakPtr.h>
#include <wtf/AbstractCanMakeCheckedPtr.h>
#include <wtf/CheckedPtr.h>
#include <wtf/WeakPtr.h>
#include <wtf/Function.h>
#include <wtf/MonotonicTime.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/Seconds.h>
#include <WebCore/AXNotifications.h>
#include <WebCore/ForceLayout.h>

namespace WebCore {

class IntRect;
class Document; class Element; class HTMLDetailsElement; class HTMLElement; class HTMLInputElement; class HTMLSelectElement;
class HTMLSlotElement; class HTMLTextFormControlElement; class Node; class QualifiedName; class RenderBlockFlow;
class RenderElement; class RenderObject; class RenderText; class RenderWidget; class Widget; struct AriaNotifyOptions;
class TextControlClassifier;
namespace Style { class ComputedStyle; enum class Change : uint8_t; struct Difference; }

enum class PostTarget { Element, ObservableParent };

class AXNotificationSink : public CanMakeWeakPtr<AXNotificationSink>, public AbstractCanMakeCheckedPtr {
public:
    virtual ~AXNotificationSink() = default;
    static bool accessibilityEnabled();            // dom-level flag; AXObjectCache::enableAccessibility() sets it
    static void setAccessibilityEnabled(bool);
    static bool isRelationAttribute(const QualifiedName&); // moved from AXObjectCache (pure attribute table)

    // tree and renderer lifecycle
    virtual void childrenChanged(Node&) = 0;
    virtual void childrenChanged(RenderObject&, RenderObject* newChild = nullptr) = 0;
    virtual void remove(Node&) = 0;
    virtual void remove(RenderObject&) = 0;
    virtual void onRendererCreated(Node&) = 0;
    virtual void onLaidOutInlineContent(const RenderBlockFlow&) = 0;
    virtual void onWidgetVisibilityChanged(RenderWidget&) = 0;
    virtual void onInertOrVisibilityChange(RenderElement&) = 0;
    virtual void onPaint(const RenderObject&, IntRect&&) const = 0;
    virtual void onPaint(const Widget&, IntRect&&) const = 0;
    virtual void onPaint(const RenderText&, size_t lineIndex) = 0;
    virtual void willUpdateObjectRegions() = 0;
    // style changes
    virtual void onStyleChange(Element&, OptionSet<Style::Change>, const Style::ComputedStyle* oldStyle, const Style::ComputedStyle* newStyle) = 0;
    virtual void onStyleChange(RenderText&, Style::Difference, const Style::ComputedStyle* oldStyle, const Style::ComputedStyle& newStyle) = 0;
    // HasEditableAXRole editing policy (U4): the DOM walks ancestors (EditableRootWalk.h); the cache
    // supplies only the text-control classifier.
    virtual TextControlClassifier& editableRootTextControlClassifier() = 0;

    // attributes, relations, state
    virtual void deferAttributeChangeIfNeeded(Element&, const QualifiedName&, const AtomString& oldValue, const AtomString& newValue) = 0;
    virtual void updateRelations(Element&, const QualifiedName&) = 0;
    virtual void trackRelationAttributeElement(Element&) = 0;
    virtual void handleReferenceTargetChanged() = 0;
    virtual void valueChanged(Element&) = 0;
    virtual void checkedStateChanged(Element&) = 0;
    virtual void onValidityChange(Element&) = 0;
    virtual void onSelectedOptionChanged(Element&) = 0;
    virtual void onSelectedOptionChanged(HTMLSelectElement&, int optionIndex) = 0;
    virtual void onRadioGroupMembershipChanged(HTMLElement&) = 0;
    virtual void onPopoverToggle(const HTMLElement&) = 0;
    virtual void onDetailsSummarySlotChange(const HTMLDetailsElement&) = 0;
    virtual void onSlottedContentChange(const HTMLSlotElement&) = 0;
    virtual void onTextSecurityChanged(HTMLInputElement&) = 0;
    virtual void autofillTypeChanged(HTMLInputElement&) = 0;
    virtual void setWillPresentDatePopover(bool) = 0;
    virtual void onTitleChange(Document&) = 0;
    virtual void handlePageEditibilityChanged(Document&) = 0;
    virtual void onFocusChange(Element* oldElement, Element* newElement) = 0;
    virtual void onEventListenerAdded(Node&, const AtomString& eventType) = 0;
    virtual void onEventListenerRemoved(Node&, const AtomString& eventType) = 0;
    virtual void onEditableTextValueChanged(Node&) = 0;
    virtual void deferRecomputeIsIgnored(Element*) = 0;
    virtual void deferRecomputeIsIgnoredIfNeeded(Element*) = 0;
    virtual void deferSelectedChildrenChangedIfNeeded(Element&) = 0;
    virtual void deferTextChangedIfNeeded(Node*) = 0;
    virtual void deferTextReplacementNotificationForTextControl(HTMLTextFormControlElement&, const String& previousValue) = 0;
    virtual void postARIANotifyNotification(Node&, const String&, const AriaNotifyOptions&) = 0;
    virtual void postNotification(Node*, AXNotification, PostTarget = PostTarget::Element) = 0;       // AXNotification enum: P0 moves AXNotifications.h to dom/
    virtual void postNotification(RenderObject*, AXNotification, PostTarget = PostTarget::Element) = 0;
    virtual void performDeferredCacheUpdate(ForceLayout) = 0;
};

} // namespace WebCore
