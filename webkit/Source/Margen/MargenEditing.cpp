// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "MargenEditing.h"

#include <WebCore/DocumentInlines.h>
#include <WebCore/Editor.h>
#include <WebCore/EventNames.h>
#include <WebCore/KeyboardEvent.h>
#include <WebCore/FrameDestructionObserverInlines.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/NodeInlines.h>
#include <WebCore/PlatformKeyboardEvent.h>
#include <wtf/text/WTFString.h>

namespace Margen {

using namespace WebCore;

namespace {

// Windows virtual key codes, which is what WebCore's keyboard events carry.
enum : int {
    VKBack = 0x08,
    VKReturn = 0x0D,
    VKPrior = 0x21,
    VKNext = 0x22,
    VKEnd = 0x23,
    VKHome = 0x24,
    VKLeft = 0x25,
    VKUp = 0x26,
    VKRight = 0x27,
    VKDown = 0x28,
    VKDelete = 0x2E,
};

struct Binding {
    int key;
    bool ctrl;  // Control (or Meta) held
    bool shift;
    const char* command;
};

// Editing key bindings on keydown. Commands that insert text (Enter, Tab) are left to the keypress.
const Binding keyDownBindings[] = {
    { VKBack, false, false, "DeleteBackward" },
    { VKBack, false, true, "DeleteBackward" },
    { VKBack, true, false, "DeleteWordBackward" },
    { VKDelete, false, false, "DeleteForward" },
    { VKDelete, true, false, "DeleteWordForward" },
    { VKLeft, false, false, "MoveLeft" },
    { VKLeft, false, true, "MoveLeftAndModifySelection" },
    { VKLeft, true, false, "MoveWordLeft" },
    { VKLeft, true, true, "MoveWordLeftAndModifySelection" },
    { VKRight, false, false, "MoveRight" },
    { VKRight, false, true, "MoveRightAndModifySelection" },
    { VKRight, true, false, "MoveWordRight" },
    { VKRight, true, true, "MoveWordRightAndModifySelection" },
    { VKUp, false, false, "MoveUp" },
    { VKUp, false, true, "MoveUpAndModifySelection" },
    { VKDown, false, false, "MoveDown" },
    { VKDown, false, true, "MoveDownAndModifySelection" },
    { VKHome, false, false, "MoveToBeginningOfLine" },
    { VKHome, false, true, "MoveToBeginningOfLineAndModifySelection" },
    { VKHome, true, false, "MoveToBeginningOfDocument" },
    { VKHome, true, true, "MoveToBeginningOfDocumentAndModifySelection" },
    { VKEnd, false, false, "MoveToEndOfLine" },
    { VKEnd, false, true, "MoveToEndOfLineAndModifySelection" },
    { VKEnd, true, false, "MoveToEndOfDocument" },
    { VKEnd, true, true, "MoveToEndOfDocumentAndModifySelection" },
    { VKPrior, false, false, "MovePageUp" },
    { VKPrior, false, true, "MovePageUpAndModifySelection" },
    { VKNext, false, false, "MovePageDown" },
    { VKNext, false, true, "MovePageDownAndModifySelection" },
    { 'A', true, false, "SelectAll" },
    { 'C', true, false, "Copy" },
    { 'X', true, false, "Cut" },
    { 'V', true, false, "Paste" },
    { 'Z', true, false, "Undo" },
    { 'Z', true, true, "Redo" },
    { 'Y', true, false, "Redo" },
};

const char* commandForKeyDown(int key, bool ctrl, bool shift)
{
    for (const auto& binding : keyDownBindings) {
        if (binding.key == key && binding.ctrl == ctrl && binding.shift == shift)
            return binding.command;
    }
    return nullptr;
}

} // namespace

void handleKeyboardEvent(KeyboardEvent& event)
{
    RefPtr node = dynamicDowncast<Node>(event.target());
    if (!node)
        return;
    RefPtr frame = node->document().frame();
    if (!frame)
        return;
    Editor& editor = frame->editor();
    bool ctrl = event.ctrlKey() || event.metaKey();

    if (event.type() == eventNames().keydownEvent) {
        const char* name = commandForKeyDown(event.keyCode(), ctrl, event.shiftKey());
        if (!name)
            return;
        auto command = editor.command(String::fromLatin1(name));
        if (command.isTextInsertion())
            return;
        if (command.execute(&event))
            event.setDefaultHandled();
        return;
    }

    if (event.type() != eventNames().keypressEvent || ctrl || event.altKey())
        return;
    unsigned character = event.charCode();
    if (character == '\r') {
        auto command = editor.command(event.shiftKey() ? "InsertLineBreak"_s : "InsertNewline"_s);
        if (command.execute(&event))
            event.setDefaultHandled();
        return;
    }
    // Control characters (Backspace, Escape, ...) are keys, not text.
    if (character < ' ' || character == 0x7F || !editor.canEdit())
        return;
    String text = event.underlyingPlatformEvent() ? event.underlyingPlatformEvent()->text() : String();
    if (text.isEmpty())
        return;
    if (editor.insertText(text, &event))
        event.setDefaultHandled();
}

} // namespace Margen
