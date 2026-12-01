// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <WebCore/DocumentServicesProvider.h>
namespace WebCore {
class Page;
class PageConfiguration;
Ref<Page> createPageForSanitizingWebContent(Document* destinationDocument);
Ref<Page> createPageForSanitizingWebContent(Document* destinationDocument, std::optional<PageConfiguration>&&);

class PageRuntimeServicesProvider final : public DocumentServicesProvider {
public:
    DocumentHost* hostForFrame(LocalFrame*) const final;
    WindowServices& servicesForWindow(LocalDOMWindow&) const final;
    void allowHighPrecisionTime() final;
    void logUserInteraction(Document&) final;
    String decodeDocumentBytes(DocumentWriter&, std::span<const uint8_t>) final;
    String flushDocumentBytes(DocumentWriter&) final;

    static void registerOnce();
    std::unique_ptr<DocumentEditing> createEditing(Document&) final;
    std::unique_ptr<AXNotificationSink> createAXSink(Document&) final;
    Ref<ResourceRequester> createResourceRequester(Document&, DocumentHost*) final;
    RefPtr<WindowServices> createWindow(Document&) final;
    void removeRequestFromSessionCaches(ScriptExecutionContext&, const ResourceRequest&) final;
    String sanitizeMarkup(const String&, Document*, MSOListQuirks, NOESCAPE const Function<void(DocumentFragment&)>&, NOESCAPE const Function<void(Element&)>&) final;
    std::unique_ptr<PasteboardContext> createPasteboardContext(std::optional<PageIdentifier>) final;
    void updateStyleForAllPagesAfterGlobalChangeInEnvironment() final;
};
}
