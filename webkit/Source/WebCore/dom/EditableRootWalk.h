// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

namespace WebCore {

class Element;
class Node;

// Classifies elements as text controls for the HasEditableAXRole editability policy (G1 Z-B, U4).
// The DOM owns the ancestor walk below; the classifier is injected. Accessibility supplies the one
// in use, AXObjectCache (role resolution, creating AX objects on demand), and only while the
// document's AX cache exists (Document::axSink()); without one the editing callers keep their
// no-cache fallbacks.
class TextControlClassifier {
public:
    virtual ~TextControlClassifier() = default;
    virtual bool isEditableRootTextControl(const Element&) = 0;
};

// The node's root editable element, replaced by the outermost inclusive ancestor element (from the
// node if it is an element, else from its parent element) that the classifier calls a text control.
// The classifier is asked about every ancestor, innermost first.
const Element* rootEditableElementIncludingTextControls(const Node&, TextControlClassifier&);

} // namespace WebCore
