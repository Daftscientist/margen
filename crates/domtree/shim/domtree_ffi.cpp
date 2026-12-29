// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's DOM tree (Document, nodes, attributes, mutation, selectors, serialisation) with no style, render, page-runtime or
// loader behind it: the upper layers are the null implementations the DOM layer registry holds before any composition root registers.
// Nodes cross the boundary as owning handles (one reference each); every handle is released with margen_dom_release.
// Every function runs on the process's engine thread (margen_wtf::engine), WebKit's main thread, after webnames has built the name tables
// there (the Rust side's domtree::DOM initializer).
#include "config.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ElementInlines.h"
#include "ExceptionOr.h"
#include "HTMLDocument.h"
#include "HTMLElement.h"
#include "HTMLNames.h"
#include "HTMLTextAreaElement.h"
#include "HTMLTextFormControlElement.h"
#include "Node.h"
#include "NodeList.h"
#include "NodeInlines.h"
#include "ContainerNode.h"
#include "ContainerNodeInlines.h"
#include "DOMException.h"
#include "Settings.h"
#include "ShadowRoot.h"
#include "ShadowRootInit.h"
#include "Text.h"
#include "markup.h"
#include <cstdint>
#include <cstring>
#include <wtf/MainThread.h>
#include <wtf/RefPtr.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>

// The web API's handles and their conversions (margen/dom.h, generated in webapi/), for margen_dom_node_web.
#include "glue/dom.h"

// A node handle of margen/domtree.h is the engine's Node.
namespace WebCore {
class Node;
}
#define MARGEN_DOMTREE_HANDLE_TYPES
typedef WebCore::Node margen_dom_node;
#include <margen/domtree.h>

// Every C function defined here is declared in margen/domtree.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

namespace {

String fromUTF8(const char* data, size_t length)
{
    return String::fromUTF8(std::span<const char8_t> { reinterpret_cast<const char8_t*>(data), length });
}

AtomString atom(const char* data, size_t length)
{
    return AtomString { fromUTF8(data, length) };
}

// Copies a string to a malloc'd UTF-8 buffer owned by the caller (margen_dom_free_string).
char* copyOut(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    auto size = utf8.length();
    auto* out = static_cast<char*>(std::malloc(size + 1));
    std::memcpy(out, utf8.data(), size);
    out[size] = 0;
    if (length)
        *length = size;
    return out;
}

Node* leak(Ref<Node>&& node) { return &node.leakRef(); }

// The number a failed operation reports across the C ABI: the legacy code of its DOMException (DOMException.code: 3 for
// HierarchyRequestError, 8 for NotFoundError, 12 for SyntaxError), or, for a failure with no legacy code (a newer DOMException name,
// TypeError, RangeError), noLegacyCodeBase plus WebKit's ExceptionCode value. Never 0, which means success.
constexpr int noLegacyCodeBase = 1000;

int errorCode(ExceptionCode exceptionCode)
{
    if (auto legacyCode = DOMException::description(exceptionCode).legacyCode)
        return legacyCode;
    return noLegacyCodeBase + static_cast<int>(exceptionCode);
}

// The error code of a failed ExceptionOr, 0 when it succeeded.
template<typename T> int code(const ExceptionOr<T>& result) { return result.hasException() ? errorCode(result.exception().code()) : 0; }

} // namespace

extern "C" {

// The C ABI number of a WebKit ExceptionCode (see errorCode above), for the crates built on the tree.
int margen_dom_error_code(uint8_t exceptionCode)
{
    return errorCode(static_cast<ExceptionCode>(exceptionCode));
}

// An HTML document (as document.implementation.createHTMLDocument makes one): element names are matched and serialised the HTML way,
// and a markup layer that registers (markdom) parses it with the HTML parser. It owns a Settings object that outlives it; both are
// released by margen_dom_release_document.
struct margen_dom_document {
    Ref<const Settings> settings;
    Ref<Document> document;
};

margen_dom_document* margen_dom_document_new(const char* url, size_t urlLength)
{
    Ref settings = Settings::create();
    Ref<Document> document = HTMLDocument::create(HTMLDocument::HostConstruction { }, nullptr, settings.get(), URL { fromUTF8(url, urlLength) });
    return new margen_dom_document { WTF::move(settings), WTF::move(document) };
}

// Another handle to the document a node belongs to; the document's own settings are the ones it was made with.
margen_dom_document* margen_dom_document_of(Node* node)
{
    Ref document = node->document();
    return new margen_dom_document { document->settings(), document.get() };
}

void margen_dom_release_document(margen_dom_document* document)
{
    delete document;
}

struct margen_dom_weak_document {
    WeakPtr<Document, WeakPtrImplWithEventTargetData> document;
};

margen_dom_weak_document* margen_dom_document_downgrade(margen_dom_document* document)
{
    return new margen_dom_weak_document { WeakPtr<Document, WeakPtrImplWithEventTargetData> { document->document.get() } };
}

bool margen_dom_weak_document_is_alive(const margen_dom_weak_document* document)
{
    return !!document->document;
}

void margen_dom_release_weak_document(margen_dom_weak_document* document)
{
    delete document;
}

Node* margen_dom_document_node(margen_dom_document* document)
{
    return &Ref<Node> { document->document.get() }.leakRef();
}

void margen_dom_release(Node* node)
{
    if (node)
        node->deref();
}

void margen_dom_free_string(char* string)
{
    std::free(string);
}

// Creation: null on an invalid name. An element of the HTML namespace with that (lower-cased) local name: the plain HTMLElement class, so the
// element classes with form, media and rendering behaviour (the HTML element factory) stay out of the link; the text control below is the one exception.
Node* margen_dom_create_element(margen_dom_document* document, const char* name, size_t length)
{
    auto valid = length > 0 && !(name[0] >= '0' && name[0] <= '9') && name[0] != '-' && name[0] != '.';
    for (size_t i = 0; valid && i < length; ++i) {
        char c = name[i];
        valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == ':' || c == '.';
    }
    if (!valid)
        return nullptr;
    QualifiedName qualifiedName { nullAtom(), AtomString { fromUTF8(name, length).convertToASCIILowercase() }, HTMLNames::xhtmlNamespaceURI };
    // Through the element factory, so that a <template>, <select> or <script> is the class WebCore's code casts it to;
    // a plain HTMLElement with one of those names makes that code read past the end of the object.
    return leak(document->document->createElement(qualifiedName, false));
}

Node* margen_dom_create_text(margen_dom_document* document, const char* data, size_t length)
{
    return leak(document->document->createTextNode(fromUTF8(data, length)));
}

// Mutation: 0 on success, the DOMException code otherwise.
int margen_dom_append_child(Node* parent, Node* child)
{
    auto* container = dynamicDowncast<ContainerNode>(*parent);
    return container ? code(container->appendChild(*child)) : -1;
}

int margen_dom_insert_before(Node* parent, Node* child, Node* reference)
{
    auto* container = dynamicDowncast<ContainerNode>(*parent);
    return container ? code(container->insertBefore(*child, RefPtr<Node> { reference })) : -1;
}

int margen_dom_remove_child(Node* parent, Node* child)
{
    auto* container = dynamicDowncast<ContainerNode>(*parent);
    return container ? code(container->removeChild(*child)) : -1;
}

int margen_dom_replace_child(Node* parent, Node* child, Node* old)
{
    auto* container = dynamicDowncast<ContainerNode>(*parent);
    return container ? code(container->replaceChild(*child, *old)) : -1;
}

int margen_dom_set_attribute(Node* node, const char* name, size_t nameLength, const char* value, size_t valueLength)
{
    auto* element = dynamicDowncast<Element>(*node);
    return element ? code(element->setAttribute(atom(name, nameLength), atom(value, valueLength))) : -1;
}

int margen_dom_remove_attribute(Node* node, const char* name, size_t nameLength)
{
    auto* element = dynamicDowncast<Element>(*node);
    if (!element)
        return -1;
    element->removeAttribute(atom(name, nameLength));
    return 0;
}

// Returns a malloc'd value, or null when the attribute is absent.
char* margen_dom_get_attribute(Node* node, const char* name, size_t nameLength, size_t* length)
{
    auto* element = dynamicDowncast<Element>(*node);
    if (!element || !element->hasAttribute(atom(name, nameLength)))
        return nullptr;
    return copyOut(element->getAttribute(atom(name, nameLength)).string(), length);
}

int margen_dom_set_text_content(Node* node, const char* data, size_t length)
{
    return code(node->setTextContent(fromUTF8(data, length)));
}

char* margen_dom_text_content(Node* node, size_t* length)
{
    return copyOut(node->textContent(), length);
}

Node* margen_dom_clone(Node* node, int deep)
{
    auto result = node->cloneNodeForBindings(!!deep);
    if (result.hasException())
        return nullptr;
    return leak(result.releaseReturnValue());
}

// Tree navigation: borrowed pointers are never handed out, every result is a new owning handle or null.
Node* margen_dom_parent(Node* node)
{
    return node->parentNode() ? leak(*node->parentNode()) : nullptr;
}

Node* margen_dom_first_child(Node* node)
{
    return node->firstChild() ? leak(*node->firstChild()) : nullptr;
}

Node* margen_dom_next_sibling(Node* node)
{
    return node->nextSibling() ? leak(*node->nextSibling()) : nullptr;
}

unsigned margen_dom_node_type(Node* node)
{
    return static_cast<unsigned>(node->nodeType());
}

char* margen_dom_node_name(Node* node, size_t* length)
{
    return copyOut(node->nodeName(), length);
}

// Selectors: the first match under the node, null when none (error: *error is set to the exception code).
Node* margen_dom_query_selector(Node* node, const char* selectors, size_t length, int* error)
{
    *error = 0;
    auto* container = dynamicDowncast<ContainerNode>(*node);
    if (!container) {
        *error = -1;
        return nullptr;
    }
    auto result = container->querySelector(fromUTF8(selectors, length));
    if (result.hasException()) {
        *error = errorCode(result.exception().code());
        return nullptr;
    }
    RefPtr<Element> element = result.releaseReturnValue();
    return element ? leak(element.releaseNonNull()) : nullptr;
}

unsigned margen_dom_query_selector_all_count(Node* node, const char* selectors, size_t length, int* error)
{
    *error = 0;
    auto* container = dynamicDowncast<ContainerNode>(*node);
    if (!container) {
        *error = -1;
        return 0;
    }
    auto result = container->querySelectorAll(fromUTF8(selectors, length));
    if (result.hasException()) {
        *error = errorCode(result.exception().code());
        return 0;
    }
    return result.returnValue()->length();
}

struct margen_dom_node_list {
    Ref<NodeList> nodes;
};

margen_dom_node_list* margen_dom_query_selector_all(Node* node, const char* selectors, size_t length, int* error)
{
    *error = 0;
    auto* container = dynamicDowncast<ContainerNode>(*node);
    if (!container) {
        *error = -1;
        return nullptr;
    }
    auto result = container->querySelectorAll(fromUTF8(selectors, length));
    if (result.hasException()) {
        *error = errorCode(result.exception().code());
        return nullptr;
    }
    return new margen_dom_node_list { result.releaseReturnValue() };
}

size_t margen_dom_node_list_length(const margen_dom_node_list* list)
{
    return list->nodes->length();
}

Node* margen_dom_node_list_item(const margen_dom_node_list* list, size_t index)
{
    RefPtr node = index < list->nodes->length() ? list->nodes->item(static_cast<unsigned>(index)) : nullptr;
    return node ? leak(node.releaseNonNull()) : nullptr;
}

void margen_dom_node_list_free(margen_dom_node_list* list)
{
    delete list;
}

int margen_dom_matches(Node* node, const char* selectors, size_t length, int* error)
{
    *error = 0;
    auto* element = dynamicDowncast<Element>(*node);
    if (!element) {
        *error = -1;
        return 0;
    }
    auto result = element->matches(fromUTF8(selectors, length));
    if (result.hasException()) {
        *error = errorCode(result.exception().code());
        return 0;
    }
    return result.returnValue() ? 1 : 0;
}

int margen_dom_attach_shadow(Node* node, bool open, Node** shadowRoot)
{
    *shadowRoot = nullptr;
    auto* element = dynamicDowncast<Element>(*node);
    if (!element)
        return -1;
    ShadowRootInit init;
    init.mode = open ? ShadowRootMode::Open : ShadowRootMode::Closed;
    auto result = element->attachShadow(init);
    if (result.hasException())
        return errorCode(result.exception().code());
    *shadowRoot = leak(Ref<Node> { result.releaseReturnValue() });
    return 0;
}

Node* margen_dom_shadow_root(Node* node)
{
    auto* element = dynamicDowncast<Element>(*node);
    RefPtr shadowRoot = element ? element->shadowRoot() : nullptr;
    if (!shadowRoot || shadowRoot->mode() == ShadowRootMode::UserAgent)
        return nullptr;
    return leak(Ref<Node> { shadowRoot.releaseNonNull() });
}

// Serialisation: the markup of the node's descendants (the node itself for a text node), as the HTML fragment serialisation algorithm.
char* margen_dom_serialize_children(Node* node, size_t* length)
{
    return copyOut(serializeFragment(*node, SerializedNodes::SubtreesOfChildren), length);
}

char* margen_dom_serialize_node(Node* node, size_t* length)
{
    return copyOut(serializeFragment(*node, SerializedNodes::SubtreeIncludingNode), length);
}

// The text-control path (inner text element, its shadow tree and value synchronisation) with no renderer: a <textarea>.
Node* margen_dom_create_textarea(margen_dom_document* document)
{
    return leak(HTMLTextAreaElement::create(document->document.get()));
}

void margen_dom_text_control_set_value(Node* node, const char* data, size_t length)
{
    if (auto* area = dynamicDowncast<HTMLTextAreaElement>(*node))
        area->setValue(fromUTF8(data, length));
}

// Sets the inner text directly (the assertion-enabled path of HTMLTextFormControlElement::setInnerTextValue).
void margen_dom_text_control_set_inner_text(Node* node, const char* data, size_t length)
{
    if (auto* control = dynamicDowncast<HTMLTextFormControlElement>(*node))
        control->setInnerTextValue(fromUTF8(data, length));
}

char* margen_dom_text_control_value(Node* node, size_t* length)
{
    if (auto* area = dynamicDowncast<HTMLTextAreaElement>(*node))
        return copyOut(area->value(), length);
    return nullptr;
}

struct margen_node* margen_dom_node_web(Node* node)
{
    return margen::glue::toHandle<margen_node>(*node);
}

} // extern "C"
