// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Page::Impl, shared by Engine.cpp and EngineInteraction.cpp (the interaction operations of the full profile).

#pragma once

#include "Internal.h"
#include "MargenClients.h"
#include <WebCore/Element.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/Page.h>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace Margen {

using namespace WebCore;

struct Page::Impl final : public ClientHost {
    Impl(Engine::Impl& engine, PageId id, std::string name, int width, int height, float dpr)
        : engine(engine)
        , id(id)
        , name(std::move(name))
        , width(width)
        , height(height)
        , dpr(dpr)
    {
    }

    ~Impl() { page = nullptr; }

    // ClientHost
    PageId pageId() const final { return id; }
    const HostClient& hostClient() const final { return engine.client; }
    void viewportSize(int& w, int& h) const final
    {
        w = width;
        h = height;
    }
#if MARGEN_INTERACTION
    uint32_t openPicker(PickerSpec&&, PendingPicker&&) final;
    void closePicker(uint32_t pickerId) final { pickers.erase(pickerId); }
#endif
    void deferHostCall(std::function<void()>&& work) final { deferred.push_back(std::move(work)); }
    // Host callbacks that were queued while WebCore was in the middle of an operation run once it is back
    // in our code (see openPicker).
    void flushHostCallbacks();
    void applyMediaFeatures();
    RefPtr<Element> elementById(const std::string& elementId) const;

    LocalFrame* frame() const { return page ? page->localMainFrame() : nullptr; }

    // Creates a fresh WebCore page, frame and view; every loadHTML starts from one.
    bool createWebCorePage(std::string& error);
    // Creates a fresh page with an open, empty document; its content goes to the loader's writer. Null when it cannot.
    RefPtr<WebCore::DocumentLoader> beginDocument(const std::string& baseURL, const std::string& mimeType);
    // Waits for subresources the document refers to, then brings style and layout up to date.
    void settleAndLayout();

    Engine::Impl& engine;
    PageId id;
    std::string name;
    int width;
    int height;
    float dpr;
    MediaFeatures media;
    bool forceStandards { true };
    bool overlayScrollbarsHidden { false };
#if MARGEN_INTERACTION
    std::map<uint32_t, PendingPicker> pickers;
    uint32_t nextPickerId { 1 };
#endif
    std::vector<std::function<void()>> deferred;
    RefPtr<WebCore::Page> page;
};

// Runs the host callbacks queued by an engine call when that call ends.
struct HostCallbackScope {
    explicit HostCallbackScope(Page::Impl& impl)
        : impl(impl)
    {
    }
    ~HostCallbackScope() { impl.flushHostCallbacks(); }
    Page::Impl& impl;
};

} // namespace Margen
