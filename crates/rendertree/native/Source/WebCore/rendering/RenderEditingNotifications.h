// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

namespace WebCore {

class Document;
class RenderInline;
class RenderLayer;

// G3 Z40: the two calls of the render layer into the document's Editor. They are not dom operations (DocumentEditing no longer
// names RenderInline or RenderLayer, G3 P0b af965da5), and G1 keeps the editing runtime out of the render closure, so the render
// layer declares this interface and the editing runtime implements and registers it (registerEditorRenderNotifications(), called
// by registerEngineDOMLayers()). Without a registration the notifications are dropped, as in a render tree with no Editor.
class RenderEditingNotifications {
public:
    virtual void renderLayerDidScroll(Document&, const RenderLayer&) = 0; // Editor::renderLayerDidScroll
    virtual void setWritingSuggestionRenderer(Document&, RenderInline&) = 0; // Editor::setWritingSuggestionRenderer

protected:
    ~RenderEditingNotifications() = default;
};

RenderEditingNotifications& renderEditingNotifications();
void registerRenderEditingNotifications(RenderEditingNotifications&);

// Defined in editing/Editor.cpp.
void registerEditorRenderNotifications();

} // namespace WebCore
