/*
 * Copyright (C) 2021 Igalia S.L.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#pragma once

// The name, description, text and states of an accessibility object, as assistive technology is told them. Every way out of the
// tree uses these: the AT-SPI bridge and AXDocumentTree.

#include <wtf/Forward.h>
#include <wtf/OptionSet.h>

namespace WebCore {

class AXCoreObject;
class AccessibilityObject;

enum class AXState : uint32_t {
    Enabled                = 1u << 0,  // Can be used: not disabled.
    Sensitive              = 1u << 1,  // Reacts to the user. The same as Enabled today; AT-SPI has both.
    Visible                = 1u << 2,  // Is not hidden by its style.
    Showing                = 1u << 3,  // Is visible and inside the viewport.
    Active                 = 1u << 4,  // Is the current item of its set (aria-current), or the active option of its list.
    Focusable              = 1u << 5,  // Can take the focus.
    Focused                = 1u << 6,  // Has the focus, itself or as the active descendant of what has it.
    Checkable              = 1u << 7,  // Can be checked.
    Editable               = 1u << 8,  // Its text can be edited.
    ReadOnly               = 1u << 9,  // Has a value that cannot be changed.
    Checked                = 1u << 10, // Is checked.
    Pressed                = 1u << 11, // Is a toggle button that is pressed.
    Required               = 1u << 12, // Must be filled in.
    MultiLine              = 1u << 13, // Is a text field of several lines.
    SingleLine             = 1u << 14, // Is a text field of one line.
    SelectableText         = 1u << 15, // Its text can be selected with a caret.
    Selectable             = 1u << 16, // Can be selected.
    Multiselectable        = 1u << 17, // Several of its items can be selected.
    Selected               = 1u << 18, // Is selected.
    Expandable             = 1u << 19, // Can be expanded and collapsed.
    Expanded               = 1u << 20, // Is expanded.
    HasPopup               = 1u << 21, // Opens a menu or another popup.
    Horizontal             = 1u << 22, // Is laid out horizontally.
    Vertical               = 1u << 23, // Is laid out vertically.
    Indeterminate          = 1u << 24, // Is neither checked nor unchecked, or has no known value.
    Modal                  = 1u << 25, // Is a modal dialog.
    Busy                   = 1u << 26, // Is being updated (aria-busy).
    InvalidEntry           = 1u << 27, // Holds a value that is not valid.
    SupportsAutocompletion = 1u << 28, // Suggests completions of what is typed.
};

// What the object is called: its label, alternative text or content, in the order of the accessible name computation.
WEBCORE_EXPORT String accessibleName(AXCoreObject&);

// What is said about the object besides its name, such as a title or the help text. Empty when there is nothing.
WEBCORE_EXPORT String accessibleDescription(AXCoreObject&);

// The text the object shows, with that of everything inside it. A run of text has no object of its own in the tree: it belongs
// to the object it is in.
WEBCORE_EXPORT String accessibleText(AccessibilityObject&);

WEBCORE_EXPORT OptionSet<AXState> accessibleStates(AccessibilityObject&);

} // namespace WebCore
