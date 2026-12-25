// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// Where the text a document shows and the places a caret can be come from, in a program that lays out some documents and not
// others.
#pragma once

namespace WebCore {

class EditingLayoutQueries;

// What the render tree says for a document that a layout engine lays out (Element.innerText then leaves out hidden text), and
// what the DOM says without one for every other document, as if this crate were not part of the program.
EditingLayoutQueries& editingServicesByDocument();

} // namespace WebCore
