// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over the layout of a document without a render tree (Layout::RendererFreeDocumentLayout): lay a document out
// once, then read the geometry of the boxes its nodes generate. Documents and nodes are the raw `WebCore::Node*` handles
// of domtree's C ABI; a layout is an opaque handle owned by the caller. Every function runs on the process's engine
// thread (margen_wtf::engine), after the cssstyle crate's style layer is registered.
#include "config.h"
#include "Document.h"
#include "Node.h"
#include "RendererFreeDocumentLayout.h"
#include <cstdlib>
#include <cstring>
#include <wtf/text/WTFString.h>

// The handles of margen/boxlayout.h and margen/domtree.h are these engine objects.
#define MARGEN_DOMTREE_HANDLE_TYPES
typedef WebCore::Node margen_dom_node;
#define MARGEN_BOXLAYOUT_HANDLE_TYPES
typedef WebCore::Layout::RendererFreeDocumentLayout margen_boxlayout;
#include <margen/boxlayout.h>

// Every C function defined here is declared in margen/boxlayout.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;
using DocumentLayout = Layout::RendererFreeDocumentLayout;

extern "C" {

// Lays out the document `documentNode`. Returns the layout (free it with margen_boxlayout_free), or null with `status`
// set: 1 when the node is not a document, 2 when the document has no viewport, 3 when it needs a box this layout does
// not build yet (then `detail` is a UTF-8 explanation; free it with margen_boxlayout_string_free()).
DocumentLayout* margen_boxlayout_layout(Node* documentNode, int* status, char** detail, size_t* detailLength)
{
    *status = 0;
    *detail = nullptr;
    *detailLength = 0;
    RefPtr document = dynamicDowncast<Document>(documentNode);
    if (!document) {
        *status = 1;
        return nullptr;
    }
    auto layoutStatus = DocumentLayout::Status::Ok;
    String explanation;
    auto layout = DocumentLayout::layout(*document, layoutStatus, explanation);
    switch (layoutStatus) {
    case DocumentLayout::Status::Ok:
        return layout.release();
    case DocumentLayout::Status::NoViewport:
        *status = 2;
        return nullptr;
    case DocumentLayout::Status::Unsupported: {
        *status = 3;
        auto utf8 = explanation.utf8();
        *detail = static_cast<char*>(std::malloc(utf8.length() + 1));
        std::memcpy(*detail, utf8.data(), utf8.length());
        (*detail)[utf8.length()] = 0;
        *detailLength = utf8.length();
        return nullptr;
    }
    }
    RELEASE_ASSERT_NOT_REACHED();
}

void margen_boxlayout_free(DocumentLayout* layout)
{
    delete layout;
}

// The geometry of the box `node` generates, as 16 floats: the border box (x, y, width, height), then the margins, the
// borders and the padding, each as top, right, bottom, left. Returns 0 when the node generates no box.
int margen_boxlayout_box(DocumentLayout* layout, Node* node, float* out)
{
    auto geometry = layout->boxGeometry(*node);
    if (!geometry)
        return 0;
    float values[] = {
        geometry->borderBox.x().toFloat(), geometry->borderBox.y().toFloat(), geometry->borderBox.width().toFloat(), geometry->borderBox.height().toFloat(),
        geometry->marginTop.toFloat(), geometry->marginRight.toFloat(), geometry->marginBottom.toFloat(), geometry->marginLeft.toFloat(),
        geometry->borderTop.toFloat(), geometry->borderRight.toFloat(), geometry->borderBottom.toFloat(), geometry->borderLeft.toFloat(),
        geometry->paddingTop.toFloat(), geometry->paddingRight.toFloat(), geometry->paddingBottom.toFloat(), geometry->paddingLeft.toFloat(),
    };
    std::memcpy(out, values, sizeof(values));
    return 1;
}

// The fragments of a text node or an inline box, as an array (free it with margen_boxlayout_fragments_free()); `*out` is
// null when there are none.
size_t margen_boxlayout_fragments(DocumentLayout* layout, Node* node, margen_boxlayout_fragment** out)
{
    auto fragments = layout->fragments(*node);
    *out = nullptr;
    if (fragments.isEmpty())
        return 0;
    *out = static_cast<margen_boxlayout_fragment*>(std::malloc(sizeof(margen_boxlayout_fragment) * fragments.size()));
    for (size_t index = 0; index < fragments.size(); ++index) {
        auto& fragment = fragments[index];
        (*out)[index] = { fragment.rect.x(), fragment.rect.y(), fragment.rect.width(), fragment.rect.height(), fragment.start, fragment.end, fragment.lineIndex };
    }
    return fragments.size();
}

// The line boxes of an element that lays out inline content, as an array of (x, y, width, height) floats (free it with
// margen_boxlayout_lines_free()); returns the number of lines, and `*out` is null when there are none.
size_t margen_boxlayout_lines(DocumentLayout* layout, Node* node, float** out)
{
    auto lines = layout->lineBoxes(*node);
    *out = nullptr;
    if (lines.isEmpty())
        return 0;
    *out = static_cast<float*>(std::malloc(sizeof(float) * 4 * lines.size()));
    for (size_t index = 0; index < lines.size(); ++index) {
        auto& line = lines[index];
        float values[] = { line.x(), line.y(), line.width(), line.height() };
        std::memcpy(*out + 4 * index, values, sizeof(values));
    }
    return lines.size();
}

// The strings and arrays returned here are allocated here, so they are freed here.
void margen_boxlayout_string_free(char* string)
{
    std::free(string);
}

void margen_boxlayout_fragments_free(margen_boxlayout_fragment* fragments)
{
    std::free(fragments);
}

void margen_boxlayout_lines_free(float* lines)
{
    std::free(lines);
}

} // extern "C"
