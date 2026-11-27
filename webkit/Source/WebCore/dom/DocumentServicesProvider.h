// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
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


enum class MSOListQuirks : bool;
class DocumentFragment; class Element;
class StyleEnvironment; class AXNotificationSink; class Document; class DocumentEditing; class DocumentHost; class ResourceRequester; class WindowServices;
class DocumentServicesProvider {
public:
    virtual ~DocumentServicesProvider() = default;
    virtual std::unique_ptr<DocumentEditing> createEditing(Document&) = 0;
    virtual std::unique_ptr<AXNotificationSink> createAXSink(Document& topDocument) = 0;  // returns null when AX is off
    virtual Ref<ResourceRequester> createResourceRequester(Document&, DocumentHost*) = 0;
    virtual RefPtr<WindowServices> createWindow(Document&) = 0;

    virtual String sanitizeMarkup(const String&, Document*, MSOListQuirks, NOESCAPE const Function<void(DocumentFragment&)>&, NOESCAPE const Function<void(Element&)>&) = 0;

    static DocumentServicesProvider& current();          // registered provider, or the null provider
    static void registerProvider(DocumentServicesProvider&); // Page::Page calls this once (std::once_flag)
    static const StyleEnvironment& nullStyleEnvironment();
    static unsigned nonUtilityPageCount();
    static void incrementNonUtilityPageCount();
    static void decrementNonUtilityPageCount();
};

} // namespace WebCore
