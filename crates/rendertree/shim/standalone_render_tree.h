// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// A render tree a program builds itself, for a document no browser shows: the engine's own renderers, created by its renderer
// factory and arranged by its RenderTreeBuilder, from the computed style of the document's elements. A browser keeps its tree
// up to date on every style change through the style composer's update driver; here nothing runs behind the caller's back. The
// tree describes the document as it was at the last update(), except that a node removed from the document takes its renderers
// with it at once (the DOM does that itself, through its render layer).
#pragma once

#include "RenderPtr.h"
#include <memory>
#include <wtf/Noncopyable.h>
#include <wtf/Ref.h>
#include <wtf/TZoneMalloc.h>

namespace WebCore {

class Document;
class RenderView;
class StandaloneFrameView;

class StandaloneRenderTree {
    WTF_MAKE_TZONE_ALLOCATED(StandaloneRenderTree);
    WTF_MAKE_NONCOPYABLE(StandaloneRenderTree);
public:
    enum class Status : uint8_t {
        Ok,
        NoViewport, // The root of the tree is as large as the viewport, so the document needs one.
        HasRenderTree, // A document has one render tree at a time.
    };

    // Whether the document can be given a tree now.
    static Status statusFor(const Document&);

    // The tree of the document as it is now, or null and the reason.
    static std::unique_ptr<StandaloneRenderTree> build(Document&, Status&);
    ~StandaloneRenderTree();

    // Brings the tree up to date with the document and its style. Renderers that still fit stay and take their new style or
    // text; the others are replaced.
    void update();

    RenderView& view() const { return *m_view; }

private:
    explicit StandaloneRenderTree(Document&);

    const Ref<Document> m_document;
    const Ref<StandaloneFrameView> m_frameView;
    RenderView* m_view { nullptr }; // Owned by the document's RenderDocumentExtension, as in the engine.
};

} // namespace WebCore
