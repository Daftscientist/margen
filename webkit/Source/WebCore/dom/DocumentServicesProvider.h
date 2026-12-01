// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/PageIdentifier.h>
#include <memory>
#include <span>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/AbstractThreadSafeRefCountedAndCanMakeWeakPtr.h>
#include <wtf/CheckedPtr.h>
#include <wtf/Function.h>
#include <wtf/MonotonicTime.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/Seconds.h>

namespace WebCore {


class ScriptExecutionContext; class ResourceRequest;
enum class MSOListQuirks : bool;
class DocumentFragment; class Element;
class PasteboardContext; class DocumentWriter; class LocalFrame; class LocalDOMWindow;
class StyleEnvironment; class AXNotificationSink; class Document; class DocumentEditing; class DocumentHost; class ResourceRequester; class WindowServices;
class DocumentServicesProvider {
public:
    virtual ~DocumentServicesProvider() = default;
    virtual std::unique_ptr<DocumentEditing> createEditing(Document&) = 0;
    virtual std::unique_ptr<AXNotificationSink> createAXSink(Document& topDocument) = 0;  // returns null when AX is off
    virtual Ref<ResourceRequester> createResourceRequester(Document&, DocumentHost*) = 0;
    virtual RefPtr<WindowServices> createWindow(Document&) = 0;
    virtual void removeRequestFromSessionCaches(ScriptExecutionContext&, const ResourceRequest&) = 0;
    virtual std::unique_ptr<PasteboardContext> createPasteboardContext(std::optional<PageIdentifier>) = 0;

    virtual String sanitizeMarkup(const String&, Document*, MSOListQuirks, NOESCAPE const Function<void(DocumentFragment&)>&, NOESCAPE const Function<void(Element&)>&) = 0;

    virtual DocumentHost* hostForFrame(LocalFrame*) const = 0;
    virtual WindowServices& servicesForWindow(LocalDOMWindow&) const = 0;
    virtual void allowHighPrecisionTime() = 0;
    virtual void logUserInteraction(Document&) = 0;
    virtual String decodeDocumentBytes(DocumentWriter&, std::span<const uint8_t>) = 0;
    virtual String flushDocumentBytes(DocumentWriter&) = 0;

    // The integrated runtime installs its lazy bootstrap without constructing a
    // Page. Sanitization can therefore be the first operation to need a Page.
    static void registerMarkupProviderInitializer(void (*)());
    static void requestHighPrecisionTime();
    virtual void updateStyleForAllPagesAfterGlobalChangeInEnvironment() = 0;

    static DocumentServicesProvider& current();          // registered provider, or the null provider
    static void registerProvider(DocumentServicesProvider&); // Page::Page calls this once (std::once_flag)
    static const StyleEnvironment& nullStyleEnvironment();
    static unsigned nonUtilityPageCount();
    static void incrementNonUtilityPageCount();
    static void decrementNonUtilityPageCount();
};

} // namespace WebCore
