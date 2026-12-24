// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over the two layouts: of a document without a render tree (Layout::RendererFreeDocumentLayout), and of a render tree
// (Layout::RenderTreeDocumentLayout). Lay a document out, then read the geometry of the boxes its nodes generate. Documents and nodes are the raw `WebCore::Node*` handles
// of domtree's C ABI; a layout is an opaque handle owned by the caller. Every function runs on the process's engine
// thread (margen_wtf::engine), after the cssstyle crate's style layer is registered.
#include "config.h"
#include "Document.h"
#include "DocumentGeometry.h"
#include "Element.h"
#include "Node.h"
#include "RenderTreeDocumentLayout.h"
#include "RendererFreeDocumentLayout.h"
#include <cstdlib>
#include <cstring>
#include <wtf/text/WTFString.h>

// The handles of margen/boxlayout.h and margen/domtree.h are these engine objects.
#define MARGEN_DOMTREE_HANDLE_TYPES
typedef WebCore::Node margen_dom_node;
#define MARGEN_BOXLAYOUT_HANDLE_TYPES
typedef WebCore::Layout::DocumentGeometry margen_boxlayout;
#include <margen/boxlayout.h>

// Every C function defined here is declared in margen/boxlayout.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;
using Layout::DocumentGeometry;
using Layout::RenderTreeDocumentLayout;
using Layout::RendererFreeDocumentLayout;

namespace {

// A UTF-8 copy the caller frees with margen_boxlayout_string_free().
void copyOut(const String& string, char** out, size_t* length)
{
    auto utf8 = string.utf8();
    *out = static_cast<char*>(std::malloc(utf8.length() + 1));
    std::memcpy(*out, utf8.data(), utf8.length());
    (*out)[utf8.length()] = 0;
    *length = utf8.length();
}

} // namespace

extern "C" {

// Lays out the document `documentNode`. Returns the layout (free it with margen_boxlayout_free), or null with `status`
// set: 1 when the node is not a document, 2 when the document has no viewport, 3 when it needs a box this layout does
// not build yet (then `detail` is a UTF-8 explanation; free it with margen_boxlayout_string_free()).
DocumentGeometry* margen_boxlayout_layout(Node* documentNode, int* status, char** detail, size_t* detailLength)
{
    *status = 0;
    *detail = nullptr;
    *detailLength = 0;
    RefPtr document = dynamicDowncast<Document>(documentNode);
    if (!document) {
        *status = 1;
        return nullptr;
    }
    using Status = RendererFreeDocumentLayout::Status;
    auto layoutStatus = Status::Ok;
    String explanation;
    auto layout = RendererFreeDocumentLayout::layout(*document, layoutStatus, explanation);
    switch (layoutStatus) {
    case Status::Ok:
        return layout.release();
    case Status::NoViewport:
        *status = 2;
        return nullptr;
    case Status::Unsupported:
        *status = 3;
        copyOut(explanation, detail, detailLength);
        return nullptr;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

// Gives a document the layout services of the render tree it will have (see RenderTreeDocumentLayout).
DocumentGeometry* margen_boxlayout_attach(Node* documentNode, int* status)
{
    *status = 0;
    RefPtr document = dynamicDowncast<Document>(documentNode);
    if (!document) {
        *status = 1;
        return nullptr;
    }
    auto layout = RenderTreeDocumentLayout::create(*document);
    if (!layout)
        *status = 4;
    return layout.release();
}

// Lays out the render tree. `layout` is one margen_boxlayout_attach() made; the Rust side has a type of its own for those.
int margen_boxlayout_run(DocumentGeometry* layout, char** detail, size_t* detailLength)
{
    *detail = nullptr;
    *detailLength = 0;
    using Status = RenderTreeDocumentLayout::Status;
    String explanation;
    switch (static_cast<RenderTreeDocumentLayout*>(layout)->layout(explanation)) {
    case Status::Ok:
        return 0;
    case Status::Unsupported:
        copyOut(explanation, detail, detailLength);
        return 3;
    case Status::NoRenderTree:
        return 5;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

// `layout` is one margen_boxlayout_attach() made, as for margen_boxlayout_run().
char* margen_boxlayout_dump(DocumentGeometry* layout, size_t* length)
{
    char* text = nullptr;
    copyOut(static_cast<RenderTreeDocumentLayout*>(layout)->dump(), &text, length);
    return text;
}

void margen_boxlayout_free(DocumentGeometry* layout)
{
    delete layout;
}

// The geometry of the box `node` generates, as 16 floats: the border box (x, y, width, height), then the margins, the
// borders and the padding, each as top, right, bottom, left. Returns 0 when the node generates no box.
int margen_boxlayout_box(DocumentGeometry* layout, Node* node, float* out)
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
size_t margen_boxlayout_fragments(DocumentGeometry* layout, Node* node, margen_boxlayout_fragment** out)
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
size_t margen_boxlayout_lines(DocumentGeometry* layout, Node* node, float** out)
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

// getClientRects() of an element: the border boxes of its box's pieces, as an array of (x, y, width, height) floats (free it
// with margen_boxlayout_rects_free()); returns the number of rectangles, and `*out` is null when there are none.
size_t margen_boxlayout_client_rects(DocumentGeometry* layout, Node* node, float** out)
{
    auto rects = layout->clientRects(*node);
    *out = nullptr;
    if (rects.isEmpty())
        return 0;
    *out = static_cast<float*>(std::malloc(sizeof(float) * 4 * rects.size()));
    for (size_t index = 0; index < rects.size(); ++index) {
        auto& rect = rects[index];
        float values[] = { rect.x(), rect.y(), rect.width(), rect.height() };
        std::memcpy(*out + 4 * index, values, sizeof(values));
    }
    return rects.size();
}

// The CSSOM View geometry of an element. Returns 0 when the node is not an element; an element without a box gets zeros.
// A non-null `out->offset_parent` carries a reference the caller takes over.
int margen_boxlayout_element_metrics(DocumentGeometry* layout, Node* node, margen_boxlayout_metrics* out)
{
    auto metrics = layout->elementMetrics(*node);
    if (!metrics)
        return 0;
    auto& bounds = metrics->boundingClientRect;
    *out = {
        bounds.x(), bounds.y(), bounds.width(), bounds.height(),
        metrics->offsetParent.leakRef(),
        metrics->offsetLeft, metrics->offsetTop, metrics->offsetWidth, metrics->offsetHeight,
        metrics->clientLeft, metrics->clientTop, metrics->clientWidth, metrics->clientHeight,
        metrics->scrollWidth, metrics->scrollHeight,
    };
    return 1;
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

void margen_boxlayout_rects_free(float* rects)
{
    std::free(rects);
}

} // extern "C"
