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
#include "BaseTextInputType.h"

#include "Document.h"
#include "ElementInlines.h"
#include "HTMLInputElement.h"
#include "HTMLNames.h"
#include <unicode/uregex.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(BaseTextInputType);

using namespace HTMLNames;

bool BaseTextInputType::patternMismatch(StringView value) const
{
    ASSERT(element());
    Ref element = *this->element();
    const AtomString& rawPattern = element->attributeWithoutSynchronization(patternAttr);
    if (rawPattern.isNull() || value.isEmpty())
        return false;

    // The pattern is compiled with ICU's regular expression engine (JavaScript's engine is gone; see docs/DECISIONS.md, M7).
    // ICU syntax covers the patterns used on forms; a pattern ICU rejects imposes no constraint, as an invalid one does.
    UErrorCode status = U_ZERO_ERROR;
    auto patternCharacters = StringView { rawPattern }.upconvertedCharacters();
    std::unique_ptr<URegularExpression, decltype(&uregex_close)> regex(uregex_open(patternCharacters.get(), rawPattern.length(), 0, nullptr, &status), &uregex_close);
    if (U_FAILURE(status) || !regex) {
        protect(element->document())->addConsoleMessage(MessageSource::Other, MessageLevel::Warning, makeString("Pattern attribute value '"_s, rawPattern, "' is not a valid regular expression."_s));
        return false;
    }

    auto valuePatternMismatch = [&regex](StringView value) {
        UErrorCode status = U_ZERO_ERROR;
        auto characters = value.upconvertedCharacters();
        uregex_setText(regex.get(), characters.get(), value.length(), &status);
        bool matches = U_SUCCESS(status) && uregex_matches(regex.get(), 0, &status);
        return !matches || U_FAILURE(status);
    };

    if (isEmailField() && element->multiple()) {
        for (auto splitValue : value.split(',')) {
            if (valuePatternMismatch(splitValue))
                return true;
        }
        return false;
    }
    return valuePatternMismatch(value);
}

bool BaseTextInputType::supportsPlaceholder() const
{
    return true;
}

bool BaseTextInputType::supportsSelectionAPI() const
{
    return true;
}

bool BaseTextInputType::dirAutoUsesValue() const
{
    return true;
}

} // namespace WebCore
