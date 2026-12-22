// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G7 S1/S3 (docs/cut/G7-design.md): the accessibility layer registry and the host interface that
// accessibility (axtree) uses to reach the interaction runtime (pagerun). Pure abstract, forward
// declared types only (G1 D11): this header includes nothing from page/, editing/ or accessibility/.

#include <WebCore/FrameIdentifier.h>
#include <WebCore/PlatformExportMacros.h>
#include <memory>
#include <optional>
#include <wtf/AbstractCanMakeCheckedPtr.h>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/Platform.h>
#include <wtf/RefPtr.h>
#include <wtf/RetainPtr.h>
#include <wtf/Vector.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

class AXNotificationSink;
class Document;
class Element;
class FloatSize;
class Image;
class IntPoint;
class IntRect;
class LayoutRect;
class LocalFrame;
class Node;
class RenderElement;
class RenderObject;
class RenderView;
class RemoteFrame;
class ScrollView;
class SharedBuffer;
class TextCheckerClient;
class VisiblePosition;
class VisibleSelection;
class Widget;
struct ScrollRectToVisibleOptions;
struct SimpleRange;
struct TextCheckingResult;
enum class ActivityState : uint16_t;
enum class FindOption : uint16_t;
enum class RenderingUpdateStep : uint32_t;
enum class TextCheckingType : uint8_t;
enum class UserInterfaceLayoutDirection : bool;
enum class UserTriggered : bool;

// What accessibility needs from the interaction runtime. LIFETIME (PR #28 finding 1): the host is process-lifetime.
// It is installed once (AXN1: one NeverDestroyed<AccessibilityRuntimeHostImpl> that PageRuntimeServicesProvider
// passes to every createSink) and never torn down, so the CheckedPtr that a cache holds cannot outlive it.
// Per-Page state, if an operation ever needs it, is reached through the Document each operation receives. Implemented by pagerun
// (page/AccessibilityRuntimeHostImpl.cpp) with the bodies the AX call sites ran before the cut, and for documents that
// no page runtime owns by accessibility itself (accessibility/AXDetachedRuntimeHost.cpp, the detached answers below).
//
// Every operation is keyed by the Document the AX call site already holds, and resolves its Page and
// Frame from that Document exactly as the call site did (`document->page()`, `document->frame()`), so
// an SVG image's own page is never confused with the page of the cache's top document.
// A Document without a frame or page gives today's detached-document answer: no focus, an empty
// selection, no frame views, and actions that return false.
//
// Operation inventory (operation: the AX call site it replaces, `file: function`):
class AccessibilityRuntimeHost : public AbstractCanMakeCheckedPtr {
public:
    virtual ~AccessibilityRuntimeHost() = default;

    // ---- frames, focus and the page ----
    // AccessibilityObject.cpp: localMainFrame (page->localMainFrame()->document()); SVGImage/main-frame users.
    virtual RefPtr<Document> mainFrameDocument(const Document&) const = 0;
    // AccessibilityNodeObject.cpp: isGrabbed (localMainFrame()->eventHandler().draggingElement()).
    virtual RefPtr<Element> draggingElement(const Document&) const = 0;
    // AccessibilityObject.cpp: focusedUIElementInAnyLocalFrame; AXObjectCache.cpp: focusedObjectForPage, onRemoteFrameGainedFocus
    // (focusController().focusedOrMainFrame()->document()).
    virtual RefPtr<Document> focusedOrMainFrameDocument(const Document&) const = 0;
    // AccessibilityObject.cpp: pressPreservingFocus; AXObjectCache.cpp: focusedObjectForLocalFrame
    // (focusController().localFocusedFrame()->document()).
    virtual RefPtr<Document> localFocusedFrameDocument(const Document&) const = 0;
    // AccessibilityObject.cpp: pressPreservingFocus (is<RemoteFrame>(focusController().focusedFrame())).
    virtual bool isFocusInRemoteFrame(const Document&) const = 0;
    // AXObjectCache.cpp: focusedObjectForPage, focusedObjectForLocalFrame, handleRemoteFrameGainedFocus
    // (dynamicDowncast<RemoteFrame>(focusController().focusedFrame())->view(); null when focus is not in a remote frame or it has no view).
    virtual RefPtr<Widget> focusedRemoteFrameView(const Document&) const = 0;
    // The tests accessibility makes of a document: is it in a frame, and does that frame belong to a page.
    // (`document.frame()` and `document.page()` are page-runtime accessors. The operations below already give the
    // detached answer for a document without them, so these are only for the call sites that branch on it.)
    virtual bool hasFrame(const Document&) const = 0;
    virtual bool hasPage(const Document&) const = 0;
    // AccessibilityRenderObject.cpp: textUnderElement (frame->document() == document: the document is the one its frame shows now,
    // false for a document that a navigation has replaced but that an accessibility object still refers to).
    virtual bool isCurrentDocumentOfItsFrame(const Document&) const = 0;
    // AXObjectCache.cpp: performDeferredCacheUpdate (when the document's frame is the main frame: the documents of every local frame of the
    // page, the main frame first, in tree order, so that their layout can be brought up to date; empty otherwise).
    virtual Vector<Ref<Document>> localFrameTreeDocumentsFromMainFrame(const Document&) const = 0;
    // AXObjectCache.cpp: create (document.frame()->frameID(); nullopt for a document without a frame). The cache keys its
    // isolated tree and frame geometry by it.
    virtual std::optional<FrameIdentifier> frameIdentifier(const Document&) const = 0;
    // AXObjectCache.cpp: frameLoadingEventNotification (frame.document(): the document a frame that the loader reports on shows now,
    // whose render view the loading event is posted for; null if it has none). The frame is the one the sink operation received.
    virtual RefPtr<Document> documentOfFrame(const LocalFrame&) const = 0;
    // AXObjectCache.cpp: onRemoteFrameGainedFocus (remoteFrame.view(); null when it has none). The frame is the one the sink
    // operation received.
    virtual RefPtr<Widget> remoteFrameView(const RemoteFrame&) const = 0;
    // AccessibilityNodeObject.cpp: isFocused; AccessibilityObject.cpp: setFocused;
    // AXObjectCache.cpp: handleActiveDescendantChange (document.frame()->selection().isFocusedAndActive()).
    virtual bool isFocusedAndActive(const Document&) const = 0;
    // AccessibilityObject.cpp: setFocused(true), the body after the isFocusedAndActive() test
    // (chrome().client().focus() and the platform first-responder steps).
    virtual void makeFocusedAndActive(Document&) = 0;
    // AccessibilityObject.cpp: loadingProgress; AXObjectCache.cpp constructor (page->progress().estimatedProgress(); 0 without a page).
    virtual double loadingProgress(const Document&) const = 0;
    // AXObjectCache.cpp constructor (page->activityState(); empty without a page).
    virtual OptionSet<ActivityState> activityState(const Document&) const = 0;
    // AccessibilityObject.cpp: isEditableWebArea (page->isEditable()).
    virtual bool isPageEditable(const Document&) const = 0;
    // AccessibilityNodeObject.cpp: postKeyboardKeysForValueChange (page()->userInterfaceLayoutDirection(); LTR without a page).
    virtual UserInterfaceLayoutDirection userInterfaceLayoutDirection(const Document&) const = 0;
    // AXObjectCache.cpp: handleFocusedUIElementChanged (page->scheduleRenderingUpdate(step)); AXGeometryManager.cpp: scheduleObjectRegionsUpdate.
    virtual void scheduleRenderingUpdate(const Document&, OptionSet<RenderingUpdateStep>) = 0;
    // AccessibilityObject.cpp: convertFrameToSpace (page->chrome().client().isEmptyChromeClient()).
    virtual bool isEmptyChromeClient(const Document&) const = 0;
    // AccessibilityObject.cpp: convertFrameToSpace (page->chrome().rootViewToAccessibilityScreen(rect)).
    virtual IntRect rootViewToAccessibilityScreen(const Document&, const IntRect&) const = 0;
    // AXObjectCache.cpp: mapScreenPointToPagePoint (the body, with the document of the cache).
    virtual IntPoint mapScreenPointToPagePoint(const Document&, const IntPoint& screenRelativePoint) const = 0;
    // (No AT-SPI root here: the AT-SPI bridge stores and reads its per-page root object itself, through Page.)

    // ---- selection ----
    // AccessibilityObject.cpp: misspellingRanges, misspellingRange (frame->selection().selection(); an empty selection without a frame);
    // AccessibilityNodeObject.cpp: selectedVisiblePositionRange.
    virtual VisibleSelection selection(const Document&) const = 0;
    // AccessibilityObject.cpp: misspellingRanges, replaceTextInRange, performTextOperation
    // (frame->selection().setSelectedRange(range, Affinity::Downstream, ShouldCloseTyping::Yes, userTriggered)).
    virtual bool setSelectedRange(Document&, const std::optional<SimpleRange>&, UserTriggered) = 0;
    // AccessibilityRenderObject.cpp: setSelectedTextRange, setSelectedVisiblePositionRange
    // (frame->selection().setSelection(selection, FrameSelection::defaultSetSelectionOptions(UserTriggered::Yes))).
    virtual void setSelection(Document&, const VisibleSelection&) = 0;
    // AccessibilityRenderObject.cpp: setSelectedVisiblePositionRange (frame->selection().moveTo(position, UserTriggered::Yes)).
    virtual void moveSelectionTo(Document&, const VisiblePosition&) = 0;
    // (selectionExtendedToLineBoundary needs no page: it is in AccessibilityPageFreeOperations below.)

    // ---- editing ----
    // AccessibilityObject.cpp: insertText, performTextOperation (frame->editor().insertText(text, nullptr); false without a frame).
    virtual bool insertText(Document&, const String&) = 0;
    // AccessibilityRenderObject.cpp: setValue (editor.clearText(); editor.insertText(text, nullptr); false without a frame).
    virtual bool replaceTextControlValue(Document&, const String&) = 0;
    // AccessibilityObject.cpp: replaceTextInRange, performTextOperation
    // (editor.replaceSelectionWithText(text, SelectReplacement, SmartReplace)).
    virtual void replaceSelectionWithText(Document&, const String&, bool selectReplacement, bool smartReplace) = 0;
    // AccessibilityObject.cpp: rangeOfStringClosestToRangeInDirection (editor.rangeOfString(text, searchRange, options)).
    virtual std::optional<SimpleRange> rangeOfString(Document&, const String&, const std::optional<SimpleRange>& searchRange, OptionSet<FindOption>) = 0;
    // AccessibilityObject.cpp: misspellingRanges, misspellingRange (editor.textChecker(); null without a frame).
    virtual TextCheckerClient* textChecker(Document&) const = 0;
    // AccessibilityObject.cpp: misspellingRanges, misspellingRange (editor.rangeForTextCheckingResult(result)).
    virtual std::optional<SimpleRange> rangeForTextCheckingResult(Document&, const TextCheckingResult&) const = 0;
    // AccessibilityObject.cpp: misspellingRanges, misspellingRange (unifiedTextCheckerEnabled(frame)).
    virtual bool unifiedTextCheckerEnabled(const Document&) const = 0;
    // AccessibilityObject.cpp: misspellingRanges, misspellingRange (the editing runtime's checkTextOfParagraph, with the text
    // checker that textChecker() gave: the results of checking the paragraph text, appended to `results`).
    virtual void checkTextOfParagraph(TextCheckerClient&, StringView text, OptionSet<TextCheckingType>, Vector<TextCheckingResult>& results, const VisibleSelection& currentSelection) const = 0;
    // AccessibilityObject.cpp: textInputMarkedTextMarkerRange (editor.compositionNode(), editor.compositionRange()).
    virtual RefPtr<Node> compositionNode(const Document&) const = 0;
    virtual std::optional<SimpleRange> compositionRange(const Document&) const = 0;
    // AccessibilityRenderObject.cpp: setSelectedTextRange, setSelectedVisiblePositionRange
    // (document.editor().client()->willChangeSelectionForAccessibility() and ->didChangeSelectionForAccessibility(); nothing without a client).
    // They bracket a selection change that accessibility makes, so that the embedder can tell it apart from one the user made.
    virtual void willChangeSelectionForAccessibility(Document&) = 0;
    virtual void didChangeSelectionForAccessibility(Document&) = 0;
    // AccessibilityObject.cpp: press (actionElement->document().frame()->loader().resetMultipleFormSubmissionProtection()).
    // The rest of press() (hit test, user gesture, simulated click) is DOM-level and stays in axtree.
    virtual void resetMultipleFormSubmissionProtection(Document&) = 0;

    // ---- views, scrolling and SVG images ----
    // (scrollRectToVisible is the static, page-free LocalFrameView operation: it is in AccessibilityPageFreeOperations below.)
    // AccessibilityObject.cpp: document, visiblePositionForPoint; AccessibilityScrollView.cpp: document;
    // AXSearchManager.cpp (dynamicDowncast<LocalFrameView>(widget)->frame().document(); null for any other widget).
    virtual RefPtr<Document> frameViewDocument(const Widget&) const = 0;
    // AccessibilityScrollView.cpp: constructor, parentObject (local or remote frame view: frame().ownerElement(); null otherwise).
    virtual RefPtr<Element> frameViewOwnerElement(const ScrollView&) const = 0;
    // AccessibilityScrollView.cpp: isRoot, hostingFrameOwner (dynamicDowncast<FrameView>(view)->frame().isMainFrame(); nullopt when not a frame view).
    virtual std::optional<bool> frameViewIsMainFrame(const ScrollView&) const = 0;
    // AccessibilityNodeObject.cpp, AccessibilityRenderObject.cpp: documentFrameView
    // (document.view(), the frame view of the document's frame, owned by that frame; null for a document without one).
    virtual ScrollView* frameViewOfDocument(const Document&) const = 0;
    // AccessibilityRenderObject.cpp: documentFrameView (the frame view that a render view is laid out in; null if it is not a local one).
    virtual ScrollView* frameViewOfRenderView(const RenderView&) const = 0;
    // AccessibilityObject.cpp: isWithinHiddenWebArea (renderView.frameView().frame().ownerRenderer()).
    virtual RenderElement* frameOwnerRenderer(const RenderView&) const = 0;
    // AccessibilityRenderObject.cpp: remoteSVGRootElement (dynamicDowncast<SVGImage>(image)->frameView()->frame().document(); null at each step).
    virtual RefPtr<Document> svgImageDocument(Image&) const = 0;
    // AccessibilityObject.cpp: imageData (the image drawn at drawnSize into an unaccelerated sRGB buffer, and the pixels of
    // extractionRect read back as unpremultiplied RGBA8; null when no buffer can be made). Drawing is the paint layer's, so
    // accessibility asks for the pixels instead of drawing.
    virtual RefPtr<SharedBuffer> imagePixelData(Image&, const FloatSize& drawnSize, const IntRect& extractionRect) const = 0;

    // ---- simulated input and per-frame answers ----
    // AccessibilityObject.cpp: performShowMenuAction (page->contextMenuController().showContextMenuAt(frame, contentsToWindow(point)),
    // for the frame of the document and a point in its contents; false when the document has no page, frame or view, or the
    // build has no accessibility context menus). The caller holds the user gesture indicator.
    virtual bool showContextMenuAt(Document&, const IntPoint& contentsPoint) = 0;
    // AccessibilityObject.cpp: dispatchTouchEvent (localMainFrame->eventHandler().dispatchSimulatedTouchEvent(point);
    // false without a main frame, or when the build has no iOS touch events).
    virtual bool dispatchSimulatedTouchEvent(Document&, const IntPoint&) = 0;
    // AccessibilityObject.cpp: preventKeyboardDOMEventDispatch, setPreventKeyboardDOMEventDispatch
    // (frame->settings().preventKeyboardDOMEventDispatch(); false without a frame, and a write to nothing).
    virtual bool preventKeyboardDOMEventDispatch(const Document&) const = 0;
    virtual void setPreventKeyboardDOMEventDispatch(Document&, bool) = 0;
};

// The two operations that need no Page, Frame or runtime host: today one builds a standalone FrameSelection
// and the other calls the static LocalFrameView::scrollRectToVisible, and both work on a detached document.
// They are therefore NEVER reached through AXObjectCache::runtimeHost() (null for a cache built directly),
// and AXR1/AXR2 must not answer "empty" or "false" for them when the host is null. They live in this
// process-wide object, which is never null once the composition root has run (Margen::composeEngine
// registers pagerun's implementation before the first Page exists).
class AccessibilityPageFreeOperations {
public:
    virtual ~AccessibilityPageFreeOperations() = default;
    // AccessibilityNodeObject.cpp: visiblePositionRangeForLine (a standalone FrameSelection: setSelection(position),
    // modify(Extend, Right, LineBoundary), selection()).
    virtual VisibleSelection selectionExtendedToLineBoundary(const VisiblePosition&) const = 0;
    // AccessibilityObject.cpp: scrollToMakeVisible; AccessibilityObjectAtspi.cpp: scrollToMakeVisible;
    // AccessibilityObjectTextAtspi.cpp: scrollRectToVisible (LocalFrameView::scrollRectToVisible).
    virtual bool scrollRectToVisible(const LayoutRect&, const RenderObject&, bool insideFixed, const ScrollRectToVisibleOptions&) = 0;
};

class AccessibilityLayer {
public:
    virtual ~AccessibilityLayer() = default;
    // Called once per top document by PageRuntimeServicesProvider::createAXSink after its accessibilityEnabled() test.
    // Returns null when accessibility is off. The host outlives the returned sink.
    virtual std::unique_ptr<AXNotificationSink> createSink(Document& topDocument, AccessibilityRuntimeHost&) = 0;
};

WEBCORE_EXPORT void registerAccessibilityLayer(AccessibilityLayer&);   // idempotent for the same layer
WEBCORE_EXPORT AccessibilityLayer* accessibilityLayer();               // null: accessibility not composed

WEBCORE_EXPORT void registerAccessibilityPageFreeOperations(AccessibilityPageFreeOperations&); // idempotent for the same object
WEBCORE_EXPORT AccessibilityPageFreeOperations& accessibilityPageFreeOperations();             // never null after composition (ASSERTs)

} // namespace WebCore
