// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G7 S3 (docs/cut/G7-design.md): pagerun's implementation of the interface through which accessibility
// reaches the interaction runtime. Every operation holds the body that the AX call site ran before the
// cut (see the inventory in dom/AccessibilityLayer.h). The host is stateless: each operation resolves
// its Page and Frame from the Document it is given, exactly as the call site did, so ONE process-lifetime
// instance serves every Page: AXN1 creates it as a NeverDestroyed and passes it to every
// AccessibilityLayer::createSink. A cache holds it by CheckedPtr, so it must never be destroyed or per-Page.

#include "AccessibilityLayer.h"
#include <wtf/CheckedPtr.h>
#include <wtf/TZoneMalloc.h>

namespace WebCore {

class AccessibilityRuntimeHostImpl final : public AccessibilityRuntimeHost, public CanMakeCheckedPtr<AccessibilityRuntimeHostImpl> {
    WTF_MAKE_TZONE_ALLOCATED(AccessibilityRuntimeHostImpl);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(AccessibilityRuntimeHostImpl);
    OVERRIDE_ABSTRACT_CAN_MAKE_CHECKEDPTR(CanMakeCheckedPtr<AccessibilityRuntimeHostImpl>);
public:
    AccessibilityRuntimeHostImpl() = default;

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
#if PLATFORM(COCOA)
    RetainPtr<RemoteAXObjectRef> remoteParentObject(const Document&) const final;
    IntPoint remoteFrameOffset(const Document&) const final;
#endif
};

// pagerun's implementation of the page-free operations (dom/AccessibilityLayer.h). Stateless; the composition
// root registers it with registerAccessibilityPageFreeOperations.
class AccessibilityPageFreeOperationsImpl final : public AccessibilityPageFreeOperations {
public:
    VisibleSelection selectionExtendedToLineBoundary(const VisiblePosition&) const final;
    bool scrollRectToVisible(const LayoutRect&, const RenderObject&, bool insideFixed, const ScrollRectToVisibleOptions&) final;
};

// The process-lifetime host that PageRuntimeServicesProvider::createAXSink passes to every AccessibilityLayer::createSink.
WEBCORE_EXPORT AccessibilityRuntimeHost& pagerunAccessibilityRuntimeHost();
WEBCORE_EXPORT AccessibilityPageFreeOperations& pagerunAccessibilityPageFreeOperations();

} // namespace WebCore
