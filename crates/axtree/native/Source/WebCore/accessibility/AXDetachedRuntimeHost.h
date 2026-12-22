// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// Accessibility for a document that no page runtime owns: one that is not in a frame, such as a document a program
// parsed and styled itself. The page runtime (pagerun) is what answers accessibility's questions about focus,
// selection, editing, frames and the screen (AccessibilityRuntimeHost, dom/AccessibilityLayer.h); a document without
// it gets the answers those questions always had for a detached document. With them its tree is built, kept in step
// with DOM changes and read the same way as a page's.

#include <WebCore/AccessibilityLayer.h>
#include <wtf/CheckedPtr.h>
#include <wtf/TZoneMalloc.h>

namespace WebCore {

class AXObjectCache;

// The host for documents without a page. Every operation gives the answer the page runtime's host gives for a document
// without a frame or page (page/AccessibilityRuntimeHostImpl.cpp): no focus, an empty selection, no frame or frame view,
// no SVG image documents, loading progress 0, a left-to-right interface, rectangles and points unchanged, and actions
// that do nothing and return false. It draws nothing either, so it has no image pixels. Stateless; one process-lifetime instance serves every document.
class AXDetachedRuntimeHost final : public AccessibilityRuntimeHost, public CanMakeCheckedPtr<AXDetachedRuntimeHost> {
    WTF_MAKE_TZONE_ALLOCATED(AXDetachedRuntimeHost);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(AXDetachedRuntimeHost);
    OVERRIDE_ABSTRACT_CAN_MAKE_CHECKEDPTR(CanMakeCheckedPtr<AXDetachedRuntimeHost>);
public:
    AXDetachedRuntimeHost() = default;

    RefPtr<Document> mainFrameDocument(const Document&) const final;
    RefPtr<Element> draggingElement(const Document&) const final;
    RefPtr<Document> focusedOrMainFrameDocument(const Document&) const final;
    RefPtr<Document> localFocusedFrameDocument(const Document&) const final;
    bool isFocusInRemoteFrame(const Document&) const final;
    RefPtr<Widget> focusedRemoteFrameView(const Document&) const final;
    bool hasFrame(const Document&) const final;
    bool hasPage(const Document&) const final;
    bool isCurrentDocumentOfItsFrame(const Document&) const final;
    Vector<Ref<Document>> localFrameTreeDocumentsFromMainFrame(const Document&) const final;
    std::optional<FrameIdentifier> frameIdentifier(const Document&) const final;
    RefPtr<Document> documentOfFrame(const LocalFrame&) const final;
    RefPtr<Widget> remoteFrameView(const RemoteFrame&) const final;
    bool isFocusedAndActive(const Document&) const final;
    void makeFocusedAndActive(Document&) final;
    double loadingProgress(const Document&) const final;
    OptionSet<ActivityState> activityState(const Document&) const final;
    bool isPageEditable(const Document&) const final;
    UserInterfaceLayoutDirection userInterfaceLayoutDirection(const Document&) const final;
    void scheduleRenderingUpdate(const Document&, OptionSet<RenderingUpdateStep>) final;
    bool isEmptyChromeClient(const Document&) const final;
    IntRect rootViewToAccessibilityScreen(const Document&, const IntRect&) const final;
    IntPoint mapScreenPointToPagePoint(const Document&, const IntPoint& screenRelativePoint) const final;

    VisibleSelection selection(const Document&) const final;
    bool setSelectedRange(Document&, const std::optional<SimpleRange>&, UserTriggered) final;
    void setSelection(Document&, const VisibleSelection&) final;
    void moveSelectionTo(Document&, const VisiblePosition&) final;

    bool insertText(Document&, const String&) final;
    bool replaceTextControlValue(Document&, const String&) final;
    void replaceSelectionWithText(Document&, const String&, bool selectReplacement, bool smartReplace) final;
    std::optional<SimpleRange> rangeOfString(Document&, const String&, const std::optional<SimpleRange>& searchRange, OptionSet<FindOption>) final;
    TextCheckerClient* textChecker(Document&) const final;
    std::optional<SimpleRange> rangeForTextCheckingResult(Document&, const TextCheckingResult&) const final;
    bool unifiedTextCheckerEnabled(const Document&) const final;
    void checkTextOfParagraph(TextCheckerClient&, StringView, OptionSet<TextCheckingType>, Vector<TextCheckingResult>&, const VisibleSelection&) const final;
    RefPtr<Node> compositionNode(const Document&) const final;
    std::optional<SimpleRange> compositionRange(const Document&) const final;
    void willChangeSelectionForAccessibility(Document&) final;
    void didChangeSelectionForAccessibility(Document&) final;
    void resetMultipleFormSubmissionProtection(Document&) final;

    RefPtr<Document> frameViewDocument(const Widget&) const final;
    ScrollView* frameViewOfDocument(const Document&) const final;
    ScrollView* frameViewOfRenderView(const RenderView&) const final;
    RefPtr<Element> frameViewOwnerElement(const ScrollView&) const final;
    std::optional<bool> frameViewIsMainFrame(const ScrollView&) const final;
    RenderElement* frameOwnerRenderer(const RenderView&) const final;
    RefPtr<Document> svgImageDocument(Image&) const final;
    RefPtr<SharedBuffer> imagePixelData(Image&, const FloatSize& drawnSize, const IntRect& extractionRect) const final;

    bool showContextMenuAt(Document&, const IntPoint& contentsPoint) final;
    bool dispatchSimulatedTouchEvent(Document&, const IntPoint&) final;
    bool preventKeyboardDOMEventDispatch(const Document&) const final;
    void setPreventKeyboardDOMEventDispatch(Document&, bool) final;
};

// The process-lifetime host that attachDetachedAccessibility gives every cache it builds.
WEBCORE_EXPORT AccessibilityRuntimeHost& detachedAccessibilityRuntimeHost();

// Gives a document that is not in a frame its accessibility tree: builds the document's cache with the detached host
// and installs it as the document's sink (Document::setAXSink), so DOM changes reach it as they reach a page's. Returns
// the cache it installed, or the one an earlier call installed. Null when the document is in a frame (the page runtime
// makes the sink of those: ensureAXObjectCache) or accessibility is off (AXObjectCache::enableAccessibility).
WEBCORE_EXPORT AXObjectCache* attachDetachedAccessibility(Document&);

} // namespace WebCore
