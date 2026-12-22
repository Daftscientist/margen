// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#pragma once

#include <functional>
#include <string>

namespace WebCore {
class PasteboardStrategy;
}

namespace Margen {

// Connects WebCore's pasteboard to the host. The clipboard is process-wide, so the bridge is too.
struct ClipboardBridge {
    std::function<void(const std::string& text, const std::string& html)> write;
    // Fills `text` and returns true when the host has text to paste.
    std::function<bool(std::string& text)> readText;
};

void setClipboardBridge(ClipboardBridge);

// Owned by the platform strategies.
WebCore::PasteboardStrategy* createPasteboardStrategy();

} // namespace Margen
