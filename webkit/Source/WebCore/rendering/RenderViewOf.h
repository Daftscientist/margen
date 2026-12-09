// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

namespace WebCore {

class Document;
class RenderView;

// G3 Z2 (Z36): the render tree of a document (null while it has none). Was Document::renderView(), declared in dom/Document.h and defined
// above render; dom asks Document::hasRenderView(). Defined in stylecompose/DocumentUpdateDriver.cpp, next to the render extension that
// owns the RenderView.
RenderView* renderViewOf(const Document&);

} // namespace WebCore
