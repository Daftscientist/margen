// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

namespace WebCore {

struct SettingsValues;

// Margen's settings: which features of HTML and CSS are on. Every Settings object starts with them (the constructor in the
// generated Settings.cpp calls this), and so does a CSSParserContext that is made without a document. So a style sheet means
// the same in a page of the whole engine, in a Window, in a document that a crate makes and in the CSS parser alone.
void applySettingsProfile(SettingsValues&);

} // namespace WebCore
