// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <WebCore/DocumentServicesProvider.h>
namespace WebCore {
class PageRuntimeServicesProvider final : public DocumentServicesProvider {
public:
    static void registerOnce();
    std::unique_ptr<DocumentEditing> createEditing(Document&) final;
    std::unique_ptr<AXNotificationSink> createAXSink(Document&) final;
    Ref<ResourceRequester> createResourceRequester(Document&, DocumentHost*) final;
    RefPtr<WindowServices> createWindow(Document&) final;
    String sanitizeMarkup(const String&, Document*, MSOListQuirks, NOESCAPE const Function<void(DocumentFragment&)>&, NOESCAPE const Function<void(Element&)>&) final;
};
}
