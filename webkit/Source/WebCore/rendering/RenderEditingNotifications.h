// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

namespace WebCore {

class Document;
class RenderInline;
class RenderLayer;

// G3 Z40: the two calls of the render layer into the document's Editor. They are not dom operations (DocumentEditing no longer
// names RenderInline or RenderLayer, G3 P0b af965da5) and G1 keeps the editing runtime out of render translation units, so the
// render layer declares them here and editing/Editor.cpp, which owns the Editor, defines them.
void notifyEditorRenderLayerDidScroll(Document&, const RenderLayer&); // Editor::renderLayerDidScroll
void setEditorWritingSuggestionRenderer(Document&, RenderInline&); // Editor::setWritingSuggestionRenderer

} // namespace WebCore
