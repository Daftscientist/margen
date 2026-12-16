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
class RenderElement; class RenderObject; class RenderText; class RenderView; class RenderWidget; class Widget; struct AriaNotifyOptions;
class TextControlClassifier;
// G7 P0A: forward declarations for the pagerun-to-axtree operations below.
class LocalFrame; class Position; class RemoteFrame; class Scrollbar; class ScrollView; class VisiblePosition; class VisibleSelection;
struct AXTextReplacement; struct AXTextStateChangeIntent; struct AXTreeData; struct VisiblePositionRange;
enum class ActivityState : uint16_t;
enum class AXStreamOptions : uint16_t;
enum class AXTextEditType : uint8_t;
namespace Style { class ComputedStyle; enum class Change : uint8_t; struct Difference; }

enum class PostTarget { Element, ObservableParent };

// Loading milestones of a frame, as the loader reports them (FrameLoader::prepareForLoadStart, checkLoadCompleteForThisFrame).
// Moved here from accessibility/AXObjectCache.h (G7 AXN1) so the loader can name them without including accessibility.
enum class AXLoadingEvent : uint8_t {
    Started,
    Reloaded,
    Failed,
    Finished
};

// The state of an input method composition, as the editing runtime reports it (Editor::setComposition, confirmComposition).
// G7 AXN2: the sink's own vocabulary, so the editor needs no accessibility header. accessibility/AXCoreObject.h keeps its
// CompositionState with the same three values; AXObjectCache converts.
enum class TextCompositionState : uint8_t { Started, InProgress, Ended };

class AXNotificationSink : public CanMakeWeakPtr<AXNotificationSink>, public AbstractCanMakeCheckedPtr {
public:
    virtual ~AXNotificationSink() = default;
    static bool accessibilityEnabled();            // dom-level flag; AXObjectCache::enableAccessibility() sets it
    static void setAccessibilityEnabled(bool);
    // G7 P0A (PR #28 finding 3): dom-level reads of the AX mode flags that pagerun consults today through AXObjectCache
    // statics (EventHandler.cpp:4454/4462, Page.cpp and LocalFrameView.cpp isolated tree, TextCheckingHelper.cpp:619).
    // AXObjectCache sets them where it sets its own state; callers switch to these in AXN1, AXN2 and LFV.
    static bool accessibilityEnhancedUserInterfaceEnabled();   // AXObjectCache::setEnhancedUserInterfaceAccessibility sets it
    static void setAccessibilityEnhancedUserInterfaceEnabled(bool);
    static bool isIsolatedTreeEnabled();                       // true in AccessibilityMode::AXThread; attemptModeTransition sets it
    static void setIsolatedTreeEnabled(bool);
    static bool shouldSpellCheck();                            // true unless the platform AX layer clears it (the Mac override of AXObjectCache::shouldSpellCheck)
    static void setShouldSpellCheck(bool);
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

    // ---- G7 P0A: operations that the page runtime (pagerun) calls instead of naming AXObjectCache (S2, S4) ----
    // Each AXObjectCache override forwards to the existing method with the same arguments. Callers null-check the
    // sink exactly where they null-check existingAXObjectCache() today.
    //
    // Operation inventory (operation: the pagerun call site it replaces):
    // page/Page.cpp
    virtual AXTreeData treeData(std::optional<OptionSet<AXStreamOptions>> = std::nullopt) = 0;   // Page::accessibilityTreeData
    virtual void onPageLoadProgress(double estimatedProgress) = 0;                              // Page::progressEstimateChanged (updateLoadingProgress)
    virtual void onPageLoadComplete() = 0;                                                      // Page::progressFinished (loadingFinished)
    virtual void onPageActivityStateChange(OptionSet<ActivityState>) = 0;                       // Page::setActivityState
    virtual void onPostRenderingUpdate() = 0;                                                   // Page::doAfterUpdateRendering
    virtual void onAccessibilityPaintStarted() = 0;                                             // Page::doAfterUpdateRendering (no-op without the isolated tree)
    virtual void onAccessibilityPaintFinished() = 0;                                            // Page::doAfterUpdateRendering (no-op without the isolated tree)
    virtual void scheduleObjectRegionsUpdate(bool scheduleImmediately = false) = 0;             // Page::shouldUpdateAccessibilityRegions (no-op without the isolated tree)
    // page/FocusController.cpp
    virtual void onRemoteFrameGainedFocus(RemoteFrame&) = 0;                                    // FocusController::setFocusedFrame
    virtual void onDocumentInitialFocus(Node&) = 0;                                             // FocusController::setInitialFocus
    // page/EventHandler.cpp
    virtual void onDragEvent(Element&, const AtomString& eventType) = 0;                        // EventHandler::dispatchDragEvent (dragstart/end/enter/leave/drop)
    virtual void onDragElementChanged(Element* oldElement, Element* newElement) = 0;            // EventHandler::setDragStateSource
    // page/LocalFrameView.cpp
    virtual void onLayoutComplete(RenderObject&) = 0;                                           // LocalFrameView::didLayout (layout root)
    virtual void handleScrolledToAnchor(const Node&) = 0;                                       // LocalFrameView::scrollToAnchor
    virtual void onScrollbarUpdate(ScrollView&) = 0;                                            // LocalFrameView::didAddScrollbar, willRemoveScrollbar
    virtual void remove(Widget&) = 0;                                                           // LocalFrameView::removeFromAXObjectCache, willRemoveScrollbar (the scrollbar)
    virtual void onScrollbarFrameRectChange(const Scrollbar&) = 0;                              // LocalFrameView::scrollbarFrameRectChanged
    // page/DocumentPageRuntime.cpp
    virtual void prepareForDocumentDestruction(const Document&) = 0;                            // Document::willBeRemovedFromFrame
    virtual void onTopDocumentLoaded(RenderView&) = 0;                                          // Document::implicitClose (DocumentPageRuntime.cpp, PLATFORM(COCOA/WIN/GTK))
    virtual void onNonTopDocumentLoaded(RenderView&) = 0;                                       // same, for a document that is not the top document
    // loader/FrameLoader.cpp
    virtual void frameLoadingEventNotification(LocalFrame*, AXLoadingEvent) = 0;                // FrameLoader::prepareForLoadStart, checkLoadCompleteForThisFrame
    // editing/FrameSelection.cpp
    virtual void setTextSelectionIntent(const AXTextStateChangeIntent&) = 0;                    // FrameSelection::modify
    virtual void onFrameSelectionFocusedOrActiveStateChanged(Document&) = 0;                    // FrameSelection::focusedOrActiveStateChanged
    virtual void postTextStateChange(const Position&, const AXTextStateChangeIntent&, const VisibleSelection&) = 0; // FrameSelection::notifyAccessibilityForSelectionChange (ATSPI)
    // editing/Editor.cpp, EditCommand.cpp, TypingCommand.cpp, CompositeEditCommand.cpp, ReplaceSelectionCommand.cpp
    virtual void onTextCompositionChange(Node&, TextCompositionState, bool valid, const String&, size_t compositionStart, bool isHandlingAcceptedCandidate) = 0; // Editor::setComposition (both overloads)
    virtual void onAutocorrectionOccured(Element&) = 0;                                         // Editor::markAndReplaceFor
    virtual void postTextStateChange(Node*, AXTextEditType, const String&, const VisiblePosition&) = 0;             // Editor::postTextStateChangeNotificationForCut, EditCommand::postTextStateChangeNotification, CompositeEditCommand (undo/redo)
    virtual void postTextReplacement(Node*, AXTextEditType deletionType, const String& deletedText, AXTextEditType insertionType, const String& insertedText, const VisiblePosition&) = 0; // CompositeEditCommand (undo/redo replace)
    virtual void postTextReplacement(const AXTextReplacement&, const String& insertedText) = 0;                     // AccessibilityReplacedText users: Editor::replaceSelectionWithFragment, TypingCommand::insertTextAndNotifyAccessibility and the line-break inserts, ReplaceSelectionCommand::completeHTMLReplacement
    // G7 AXN2: the text that accessibility reports for a range (list-marker text included, U+FFFC for each replaced element
    // that has an accessibility object). The editing runtime puts it into the text-change notifications above.
    virtual String accessibilityText(const VisiblePositionRange&) = 0;            // AccessibilityObject::stringForVisiblePositionRange users: Editor (paste, cut), TypingCommand (deletion), CompositeEditCommand (undo/redo)
};

} // namespace WebCore
