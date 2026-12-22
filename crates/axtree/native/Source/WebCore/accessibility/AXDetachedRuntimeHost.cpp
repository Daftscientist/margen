// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "AXDetachedRuntimeHost.h"

#include "AXObjectCache.h"
#include "AXObjectCacheDocument.h"
#include "Document.h"
#include "Element.h"
#include "IntRect.h"
#include "Node.h"
#include "SharedBuffer.h"
#include "SimpleRange.h"
#include "UserInterfaceLayoutDirection.h"
#include "VisibleSelection.h"
#include "Widget.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(AXDetachedRuntimeHost);

// ---- frames, focus and the page: a detached document has none ----

RefPtr<Document> AXDetachedRuntimeHost::mainFrameDocument(const Document&) const
{
    return nullptr;
}

RefPtr<Element> AXDetachedRuntimeHost::draggingElement(const Document&) const
{
    return nullptr;
}

RefPtr<Document> AXDetachedRuntimeHost::focusedOrMainFrameDocument(const Document&) const
{
    return nullptr;
}

RefPtr<Document> AXDetachedRuntimeHost::localFocusedFrameDocument(const Document&) const
{
    return nullptr;
}

bool AXDetachedRuntimeHost::isFocusInRemoteFrame(const Document&) const
{
    return false;
}

RefPtr<Widget> AXDetachedRuntimeHost::focusedRemoteFrameView(const Document&) const
{
    return nullptr;
}

bool AXDetachedRuntimeHost::hasFrame(const Document&) const
{
    return false;
}

bool AXDetachedRuntimeHost::hasPage(const Document&) const
{
    return false;
}

bool AXDetachedRuntimeHost::isCurrentDocumentOfItsFrame(const Document&) const
{
    return false;
}

Vector<Ref<Document>> AXDetachedRuntimeHost::localFrameTreeDocumentsFromMainFrame(const Document&) const
{
    return { };
}

std::optional<FrameIdentifier> AXDetachedRuntimeHost::frameIdentifier(const Document&) const
{
    return std::nullopt;
}

// The two frame operations are asked only about frames that the page runtime's sink operations pass, and a detached
// document's cache receives none.
RefPtr<Document> AXDetachedRuntimeHost::documentOfFrame(const LocalFrame&) const
{
    return nullptr;
}

RefPtr<Widget> AXDetachedRuntimeHost::remoteFrameView(const RemoteFrame&) const
{
    return nullptr;
}

bool AXDetachedRuntimeHost::isFocusedAndActive(const Document&) const
{
    return false;
}

void AXDetachedRuntimeHost::makeFocusedAndActive(Document&)
{
}

double AXDetachedRuntimeHost::loadingProgress(const Document&) const
{
    return 0.0;
}

OptionSet<ActivityState> AXDetachedRuntimeHost::activityState(const Document&) const
{
    return { };
}

bool AXDetachedRuntimeHost::isPageEditable(const Document&) const
{
    return false;
}

UserInterfaceLayoutDirection AXDetachedRuntimeHost::userInterfaceLayoutDirection(const Document&) const
{
    return UserInterfaceLayoutDirection::LTR;
}

void AXDetachedRuntimeHost::scheduleRenderingUpdate(const Document&, OptionSet<RenderingUpdateStep>)
{
}

bool AXDetachedRuntimeHost::isEmptyChromeClient(const Document&) const
{
    return false;
}

IntRect AXDetachedRuntimeHost::rootViewToAccessibilityScreen(const Document&, const IntRect& rect) const
{
    return rect;
}

IntPoint AXDetachedRuntimeHost::mapScreenPointToPagePoint(const Document&, const IntPoint& screenRelativePoint) const
{
    return screenRelativePoint;
}

// ---- selection: none ----

VisibleSelection AXDetachedRuntimeHost::selection(const Document&) const
{
    return { };
}

bool AXDetachedRuntimeHost::setSelectedRange(Document&, const std::optional<SimpleRange>&, UserTriggered)
{
    return false;
}

void AXDetachedRuntimeHost::setSelection(Document&, const VisibleSelection&)
{
}

void AXDetachedRuntimeHost::moveSelectionTo(Document&, const VisiblePosition&)
{
}

// ---- editing: no editor ----

bool AXDetachedRuntimeHost::insertText(Document&, const String&)
{
    return false;
}

bool AXDetachedRuntimeHost::replaceTextControlValue(Document&, const String&)
{
    return false;
}

void AXDetachedRuntimeHost::replaceSelectionWithText(Document&, const String&, bool, bool)
{
}

std::optional<SimpleRange> AXDetachedRuntimeHost::rangeOfString(Document&, const String&, const std::optional<SimpleRange>&, OptionSet<FindOption>)
{
    return std::nullopt;
}

TextCheckerClient* AXDetachedRuntimeHost::textChecker(Document&) const
{
    return nullptr;
}

std::optional<SimpleRange> AXDetachedRuntimeHost::rangeForTextCheckingResult(Document&, const TextCheckingResult&) const
{
    return std::nullopt;
}

bool AXDetachedRuntimeHost::unifiedTextCheckerEnabled(const Document&) const
{
    return false;
}

void AXDetachedRuntimeHost::checkTextOfParagraph(TextCheckerClient&, StringView, OptionSet<TextCheckingType>, Vector<TextCheckingResult>&, const VisibleSelection&) const
{
    // Never asked: textChecker() gives no checker to check with.
}

RefPtr<Node> AXDetachedRuntimeHost::compositionNode(const Document&) const
{
    return nullptr;
}

std::optional<SimpleRange> AXDetachedRuntimeHost::compositionRange(const Document&) const
{
    return std::nullopt;
}

void AXDetachedRuntimeHost::willChangeSelectionForAccessibility(Document&)
{
}

void AXDetachedRuntimeHost::didChangeSelectionForAccessibility(Document&)
{
}

void AXDetachedRuntimeHost::resetMultipleFormSubmissionProtection(Document&)
{
}

// ---- views and SVG images: no frame views; an SVG image's document belongs to the page runtime ----

RefPtr<Document> AXDetachedRuntimeHost::frameViewDocument(const Widget&) const
{
    return nullptr;
}

ScrollView* AXDetachedRuntimeHost::frameViewOfDocument(const Document&) const
{
    return nullptr;
}

ScrollView* AXDetachedRuntimeHost::frameViewOfRenderView(const RenderView&) const
{
    return nullptr;
}

RefPtr<Element> AXDetachedRuntimeHost::frameViewOwnerElement(const ScrollView&) const
{
    return nullptr;
}

std::optional<bool> AXDetachedRuntimeHost::frameViewIsMainFrame(const ScrollView&) const
{
    return std::nullopt;
}

RenderElement* AXDetachedRuntimeHost::frameOwnerRenderer(const RenderView&) const
{
    return nullptr;
}

RefPtr<Document> AXDetachedRuntimeHost::svgImageDocument(Image&) const
{
    return nullptr;
}

RefPtr<SharedBuffer> AXDetachedRuntimeHost::imagePixelData(Image&, const FloatSize&, const IntRect&) const
{
    return nullptr;
}

// ---- simulated input and per-frame answers: nothing to deliver them to ----

bool AXDetachedRuntimeHost::showContextMenuAt(Document&, const IntPoint&)
{
    return false;
}

bool AXDetachedRuntimeHost::dispatchSimulatedTouchEvent(Document&, const IntPoint&)
{
    return false;
}

bool AXDetachedRuntimeHost::preventKeyboardDOMEventDispatch(const Document&) const
{
    return false;
}

void AXDetachedRuntimeHost::setPreventKeyboardDOMEventDispatch(Document&, bool)
{
}

AccessibilityRuntimeHost& detachedAccessibilityRuntimeHost()
{
    // Stateless and never destroyed: a cache holds its host by CheckedPtr.
    static NeverDestroyed<AXDetachedRuntimeHost> host;
    return host.get();
}

AXObjectCache* attachDetachedAccessibility(Document& document)
{
    if (document.hasFrame())
        return nullptr;
    if (CheckedPtr cache = existingAXObjectCache(document))
        return cache.get();
    auto cache = AXObjectCache::create(document, detachedAccessibilityRuntimeHost());
    if (!cache)
        return nullptr;
    document.setAXSink(WTF::move(cache));
    return existingAXObjectCache(document);
}

} // namespace WebCore
