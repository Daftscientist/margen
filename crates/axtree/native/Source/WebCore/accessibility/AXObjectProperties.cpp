/*
 * Copyright (C) 2021 Igalia S.L.
 * Copyright (C) 2023-2025 Apple Inc. All rights reserved.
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

#include "config.h"
#include "AXObjectProperties.h"

#include "AccessibilityObject.h"
#include "AccessibilityObjectInlines.h"
#include "RenderObjectInlines.h"
#include "RenderText.h"

namespace WebCore {

String accessibleName(AXCoreObject& object)
{
    if (object.role() == AccessibilityRole::ListBoxOption || object.role() == AccessibilityRole::MenuListOption) {
        auto value = object.stringValue();
        if (!value.isEmpty())
            return value;
    }

    Vector<AccessibilityText> textOrder;
    object.accessibilityText(textOrder);

    for (const auto& text : textOrder) {
        // FIXME: This check is here because AccessibilityNodeObject::titleElementText()
        // appends an empty String for the LabelByElementText source when there is a
        // titleUIElement(). Removing this check makes some fieldsets lose their name.
        if (text.text.isEmpty())
            continue;

        // WebCore Accessibility should provide us with the text alternative computation
        // in the order defined by that spec. So take the first thing that accessibleDescription()
        // does not give.
        if (text.textSource != AccessibilityTextSource::Help && text.textSource != AccessibilityTextSource::Summary)
            return text.text;
    }

    return emptyString();
}

String accessibleDescription(AXCoreObject& object)
{
    Vector<AccessibilityText> textOrder;
    object.accessibilityText(textOrder);

    bool nameTextAvailable = false;
    for (const auto& text : textOrder) {
        // WebCore Accessibility should provide us with the text alternative computation
        // in the order defined by that spec. So take the first thing that accessibleName()
        // does not give.
        if (text.textSource == AccessibilityTextSource::Help || text.textSource == AccessibilityTextSource::Summary)
            return text.text;

        // If there is no other text alternative, the title tag contents will have been
        // used for the name. We don't want to duplicate it here.
        if (text.textSource == AccessibilityTextSource::TitleTag && nameTextAvailable)
            return text.text;

        nameTextAvailable = true;
    }

    return emptyString();
}

String accessibleText(AccessibilityObject& object)
{
    if (object.isTextControl())
        return object.doAXStringForRange({ 0, String::MaxLength });

    auto value = object.stringValue();
    if (!value.isNull())
        return value;

    return object.textUnderElement(TextUnderElementMode(TextUnderElementMode::Children::IncludeAllChildren));
}

unsigned AccessibilityObject::getLengthForTextRange() const
{
    // FIXME: this should probably be in sync with the text that a platform bridge gives for the object (AccessibilityObjectAtspi::text()).
    unsigned textLength = text().length();
    if (textLength)
        return textLength;

    Node* node = this->node();
    RenderObject* renderer = node ? node->renderer() : nullptr;
    if (is<RenderText>(renderer))
        textLength = downcast<RenderText>(*renderer).text().length();

    if (!textLength && allowsTextRanges())
        textLength = textUnderElement(TextUnderElementMode(TextUnderElementMode::Children::IncludeAllChildren)).length();

    return textLength;
}

bool AccessibilityObject::allowsTextRanges() const
{
    return true;
}

static bool shouldIncludeOrientationState(const AXCoreObject& coreObject)
{
    return coreObject.isComboBox()
        || coreObject.isRadioGroup()
        || coreObject.isTreeGrid()
        || coreObject.isScrollbar()
        || coreObject.isListBox()
        || coreObject.isMenu()
        || coreObject.isTree()
        || coreObject.isMenuBar()
        || coreObject.isSplitter()
        || coreObject.isTabList()
        || coreObject.isToolbar()
        || coreObject.isSlider();
}

OptionSet<AXState> accessibleStates(AccessibilityObject& object)
{
    OptionSet<AXState> states;

    if (object.isEnabled()) {
        states.add(AXState::Enabled);
        states.add(AXState::Sensitive);
    }

    if (object.isVisible()) {
        states.add(AXState::Visible);
        if (!object.isOffScreen())
            states.add(AXState::Showing);
    }

    if (object.isSelectedOptionActive() || object.currentState() != AccessibilityCurrentState::False)
        states.add(AXState::Active);

    if (object.canSetFocusAttribute())
        states.add(AXState::Focusable);

    if (object.isFocused() && !object.activeDescendant())
        states.add(AXState::Focused);
    else if (object.isActiveDescendantOfFocusedContainer()) {
        states.add(AXState::Focusable);
        states.add(AXState::Focused);
    }

    if (object.canSetValueAttribute()) {
        if (object.supportsChecked())
            states.add(AXState::Checkable);

        if (object.isTextControl() || object.isNonNativeTextControl())
            states.add(AXState::Editable);
    } else if (object.supportsReadOnly())
        states.add(AXState::ReadOnly);

    if (object.isChecked())
        states.add(AXState::Checked);

    if (object.isPressed())
        states.add(AXState::Pressed);

    if (object.isRequired())
        states.add(AXState::Required);

    if (object.role() == AccessibilityRole::TextArea || object.ariaIsMultiline())
        states.add(AXState::MultiLine);
    else if (object.role() == AccessibilityRole::TextField || object.role() == AccessibilityRole::SearchField)
        states.add(AXState::SingleLine);

    if (object.isTextControl())
        states.add(AXState::SelectableText);

    if (object.canSetSelectedAttribute())
        states.add(AXState::Selectable);

    if (object.isMultiSelectable())
        states.add(AXState::Multiselectable);

    if (object.isSelected())
        states.add(AXState::Selected);

    if (object.canSetExpandedAttribute())
        states.add(AXState::Expandable);

    if (object.isExpanded())
        states.add(AXState::Expanded);

    if (object.selfOrAncestorLinkHasPopup())
        states.add(AXState::HasPopup);

    if (shouldIncludeOrientationState(object)) {
        switch (object.orientation()) {
        case AccessibilityOrientation::Horizontal:
            states.add(AXState::Horizontal);
            break;
        case AccessibilityOrientation::Vertical:
            states.add(AXState::Vertical);
            break;
        case AccessibilityOrientation::Undefined:
            break;
        }
    }

    if (object.isIndeterminate())
        states.add(AXState::Indeterminate);
    else if ((object.isCheckboxOrRadio() || object.isMenuItem() || object.isToggleButton()) && object.checkboxOrRadioValue() == AccessibilityButtonState::Mixed)
        states.add(AXState::Indeterminate);

    if (object.isModalNode())
        states.add(AXState::Modal);

    if (object.isBusy())
        states.add(AXState::Busy);

    if (object.invalidStatus() != "false"_s)
        states.add(AXState::InvalidEntry);

    if (object.supportsAutoComplete() && object.autoCompleteValue() != "none"_s)
        states.add(AXState::SupportsAutocompletion);

    return states;
}

} // namespace WebCore
