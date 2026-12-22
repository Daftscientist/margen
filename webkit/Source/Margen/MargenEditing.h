// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#pragma once

namespace WebCore {
class KeyboardEvent;
}

namespace Margen {

// WebCore leaves key bindings to the embedder: its keydown and keypress default handlers call the editor
// client, which decides what a key does. This is Margen's answer: editing keys become editor commands
// (delete, move, select, clipboard shortcuts, undo) and typed characters become text insertion.
void handleKeyboardEvent(WebCore::KeyboardEvent&);

} // namespace Margen
