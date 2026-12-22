// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "AccessibilityRuntimeHostImpl.h"

#include "Chrome.h"
#include "ChromeClient.h"
#include "ContextMenuController.h"
#include "Document.h"
#include "DocumentPage.h"
#include "DocumentView.h"
#include "Editor.h"
#include "EditorClient.h"
#include "EventHandler.h"
#include "FocusController.h"
#include "FrameLoader.h"
#include "FrameDestructionObserverInlines.h"
#include "FrameInlines.h"
#include "FrameSelection.h"
#include "FrameView.h"
#include "GraphicsContext.h"
#include "HTMLFrameOwnerElement.h"
#include "ImageBuffer.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "LocalFrameView.h"
#include "PixelBuffer.h"
#include "Page.h"
#include "ProgressTracker.h"
#include "RemoteFrame.h"
#include "RemoteFrameView.h"
#include "RenderView.h"
#include "Settings.h"
#include "SharedBuffer.h"
#include "SVGImage.h"
#include "TextCheckingHelper.h"
#include "VisiblePosition.h"
#include "VisibleSelection.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(AccessibilityRuntimeHostImpl);

// ---- frames, focus and the page ----

RefPtr<Document> AccessibilityRuntimeHostImpl::mainFrameDocument(const Document& document) const
{
    RefPtr page = document.page();
    if (!page)
        return nullptr;
    RefPtr frame = page->localMainFrame();
    return frame ? frame->document() : nullptr;
}

RefPtr<Element> AccessibilityRuntimeHostImpl::draggingElement(const Document& document) const
{
#if ENABLE(DRAG_SUPPORT)
    RefPtr page = document.page();
    if (RefPtr localMainFrame = page ? page->localMainFrame() : nullptr)
        return localMainFrame->eventHandler().draggingElement();
#else
    UNUSED_PARAM(document);
#endif
    return nullptr;
}

RefPtr<Document> AccessibilityRuntimeHostImpl::focusedOrMainFrameDocument(const Document& document) const
{
    RefPtr page = document.page();
    if (!page)
        return nullptr;
    RefPtr focusedOrMainFrame = page->focusController().focusedOrMainFrame();
    return focusedOrMainFrame ? focusedOrMainFrame->document() : nullptr;
}

RefPtr<Document> AccessibilityRuntimeHostImpl::localFocusedFrameDocument(const Document& document) const
{
    RefPtr page = document.page();
    if (!page)
        return nullptr;
    RefPtr focusedLocalFrame = page->focusController().localFocusedFrame();
    return focusedLocalFrame ? focusedLocalFrame->document() : nullptr;
}

bool AccessibilityRuntimeHostImpl::isFocusInRemoteFrame(const Document& document) const
{
    RefPtr page = document.page();
    return page && is<RemoteFrame>(page->focusController().focusedFrame());
}

RefPtr<Widget> AccessibilityRuntimeHostImpl::focusedRemoteFrameView(const Document& document) const
{
    RefPtr page = document.page();
    if (!page)
        return nullptr;
    RefPtr remoteFrame = dynamicDowncast<RemoteFrame>(page->focusController().focusedFrame());
    return remoteFrame ? remoteFrame->view() : nullptr;
}

bool AccessibilityRuntimeHostImpl::hasFrame(const Document& document) const
{
    return !!document.frame();
}

bool AccessibilityRuntimeHostImpl::hasPage(const Document& document) const
{
    return !!document.page();
}

bool AccessibilityRuntimeHostImpl::isFocusedAndActive(const Document& document) const
{
    RefPtr frame = document.frame();
    return frame && frame->selection().isFocusedAndActive();
}

void AccessibilityRuntimeHostImpl::makeFocusedAndActive(Document& document)
{
    // The body of AccessibilityObject::setFocused(true) after its isFocusedAndActive() test.
    RefPtr page = document.page();
    if (!page)
        return;

    page->chrome().client().focus();
    // Reset the page pointer in case ChromeClient::focus() caused a side effect that invalidated our old one.
    page = document.page();
    if (!page)
        return;

#if PLATFORM(IOS_FAMILY)
    // Mark the page as focused so the focus ring can be drawn immediately. The page is also marked
    // as focused as part assistiveTechnologyMakeFirstResponder, but that requires some back-and-forth
    // IPC between the web and UI processes, during which we can miss the drawing of the focus ring for the
    // first focused element. Making the page focused is a requirement for making the page selection focused.
    // This is iOS only until there's a demonstrated need for this preemptive focus on other platforms.
    if (!page->focusController().isFocused())
        page->focusController().setFocused(true);

    // Reset the page pointer in case FocusController::setFocused(true) caused a side effect that invalidated our old one.
    page = document.page();
    if (!page)
        return;
#endif

#if PLATFORM(COCOA)
    RefPtr frameView = document.view();
    if (!frameView)
        return;

    // Legacy WebKit1 case.
    if (frameView->platformWidget())
        page->chrome().client().makeFirstResponder((NSResponder *)frameView->platformWidget());
#endif
#if PLATFORM(MAC)
    else
        page->chrome().client().assistiveTechnologyMakeFirstResponder();
    // WebChromeClient::assistiveTechnologyMakeFirstResponder (the WebKit2 codepath) is intentionally
    // not called on iOS because stealing first-respondership causes issues such as:
    //   1. VoiceOver Speak Screen focus erroneously jumping to the top of the page when encountering an embedded WKWebView
    //   2. Third-party apps relying on WebKit to not steal first-respondership (https://bugs.webkit.org/show_bug.cgi?id=249976)
#endif
}

bool AccessibilityRuntimeHostImpl::isCurrentDocumentOfItsFrame(const Document& document) const
{
    RefPtr frame = document.frame();
    return frame && frame->document() == &document;
}

Vector<Ref<Document>> AccessibilityRuntimeHostImpl::localFrameTreeDocumentsFromMainFrame(const Document& document) const
{
    Vector<Ref<Document>> documents;
    RefPtr<Frame> frame = document.frame();
    if (!frame || !frame->isMainFrame())
        return documents;

    for (; frame; frame = frame->tree().traverseNext()) {
        auto* localFrame = dynamicDowncast<LocalFrame>(frame.get());
        if (RefPtr frameDocument = localFrame ? localFrame->document() : nullptr)
            documents.append(frameDocument.releaseNonNull());
    }
    return documents;
}

std::optional<FrameIdentifier> AccessibilityRuntimeHostImpl::frameIdentifier(const Document& document) const
{
    RefPtr frame = document.frame();
    if (!frame)
        return std::nullopt;
    return frame->frameID();
}

RefPtr<Document> AccessibilityRuntimeHostImpl::documentOfFrame(const LocalFrame& frame) const
{
    return frame.document();
}

RefPtr<Widget> AccessibilityRuntimeHostImpl::remoteFrameView(const RemoteFrame& frame) const
{
    return frame.view();
}

double AccessibilityRuntimeHostImpl::loadingProgress(const Document& document) const
{
    RefPtr page = document.page();
    if (!page)
        return 0.0;
    return page->progress().estimatedProgress();
}

OptionSet<ActivityState> AccessibilityRuntimeHostImpl::activityState(const Document& document) const
{
    RefPtr page = document.page();
    if (!page)
        return { };
    return page->activityState();
}

bool AccessibilityRuntimeHostImpl::isPageEditable(const Document& document) const
{
    RefPtr page = document.page();
    return page && page->isEditable();
}

UserInterfaceLayoutDirection AccessibilityRuntimeHostImpl::userInterfaceLayoutDirection(const Document& document) const
{
    RefPtr page = document.page();
    if (!page)
        return UserInterfaceLayoutDirection::LTR;
    return page->userInterfaceLayoutDirection();
}

void AccessibilityRuntimeHostImpl::scheduleRenderingUpdate(const Document& document, OptionSet<RenderingUpdateStep> steps)
{
    if (RefPtr page = document.page())
        page->scheduleRenderingUpdate(steps);
}

bool AccessibilityRuntimeHostImpl::isEmptyChromeClient(const Document& document) const
{
    RefPtr page = document.page();
    return page && page->chrome().client().isEmptyChromeClient();
}

IntRect AccessibilityRuntimeHostImpl::rootViewToAccessibilityScreen(const Document& document, const IntRect& rect) const
{
    RefPtr page = document.page();
    if (!page)
        return rect;
    return page->chrome().rootViewToAccessibilityScreen(rect);
}

IntPoint AccessibilityRuntimeHostImpl::mapScreenPointToPagePoint(const Document& document, const IntPoint& screenRelativePoint) const
{
    // The body of AXObjectCache::mapScreenPointToPagePoint, for the document of the cache.
    RefPtr page = document.page();
    if (!page)
        return screenRelativePoint;

    RefPtr frame = document.frame();
    RefPtr frameView = frame ? frame->view() : nullptr;

    // Try to use cached accessibility position to avoid sync IPC (macOS only).
    IntPoint convertedPoint;
    if (auto localResult = page->chrome().client().screenToRootViewUsingCachedPosition(screenRelativePoint, frameView ? frameView->size() : IntSize()))
        convertedPoint = *localResult;
    else
        convertedPoint = page->chrome().client().screenToRootView(screenRelativePoint);

    if (frameView)
        convertedPoint.moveBy(frameView->scrollPosition());

    auto obscuredContentInsets = page->obscuredContentInsets();
    convertedPoint.move(-obscuredContentInsets.left(), -obscuredContentInsets.top());
    return convertedPoint;
}


// ---- selection ----

VisibleSelection AccessibilityRuntimeHostImpl::selection(const Document& document) const
{
    RefPtr frame = document.frame();
    return frame ? frame->selection().selection() : VisibleSelection();
}

bool AccessibilityRuntimeHostImpl::setSelectedRange(Document& document, const std::optional<SimpleRange>& range, UserTriggered userTriggered)
{
    RefPtr frame = document.frame();
    return frame && frame->selection().setSelectedRange(range, Affinity::Downstream, FrameSelection::ShouldCloseTyping::Yes, userTriggered);
}

void AccessibilityRuntimeHostImpl::setSelection(Document& document, const VisibleSelection& selection)
{
    if (RefPtr frame = document.frame())
        frame->selection().setSelection(selection, FrameSelection::defaultSetSelectionOptions(UserTriggered::Yes));
}

void AccessibilityRuntimeHostImpl::moveSelectionTo(Document& document, const VisiblePosition& position)
{
    if (RefPtr frame = document.frame())
        frame->selection().moveTo(position, UserTriggered::Yes);
}

// ---- editing ----

bool AccessibilityRuntimeHostImpl::insertText(Document& document, const String& text)
{
    RefPtr frame = document.frame();
    if (!frame)
        return false;
    Ref editor = frame->editor();
    return editor->insertText(text, nullptr);
}

bool AccessibilityRuntimeHostImpl::replaceTextControlValue(Document& document, const String& text)
{
    RefPtr frame = document.frame();
    if (!frame)
        return false;
    Ref editor = frame->editor();
    editor->clearText();
    editor->insertText(text, nullptr);
    return true;
}

void AccessibilityRuntimeHostImpl::replaceSelectionWithText(Document& document, const String& text, bool selectReplacement, bool smartReplace)
{
    RefPtr frame = document.frame();
    if (!frame)
        return;
    Ref editor = frame->editor();
    editor->replaceSelectionWithText(text, selectReplacement ? Editor::SelectReplacement::Yes : Editor::SelectReplacement::No, smartReplace ? Editor::SmartReplace::Yes : Editor::SmartReplace::No);
}

std::optional<SimpleRange> AccessibilityRuntimeHostImpl::rangeOfString(Document& document, const String& text, const std::optional<SimpleRange>& searchRange, OptionSet<FindOption> options)
{
    RefPtr frame = document.frame();
    if (!frame)
        return std::nullopt;
    Ref editor = frame->editor();
    return editor->rangeOfString(text, searchRange, options);
}

TextCheckerClient* AccessibilityRuntimeHostImpl::textChecker(Document& document) const
{
    RefPtr frame = document.frame();
    if (!frame)
        return nullptr;
    Ref editor = frame->editor();
    return editor->textChecker();
}

std::optional<SimpleRange> AccessibilityRuntimeHostImpl::rangeForTextCheckingResult(Document& document, const TextCheckingResult& result) const
{
    RefPtr frame = document.frame();
    if (!frame)
        return std::nullopt;
    Ref editor = frame->editor();
    return editor->rangeForTextCheckingResult(result);
}

bool AccessibilityRuntimeHostImpl::unifiedTextCheckerEnabled(const Document& document) const
{
    return WebCore::unifiedTextCheckerEnabled(document.frame());
}

void AccessibilityRuntimeHostImpl::checkTextOfParagraph(TextCheckerClient& checker, StringView text, OptionSet<TextCheckingType> types, Vector<TextCheckingResult>& results, const VisibleSelection& currentSelection) const
{
    WebCore::checkTextOfParagraph(checker, text, types, results, currentSelection);
}

RefPtr<Node> AccessibilityRuntimeHostImpl::compositionNode(const Document& document) const
{
    RefPtr frame = document.frame();
    if (!frame)
        return nullptr;
    Ref editor = frame->editor();
    return editor->compositionNode();
}

std::optional<SimpleRange> AccessibilityRuntimeHostImpl::compositionRange(const Document& document) const
{
    RefPtr frame = document.frame();
    if (!frame)
        return std::nullopt;
    Ref editor = frame->editor();
    return editor->compositionRange();
}

void AccessibilityRuntimeHostImpl::willChangeSelectionForAccessibility(Document& document)
{
    if (CheckedPtr client = protect(document)->editor().client())
        client->willChangeSelectionForAccessibility();
}

void AccessibilityRuntimeHostImpl::didChangeSelectionForAccessibility(Document& document)
{
    if (CheckedPtr client = protect(document)->editor().client())
        client->didChangeSelectionForAccessibility();
}

void AccessibilityRuntimeHostImpl::resetMultipleFormSubmissionProtection(Document& document)
{
    if (RefPtr frame = document.frame())
        frame->loader().resetMultipleFormSubmissionProtection();
}

// ---- views, scrolling and SVG images ----

RefPtr<Document> AccessibilityRuntimeHostImpl::frameViewDocument(const Widget& widget) const
{
    RefPtr frameView = dynamicDowncast<LocalFrameView>(widget);
    if (!frameView)
        return nullptr;
    return frameView->frame().document();
}

ScrollView* AccessibilityRuntimeHostImpl::frameViewOfDocument(const Document& document) const
{
    return document.view();
}

ScrollView* AccessibilityRuntimeHostImpl::frameViewOfRenderView(const RenderView& renderView) const
{
    return dynamicDowncast<LocalFrameView>(renderView.frameView());
}

RefPtr<Element> AccessibilityRuntimeHostImpl::frameViewOwnerElement(const ScrollView& view) const
{
    if (RefPtr localFrameView = dynamicDowncast<LocalFrameView>(view))
        return localFrameView->frame().ownerElement();
    if (RefPtr remoteFrameView = dynamicDowncast<RemoteFrameView>(view))
        return remoteFrameView->frame().ownerElement();
    return nullptr;
}

std::optional<bool> AccessibilityRuntimeHostImpl::frameViewIsMainFrame(const ScrollView& view) const
{
    RefPtr frameView = dynamicDowncast<FrameView>(view);
    if (!frameView)
        return std::nullopt;
    return frameView->frame().isMainFrame();
}

RenderElement* AccessibilityRuntimeHostImpl::frameOwnerRenderer(const RenderView& renderView) const
{
    return renderView.frameView().frame().ownerRenderer();
}

RefPtr<Document> AccessibilityRuntimeHostImpl::svgImageDocument(Image& image) const
{
    RefPtr svgImage = dynamicDowncast<SVGImage>(image);
    if (!svgImage)
        return nullptr;

    RefPtr frameView = svgImage->frameView();
    if (!frameView)
        return nullptr;

    return frameView->frame().document();
}

RefPtr<SharedBuffer> AccessibilityRuntimeHostImpl::imagePixelData(Image& image, const FloatSize& drawnSize, const IntRect& extractionRect) const
{
    // The drawing half of AccessibilityObject::imageData, unchanged.
    auto imageBuffer = ImageBuffer::create(drawnSize, RenderingMode::Unaccelerated, RenderingPurpose::Unspecified, 1.0f, DestinationColorSpace::SRGB(), PixelFormat::BGRA8);
    if (!imageBuffer)
        return nullptr;

    // Draw the source image scaled into the buffer.
    imageBuffer->context().drawImage(image, FloatRect({ }, drawnSize), FloatRect({ }, image.size()));

    // Extract pixels as unpremultiplied RGBA8.
    PixelBufferFormat format { AlphaPremultiplication::Unpremultiplied, PixelFormat::RGBA8, DestinationColorSpace::SRGB() };
    auto pixelBuffer = imageBuffer->getPixelBuffer(format, extractionRect);
    if (!pixelBuffer)
        return nullptr;

    std::span<const uint8_t> bytes = pixelBuffer->bytes();
    return SharedBuffer::create(bytes);
}

// ---- simulated input and per-frame answers ----

bool AccessibilityRuntimeHostImpl::showContextMenuAt(Document& document, const IntPoint& contentsPoint)
{
#if ENABLE(CONTEXT_MENUS) && USE(ACCESSIBILITY_CONTEXT_MENUS)
    RefPtr page = document.page();
    if (!page)
        return false;

    RefPtr frameView = document.view();
    if (!frameView)
        return false;

    RefPtr frame = document.frame();
    if (!frame)
        return false;

    // The element's own frame is used rather than the main frame so that sendContextMenuEvent
    // (which does not dispatch to subframes) hit-tests in the correct frame.
    page->contextMenuController().showContextMenuAt(*frame, frameView->contentsToWindow(contentsPoint));
    return true;
#else
    UNUSED_PARAM(document);
    UNUSED_PARAM(contentsPoint);
    return false;
#endif
}

bool AccessibilityRuntimeHostImpl::dispatchSimulatedTouchEvent(Document& document, const IntPoint& point)
{
#if ENABLE(IOS_TOUCH_EVENTS)
    RefPtr page = document.page();
    if (RefPtr frame = page ? page->localMainFrame() : nullptr)
        return frame->eventHandler().dispatchSimulatedTouchEvent(point);
#else
    UNUSED_PARAM(document);
    UNUSED_PARAM(point);
#endif
    return false;
}

bool AccessibilityRuntimeHostImpl::preventKeyboardDOMEventDispatch(const Document& document) const
{
    RefPtr frame = document.frame();
    return frame && frame->settings().preventKeyboardDOMEventDispatch();
}

void AccessibilityRuntimeHostImpl::setPreventKeyboardDOMEventDispatch(Document& document, bool on)
{
    if (RefPtr frame = document.frame())
        frame->settings().setPreventKeyboardDOMEventDispatch(on);
}

#if PLATFORM(COCOA)
RetainPtr<RemoteAXObjectRef> AccessibilityRuntimeHostImpl::remoteParentObject(const Document& document) const
{
    RefPtr frame = document.frame();
    return frame ? frame->loader().client().accessibilityRemoteObject() : nullptr;
}

IntPoint AccessibilityRuntimeHostImpl::remoteFrameOffset(const Document& document) const
{
    RefPtr frame = document.frame();
    return frame ? frame->loader().client().accessibilityRemoteFrameOffset() : IntPoint();
}
#endif

// ---- page-free operations (AccessibilityPageFreeOperations) ----

VisibleSelection AccessibilityPageFreeOperationsImpl::selectionExtendedToLineBoundary(const VisiblePosition& position) const
{
    // make a caret selection for the marker position, then extend it to the line
    // NOTE: Ignores results of sel.modify because it returns false when starting at an empty line.
    // The resulting selection in that case will be a caret at position.
    auto selection = makeUniqueRef<FrameSelection>();
    selection->setSelection(position);
    selection->modify(FrameSelection::Alteration::Extend, SelectionDirection::Right, TextGranularity::LineBoundary);
    return selection->selection();
}

bool AccessibilityPageFreeOperationsImpl::scrollRectToVisible(const LayoutRect& absoluteRect, const RenderObject& renderer, bool insideFixed, const ScrollRectToVisibleOptions& options)
{
    return LocalFrameView::scrollRectToVisible(absoluteRect, renderer, insideFixed, options);
}

AccessibilityRuntimeHost& pagerunAccessibilityRuntimeHost()
{
    // One stateless host for every Page (see the header): a cache holds it by CheckedPtr, so it is never destroyed.
    static NeverDestroyed<AccessibilityRuntimeHostImpl> host;
    return host.get();
}

AccessibilityPageFreeOperations& pagerunAccessibilityPageFreeOperations()
{
    static NeverDestroyed<AccessibilityPageFreeOperationsImpl> operations;
    return operations.get();
}

} // namespace WebCore
