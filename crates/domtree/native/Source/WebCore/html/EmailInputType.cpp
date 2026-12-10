/*
 * This file is part of the WebKit project.
 *
 * Copyright (C) 2009 Michelangelo De Simone <micdesim@gmail.com>
 * Copyright (C) 2010 Google Inc. All rights reserved.
 * Copyright (C) 2018-2025 Apple Inc. All rights reserved.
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
 *
 */

#include "config.h"
#include "EmailInputType.h"

#include "HTMLInputElement.h"
#include "HTMLNames.h"
#include "HTMLParserIdioms.h"
#include "InputTypeNames.h"
#include "LocalizedStrings.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/StringBuilder.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(EmailInputType);

using namespace HTMLNames;

static bool isEmailLocalPartCharacter(char16_t character)
{
    if (isASCIIAlphanumeric(character))
        return true;
    switch (character) {
    case '.': case '!': case '#': case '$': case '%': case '&': case '\'': case '*': case '+': case '/':
    case '=': case '?': case '^': case '_': case '`': case '{': case '|': case '}': case '~': case '-':
        return true;
    default:
        return false;
    }
}

// https://html.spec.whatwg.org/#valid-e-mail-address: the spec's regular expression
// ^[a-zA-Z0-9.!#$%&'*+/=?^_`{|}~-]+@[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?(?:\.[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?)*$
// checked by hand.
static bool isValidEmailAddress(StringView address)
{
    size_t at = address.find('@');
    if (!at || at == notFound || at + 1 == address.length())
        return false;
    for (auto character : address.left(at).codeUnits()) {
        if (!isEmailLocalPartCharacter(character))
            return false;
    }
    for (auto label : address.substring(at + 1).splitAllowingEmptyEntries('.')) {
        if (label.isEmpty() || label.length() > 63 || label[0] == '-' || label[label.length() - 1] == '-')
            return false;
        for (auto character : label.codeUnits()) {
            if (!isASCIIAlphanumeric(character) && character != '-')
                return false;
        }
    }
    return true;
}

const AtomString& EmailInputType::formControlType() const
{
    return InputTypeNames::email();
}

bool EmailInputType::typeMismatchFor(StringView value) const
{
    ASSERT(element());
    if (value.isEmpty())
        return false;
    if (!element()->multiple())
        return !isValidEmailAddress(value);
    for (auto address : value.splitAllowingEmptyEntries(',')) {
        if (!isValidEmailAddress(address.trim(isASCIIWhitespace<char16_t>)))
            return true;
    }
    return false;
}

bool EmailInputType::typeMismatch() const
{
    ASSERT(element());
    return typeMismatchFor(protect(element())->value());
}

String EmailInputType::typeMismatchText() const
{
    ASSERT(element());
    return element()->multiple() ? validationMessageTypeMismatchForMultipleEmailText() : validationMessageTypeMismatchForEmailText();
}

bool EmailInputType::supportsSelectionAPI() const
{
    return false;
}

void EmailInputType::attributeChanged(const QualifiedName& name)
{
    if (name == multipleAttr) {
        Ref element = *this->element();
        element->setValueInternal(sanitizeValue(element->value()), TextFieldEventBehavior::DispatchNoEvent);
    }

    BaseTextInputType::attributeChanged(name);
}

ValueOrReference<String> EmailInputType::sanitizeValue(const String& proposedValue LIFETIME_BOUND) const
{
    // Passing a lambda instead of a function name helps the compiler inline isHTMLLineBreak.
    String noLineBreakValue = proposedValue;
    if (containsHTMLLineBreak(proposedValue)) [[unlikely]] {
        noLineBreakValue = proposedValue.removeCharacters([](auto character) {
            return isHTMLLineBreak(character);
        });
    }

    ASSERT(element());
    if (!element()->multiple())
        return noLineBreakValue.trim(isASCIIWhitespace);
    StringBuilder strippedValue;
    bool first = true;
    for (auto address : StringView(noLineBreakValue).splitAllowingEmptyEntries(',')) {
        if (!first)
            strippedValue.append(',');
        first = false;
        strippedValue.append(address.trim(isASCIIWhitespace));
    }
    return String { strippedValue.toString() };
}

} // namespace WebCore
