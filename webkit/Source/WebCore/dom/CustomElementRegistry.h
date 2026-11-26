/*
 * Copyright (C) 2015, 2016 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <WebCore/ContextDestructionObserver.h>
#include <WebCore/Element.h>
#include <WebCore/EventTarget.h>
#include <WebCore/QualifiedName.h>
#include <WebCore/TreeScope.h>
#include <wtf/WeakHashMap.h>
#include <wtf/WeakPtr.h>
#include <wtf/text/AtomString.h>

namespace WebCore {

class CustomElementRegistry;
class LocalDOMWindow;
class WindowServices;
class Document;
class Element;
class Node;
class QualifiedName;

// Parse-only (docs/M7-SPEC.md decision 8): there is no define(), so no element ever has a definition and no
// reaction runs; the registry only records which registry (global or scoped) an element or tree scope uses.
class CustomElementRegistry : public RefCounted<CustomElementRegistry>, public ContextDestructionObserver {
public:
    static Ref<CustomElementRegistry> create(ScriptExecutionContext&, LocalDOMWindow&);
    static Ref<CustomElementRegistry> create(ScriptExecutionContext&, WindowServices&);
    static Ref<CustomElementRegistry> create(ScriptExecutionContext&);
    ~CustomElementRegistry();

    // ContextDestructionObserver.
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    bool isScoped() const { return !m_window; }
    Document* NODELETE document() const;

    static CustomElementRegistry* registryForElement(const Element& element)
    {
        if (element.usesNullCustomElementRegistry())
            return nullptr;
        if (element.usesScopedCustomElementRegistryMap()) [[unlikely]]
            return scopedCustomElementRegistryMap().get(element);
        return element.treeScope().customElementRegistry();
    }

    static CustomElementRegistry* registryForNodeOrTreeScope(const Node& node, const TreeScope& treeScope)
    {
        if (node.usesNullCustomElementRegistry()) {
            ASSERT(is<Element>(node) || node.isTreeScope() || node.isDocumentFragment());
            return nullptr;
        }
        if (auto* element = dynamicDowncast<Element>(node); element && element->usesScopedCustomElementRegistryMap()) [[unlikely]]
            return scopedCustomElementRegistryMap().get(*element);
        return treeScope.customElementRegistry();
    }

    static void addToScopedCustomElementRegistryMap(Element&, CustomElementRegistry&);
    static void removeFromScopedCustomElementRegistryMap(Element&);

private:
    CustomElementRegistry(ScriptExecutionContext&, WindowServices&);
    CustomElementRegistry(ScriptExecutionContext&);

    static WeakHashMap<Element, Ref<CustomElementRegistry>, WeakPtrImplWithEventTargetData>& NODELETE scopedCustomElementRegistryMap();

    WeakPtr<EventTarget, WeakPtrImplWithEventTargetData> m_window;
    WindowServices* m_windowServices { nullptr }; // Borrowed while m_window is alive.
};

}
