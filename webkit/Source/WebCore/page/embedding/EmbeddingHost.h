// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// The page runtime's embedding contract (G7 design S9): what the WebCore clients and strategies of the
// embedding layer need from the page that owns them. It speaks the host contract of the hostbridge crate
// (margen/host.h) and nothing of the facade. Implemented by Margen's Page::Impl; the clients reach it as
// Margen::ClientHost (an alias of this class) until they move to page/embedding/ (G7 R7).

#include <functional>
#include <margen/host.h>
#include <string>
#include <vector>

namespace WebCore {

#if MARGEN_INTERACTION
// What a picker request carries, as owned data. The page turns it into the C-shaped PickerRequest.
struct PickerSpec {
    Margen::PickerKind kind { Margen::PickerKind::File };
    double x { 0 }, y { 0 }, width { 0 }, height { 0 };
    bool multiple { false };
    std::string accept;
    std::string color;
    bool supportsAlpha { false };
    std::string inputType;
    std::string value;
    double minimum { 0 }, maximum { 0 }, step { 0 };
    std::vector<std::string> labels;
    std::vector<int> flags;
    int selectedIndex { -1 };
};

// What happens when the host answers (or the request is cancelled).
struct PendingPicker {
    std::function<void(const Margen::PickerResult&)> complete;
    std::function<void()> cancel;
};

#endif // MARGEN_INTERACTION

// What the WebCore clients need from the page that owns them.
class EmbeddingHost {
public:
    virtual ~EmbeddingHost() = default;
    virtual Margen::PageId pageId() const = 0;
    virtual const Margen::HostClient& hostClient() const = 0;
    virtual void viewportSize(int& width, int& height) const = 0;
#if MARGEN_INTERACTION
    // Registers an open picker and asks the host for it (after the current engine call returns, so that
    // WebCore has finished wiring the chooser it is about to receive). Returns the picker id.
    virtual uint32_t openPicker(PickerSpec&&, PendingPicker&&) = 0;
    // The element side went away: forget the request without calling anything.
    virtual void closePicker(uint32_t id) = 0;
#endif
    // Queues a host callback to run once the engine call in progress returns to Margen's own code, so the
    // host may reload or destroy the page from inside the callback.
    virtual void deferHostCall(std::function<void()>&&) = 0;
};

} // namespace WebCore
