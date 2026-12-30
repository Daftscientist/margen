// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The geometry of a document that has no render tree. Script asks an element where it is (getBoundingClientRect(),
// offsetTop, clientWidth, ...); WebKit's DOM passes the question to DocumentLayoutQueries, which the render layer answers in
// a browser. Here a layout engine from a crate above answers it instead: it registers itself once for the process
// (margen_dom_register_layout_engine), a program turns it on for the documents it wants laid out
// (margen_dom_set_document_layout), and this file lays such a document out when geometry is asked for, keeps the layout as
// long as it is current, and answers from it.
//
// A document nobody turned on or off (one made by DOMImplementation.createHTMLDocument(), for example) is in no window. It is not
// displayed, so its elements have the geometry the web gives an element that is not rendered: zeros.
#include "config.h"

#include "DOMLayerRegistry.h"
#include "DOMRectList.h"
#include "DOMStyleLayer.h"
#include "Document.h"
#include "Element.h"
#include "ElementInlines.h"
#include "FloatRect.h"
#include "NullDocumentLayoutQueries.h"
#include "StyleEnvironment.h"
#include "glue/MargenGlue.h"
#include <cstdlib>
#include <cstring>
#include <wtf/MainThread.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/WeakHashMap.h>
#include <wtf/text/CString.h>

// A node handle of margen/domtree.h is the engine's Node.
#define MARGEN_DOMTREE_HANDLE_TYPES
typedef WebCore::Node margen_dom_node;
#include <margen/domtree.h>

// Every C function defined here is declared in margen/domtree.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

// Why a layout failed, written by the engine while it lays out.
struct margen_dom_layout_error {
    String message;
};

// The rectangles of an element's boxes, written by the engine.
struct margen_dom_client_rects {
    Vector<WebCore::FloatRect> rects;
};

namespace WebCore {

namespace {

std::optional<margen_dom_layout_engine>& registeredEngine()
{
    static NeverDestroyed<std::optional<margen_dom_layout_engine>> engine;
    return engine.get();
}

// How a document is laid out for script, and its layout while there is one.
//
// A layout holds references to its document and nodes, so a document that held its own layout would never be freed. The
// program that turns layout on therefore says who keeps it: with MARGEN_DOM_LAYOUT_KEPT a layout stays until the document or
// its styles change or the mode does (a window uses it for as long as it lives), with MARGEN_DOM_LAYOUT_PER_CALL it goes
// when the call that asked for it returns (documents that outlive their window).
class DocumentGeometry {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(DocumentGeometry);
    WTF_MAKE_NONCOPYABLE(DocumentGeometry);
public:
    DocumentGeometry() = default;
    ~DocumentGeometry() { discard(); }

    // Null for a document that no window has said anything about.
    static DocumentGeometry* of(const Document&);
    static DocumentGeometry& ensure(const Document&);

    bool isOn() const { return m_mode != MARGEN_DOM_LAYOUT_OFF; }
    void setMode(margen_dom_layout_mode);

    // Lays the document out unless its layout is current. False when it cannot be laid out: failure() says why.
    bool update(Document&);
    const String& failure() const { return m_failure; }

    // The answers of the current layout. Zeros and nothing when there is none.
    const margen_dom_element_geometry& geometryOf(Element&);
    Element* offsetParentOf(Element&);
    Vector<FloatRect> clientRectsOf(Element&);

    // Keeps the layout from being laid out again and again by the questions of one call.
    class Use {
        WTF_MAKE_NONCOPYABLE(Use);
    public:
        explicit Use(DocumentGeometry& geometry)
            : m_geometry(geometry)
        {
            ++m_geometry.m_uses;
        }
        ~Use()
        {
            if (!--m_geometry.m_uses && m_geometry.m_mode != MARGEN_DOM_LAYOUT_KEPT)
                m_geometry.discard();
        }
    private:
        DocumentGeometry& m_geometry;
    };

private:
    void discard();

    margen_dom_layout_mode m_mode { MARGEN_DOM_LAYOUT_OFF };
    unsigned m_uses { 0 };
    bool m_isLayingOut { false };

    margen_dom_layout* m_layout { nullptr };
    String m_failure;
    // What the layout (or the failure) was made from: the tree, and the styles computed from it.
    struct Version {
        uint64_t tree;
        uint64_t style;
        bool operator==(const Version&) const = default;
    };
    std::optional<Version> m_version;

    // The element asked about last: a program usually reads several values of one element. The pointer is only compared; the
    // layout keeps every element that has a box alive, and the others all have the same answer.
    const Element* m_lastElement { nullptr };
    margen_dom_element_geometry m_lastGeometry { };
    RefPtr<Element> m_lastOffsetParent;
};

using DocumentGeometryMap = WeakHashMap<Document, std::unique_ptr<DocumentGeometry>, WeakPtrImplWithEventTargetData>;

DocumentGeometryMap& documentGeometries()
{
    static MainThreadNeverDestroyed<DocumentGeometryMap> geometries;
    return geometries.get();
}

DocumentGeometry* DocumentGeometry::of(const Document& document)
{
    auto& geometries = documentGeometries();
    auto found = geometries.find(document);
    return found == geometries.end() ? nullptr : found->value.get();
}

DocumentGeometry& DocumentGeometry::ensure(const Document& document)
{
    return *documentGeometries().ensure(document, [] { return makeUnique<DocumentGeometry>(); }).iterator->value;
}

void DocumentGeometry::setMode(margen_dom_layout_mode mode)
{
    m_mode = mode;
    if (mode != MARGEN_DOM_LAYOUT_KEPT && !m_uses)
        discard();
}

void DocumentGeometry::discard()
{
    m_version = std::nullopt;
    m_failure = { };
    m_lastElement = nullptr;
    m_lastGeometry = { };
    m_lastOffsetParent = nullptr;
    if (auto* layout = std::exchange(m_layout, nullptr))
        registeredEngine()->release(layout);
}

bool DocumentGeometry::update(Document& document)
{
    // The engine computes styles while it lays out, and nothing it calls may ask for the geometry it is working out.
    if (m_isLayingOut)
        return false;
    auto version = Version { document.domTreeVersion(), DOMLayerRegistry::style().computedStyleGeneration(document) };
    if (m_version == version)
        return m_layout;

    discard();
    auto& engine = registeredEngine();
    if (!engine) {
        m_failure = "no layout engine is part of this program"_s;
        return false;
    }
    m_isLayingOut = true;
    auto error = margen_dom_layout_error { };
    m_layout = engine->layout(engine->context, margen_dom_document_of(&document), &error);
    m_isLayingOut = false;
    m_failure = WTF::move(error.message);
    m_version = version;
    return m_layout;
}

const margen_dom_element_geometry& DocumentGeometry::geometryOf(Element& element)
{
    if (m_layout && m_lastElement != &element) {
        m_lastGeometry = { };
        registeredEngine()->element_geometry(m_layout, &element, &m_lastGeometry);
        // The engine hands over a reference to the offset parent.
        RefPtr<Node> offsetParent = adoptRef(std::exchange(m_lastGeometry.offset_parent, nullptr));
        m_lastOffsetParent = dynamicDowncast<Element>(WTF::move(offsetParent));
        m_lastElement = &element;
    }
    return m_lastGeometry;
}

Element* DocumentGeometry::offsetParentOf(Element& element)
{
    geometryOf(element);
    return m_lastOffsetParent.get();
}

Vector<FloatRect> DocumentGeometry::clientRectsOf(Element& element)
{
    auto list = margen_dom_client_rects { };
    if (m_layout)
        registeredEngine()->client_rects(m_layout, &element, &list);
    return WTF::move(list.rects);
}

// Element's geometry members for the documents that a layout engine without a render tree lays out. Everything else a render
// tree would answer (hit tests, scrolling, the rectangles of ranges, ...) keeps the null answer; the web API refuses those
// members for a document of a window (margen::glue::LayoutForCall, needsRenderTree) instead of passing the null answer on.
class LaidOutDocumentQueries final : public NullDocumentLayoutQueries {
public:
    int offsetLeft(Element& element) final { return ask(element, &margen_dom_element_geometry::offset_left); }
    int offsetTop(Element& element) final { return ask(element, &margen_dom_element_geometry::offset_top); }
    int offsetWidth(Element& element) final { return ask(element, &margen_dom_element_geometry::offset_width); }
    int offsetHeight(Element& element) final { return ask(element, &margen_dom_element_geometry::offset_height); }
    int clientLeft(Element& element) final { return ask(element, &margen_dom_element_geometry::client_left); }
    int clientTop(Element& element) final { return ask(element, &margen_dom_element_geometry::client_top); }
    int clientWidth(Element& element) final { return ask(element, &margen_dom_element_geometry::client_width); }
    int clientHeight(Element& element) final { return ask(element, &margen_dom_element_geometry::client_height); }
    int scrollLeft(Element& element) final { return ask(element, &margen_dom_element_geometry::scroll_left); }
    int scrollTop(Element& element) final { return ask(element, &margen_dom_element_geometry::scroll_top); }
    int scrollWidth(Element& element) final { return ask(element, &margen_dom_element_geometry::scroll_width); }
    int scrollHeight(Element& element) final { return ask(element, &margen_dom_element_geometry::scroll_height); }

    Element* offsetParent(Element& element) final
    {
        return withLayout(element, [&](auto& geometry) { return geometry.offsetParentOf(element); });
    }
    FloatRect boundingClientRect(Element& element) final
    {
        return withLayout(element, [&](auto& geometry) {
            auto& values = geometry.geometryOf(element);
            return FloatRect { values.x, values.y, values.width, values.height };
        });
    }
    Ref<DOMRectList> clientRects(Element& element) final
    {
        return DOMRectList::create(withLayout(element, [&](auto& geometry) { return geometry.clientRectsOf(element); }));
    }
    using NullDocumentLayoutQueries::boundingClientRect;
    using NullDocumentLayoutQueries::clientRects;

private:
    // The answer of the document's current layout; the empty value when it cannot be laid out.
    template<typename Question> static auto withLayout(Element& element, NOESCAPE const Question& question) -> decltype(question(std::declval<DocumentGeometry&>()))
    {
        Ref document = element.document();
        auto* geometry = DocumentGeometry::of(document.get());
        if (!geometry || !geometry->isOn())
            return { };
        auto use = DocumentGeometry::Use { *geometry };
        if (!geometry->update(document.get()))
            return { };
        return question(*geometry);
    }

    static int ask(Element& element, int margen_dom_element_geometry::* member)
    {
        return withLayout(element, [&](auto& geometry) { return geometry.geometryOf(element).*member; });
    }
};

// DOMLayerRegistry's question: who answers for this document?
DocumentLayoutQueries* laidOutDocumentQueries(Document& document)
{
    static NeverDestroyed<LaidOutDocumentQueries> queries;
    auto* geometry = DocumentGeometry::of(document);
    return geometry && geometry->isOn() ? &queries.get() : nullptr;
}

} // namespace

} // namespace WebCore

namespace margen::glue {

using namespace WebCore;

struct LayoutForCall::Use : DocumentGeometry::Use {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(Use);
    using DocumentGeometry::Use::Use;
};

LayoutForCall::LayoutForCall(Document& document, ASCIILiteral member, Source source)
{
    update(document, member, source);
}

LayoutForCall::LayoutForCall(Document& document, ASCIILiteral member, double x, double y)
{
    if (auto* environment = document.styleEnvironment()) {
        auto viewport = environment->layoutViewportRect().size();
        if (x < 0 || y < 0 || x > viewport.width() || y > viewport.height())
            return;
    }
    update(document, member, Source::RenderTree);
}

void LayoutForCall::update(Document& document, ASCIILiteral member, Source source)
{
    auto* geometry = DocumentGeometry::of(document);
    if (!geometry)
        return;
    if (!geometry->isOn()) {
        m_status = setLastError(MARGEN_NOT_SUPPORTED_ERR, makeString(member, " needs the Layout engine (the boxlayout crate): add MARGEN_ENGINE_STYLE and MARGEN_ENGINE_LAYOUT to the window's engines"_s));
        return;
    }
    m_use = makeUnique<Use>(*geometry);
    if (!geometry->update(document))
        m_status = setLastError(MARGEN_NOT_SUPPORTED_ERR, makeString(member, ": the Layout engine cannot lay this document out: "_s, geometry->failure()));
    else if (source == Source::RenderTree && !document.hasLivingRenderTree())
        m_status = needsRenderTree(document, member, "the layout engine of this program keeps no render tree"_s);
}

LayoutForCall::~LayoutForCall() = default;

margen_status needsRenderTree(const Document& document, ASCIILiteral member, ASCIILiteral reason)
{
    if (!DocumentGeometry::of(document))
        return MARGEN_OK;
    return setLastError(MARGEN_NOT_SUPPORTED_ERR, makeString(member, " is not supported yet: "_s, reason));
}

} // namespace margen::glue

using namespace WebCore;

extern "C" {

void margen_dom_register_layout_engine(const margen_dom_layout_engine* engine)
{
    ASSERT(isMainThread());
    if (registeredEngine())
        return;
    registeredEngine() = *engine;
    DOMLayerRegistry::registerLayoutQueries(laidOutDocumentQueries);
}

void margen_dom_layout_error_set(margen_dom_layout_error* error, const char* message, size_t length)
{
    error->message = String::fromUTF8(std::span { byteCast<char8_t>(message), length });
}

void margen_dom_client_rects_append(margen_dom_client_rects* list, float x, float y, float width, float height)
{
    list->rects.append(FloatRect { x, y, width, height });
}

void margen_dom_set_document_layout(Node* document, margen_dom_layout_mode mode)
{
    DocumentGeometry::ensure(downcast<Document>(*document)).setMode(mode);
}

int margen_dom_geometry(Node* node, margen_dom_element_geometry* out, char** detail, size_t* detailLength)
{
    *out = { };
    *detail = nullptr;
    *detailLength = 0;
    RefPtr element = dynamicDowncast<Element>(node);
    if (!element)
        return 1;
    Ref document = element->document();
    std::optional<DocumentGeometry::Use> use;
    if (auto* geometry = DocumentGeometry::of(document.get())) {
        if (!geometry->isOn())
            return 2;
        use.emplace(*geometry);
        if (!geometry->update(document.get())) {
            auto text = geometry->failure().utf8();
            *detailLength = text.length();
            *detail = static_cast<char*>(std::malloc(text.length() + 1));
            std::memcpy(*detail, text.data(), text.length() + 1);
            return 3;
        }
    }
    // Through Element's own members, as script reads them.
    auto bounds = element->boundingClientRect();
    *out = { bounds.x(), bounds.y(), bounds.width(), bounds.height(), nullptr, element->offsetLeft(), element->offsetTop(), element->offsetWidth(), element->offsetHeight(),
        element->clientLeft(), element->clientTop(), element->clientWidth(), element->clientHeight(), element->scrollLeft(), element->scrollTop(), element->scrollWidth(), element->scrollHeight() };
    if (RefPtr parent = element->offsetParent())
        out->offset_parent = parent.leakRef();
    return 0;
}

} // extern "C"
