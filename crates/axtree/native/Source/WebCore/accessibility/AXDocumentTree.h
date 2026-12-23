// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// The accessibility tree of one document that no page owns, for a program that asks for it: the crate's C interface
// (margen/axtree.h) and Rust API are built on this class.
//
// The document needs a render tree, which says what is displayed. Whoever made the render tree keeps it up to date; the
// accessibility tree follows it at the next update(). Without a layout, what only a layout knows is missing: bounds, and the
// text of list markers. Which blocks have text is then read from the renderers instead of the lines, so the objects are the
// same, but for images and canvases of a pixel or less: only a layout knows that those are left out.

#include <WebCore/FloatRect.h>
#include <memory>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/Noncopyable.h>
#include <wtf/Ref.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/Vector.h>

namespace WebCore {

class AccessibilityObject;
class AXObjectCache;
class Document;
class Node;

class AXDocumentTree {
    WTF_MAKE_TZONE_ALLOCATED_EXPORT(AXDocumentTree, WEBCORE_EXPORT);
    WTF_MAKE_NONCOPYABLE(AXDocumentTree);
public:
    enum class Status : uint8_t {
        Ok,
        NoRenderTree,
        HasPage, // The page that shows the document owns its accessibility tree.
        HasTree, // A document has one accessibility tree at a time.
    };

    // The tree of the document, or null and the reason.
    WEBCORE_EXPORT static std::unique_ptr<AXDocumentTree> build(Document&, Status&);
    WEBCORE_EXPORT ~AXDocumentTree();

    // Brings the tree up to date with everything that changed in the document and its render tree. Objects of nodes that
    // are still displayed stay the same objects.
    WEBCORE_EXPORT void update();

    // The object of the document itself, above all others.
    WEBCORE_EXPORT RefPtr<AccessibilityObject> root() const;

    // The object of a node, or null when the tree leaves the node out: it is not displayed, is hidden from assistive
    // technology, or says nothing of its own (its children are then children of the nearest object above).
    WEBCORE_EXPORT RefPtr<AccessibilityObject> objectForNode(Node&) const;

    Document& document() const { return m_document; }

    // Whether the object is in the tree now. An object can outlive its place: its node was removed or hidden, or the render
    // tree is gone.
    WEBCORE_EXPORT static bool contains(const AccessibilityObject&);

    // The object's parent and children in the tree, without the objects that the tree leaves out.
    WEBCORE_EXPORT static RefPtr<AccessibilityObject> parent(const AccessibilityObject&);
    WEBCORE_EXPORT static Vector<Ref<AccessibilityObject>> children(AccessibilityObject&);

    // Where the object is, in CSS pixels from the top left of the document; nullopt while the document has no layout. As with
    // the focus ring, text that sticks out of the object's box counts.
    WEBCORE_EXPORT static std::optional<FloatRect> bounds(const AccessibilityObject&);

private:
    explicit AXDocumentTree(Document&);
    AXObjectCache* cache() const;

    const Ref<Document> m_document;
};

} // namespace WebCore
