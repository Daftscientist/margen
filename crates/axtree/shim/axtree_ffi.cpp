// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over the accessibility tree of a document (WebCore::AXDocumentTree), for the Rust API in src/tree.rs. Documents and
// nodes are the raw `WebCore::Node*` handles of domtree's C ABI. Every function runs on the process's engine thread
// (margen_wtf::engine).
#include "config.h"
#include "AXDocumentTree.h"
#include "AXObjectProperties.h"
#include "AXUtilities.h"
#include "AccessibilityObject.h"
#include "AccessibilityObjectInlines.h"
#include "Document.h"
#include <cstdlib>
#include <cstring>
#include <wtf/text/WTFString.h>

// A handle to an object. It keeps the object's memory, not its place in the tree: an object whose node is gone is detached.
struct TreeObjectHandle {
    Ref<WebCore::AccessibilityObject> object;
};

// The handles of margen/domtree.h and margen/axtree.h are these engine objects.
#define MARGEN_DOMTREE_HANDLE_TYPES
typedef WebCore::Node margen_dom_node;
#define MARGEN_AXTREE_HANDLE_TYPES
typedef WebCore::AXDocumentTree margen_ax_tree;
typedef TreeObjectHandle margen_ax_object;
#include <margen/axtree.h>

// Every C function defined here is declared in margen/axtree.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

static_assert(static_cast<uint32_t>(AXState::Enabled) == MARGEN_AX_STATE_ENABLED);
static_assert(static_cast<uint32_t>(AXState::Sensitive) == MARGEN_AX_STATE_SENSITIVE);
static_assert(static_cast<uint32_t>(AXState::Visible) == MARGEN_AX_STATE_VISIBLE);
static_assert(static_cast<uint32_t>(AXState::Showing) == MARGEN_AX_STATE_SHOWING);
static_assert(static_cast<uint32_t>(AXState::Active) == MARGEN_AX_STATE_ACTIVE);
static_assert(static_cast<uint32_t>(AXState::Focusable) == MARGEN_AX_STATE_FOCUSABLE);
static_assert(static_cast<uint32_t>(AXState::Focused) == MARGEN_AX_STATE_FOCUSED);
static_assert(static_cast<uint32_t>(AXState::Checkable) == MARGEN_AX_STATE_CHECKABLE);
static_assert(static_cast<uint32_t>(AXState::Editable) == MARGEN_AX_STATE_EDITABLE);
static_assert(static_cast<uint32_t>(AXState::ReadOnly) == MARGEN_AX_STATE_READ_ONLY);
static_assert(static_cast<uint32_t>(AXState::Checked) == MARGEN_AX_STATE_CHECKED);
static_assert(static_cast<uint32_t>(AXState::Pressed) == MARGEN_AX_STATE_PRESSED);
static_assert(static_cast<uint32_t>(AXState::Required) == MARGEN_AX_STATE_REQUIRED);
static_assert(static_cast<uint32_t>(AXState::MultiLine) == MARGEN_AX_STATE_MULTI_LINE);
static_assert(static_cast<uint32_t>(AXState::SingleLine) == MARGEN_AX_STATE_SINGLE_LINE);
static_assert(static_cast<uint32_t>(AXState::SelectableText) == MARGEN_AX_STATE_SELECTABLE_TEXT);
static_assert(static_cast<uint32_t>(AXState::Selectable) == MARGEN_AX_STATE_SELECTABLE);
static_assert(static_cast<uint32_t>(AXState::Multiselectable) == MARGEN_AX_STATE_MULTISELECTABLE);
static_assert(static_cast<uint32_t>(AXState::Selected) == MARGEN_AX_STATE_SELECTED);
static_assert(static_cast<uint32_t>(AXState::Expandable) == MARGEN_AX_STATE_EXPANDABLE);
static_assert(static_cast<uint32_t>(AXState::Expanded) == MARGEN_AX_STATE_EXPANDED);
static_assert(static_cast<uint32_t>(AXState::HasPopup) == MARGEN_AX_STATE_HAS_POPUP);
static_assert(static_cast<uint32_t>(AXState::Horizontal) == MARGEN_AX_STATE_HORIZONTAL);
static_assert(static_cast<uint32_t>(AXState::Vertical) == MARGEN_AX_STATE_VERTICAL);
static_assert(static_cast<uint32_t>(AXState::Indeterminate) == MARGEN_AX_STATE_INDETERMINATE);
static_assert(static_cast<uint32_t>(AXState::Modal) == MARGEN_AX_STATE_MODAL);
static_assert(static_cast<uint32_t>(AXState::Busy) == MARGEN_AX_STATE_BUSY);
static_assert(static_cast<uint32_t>(AXState::InvalidEntry) == MARGEN_AX_STATE_INVALID_ENTRY);
static_assert(static_cast<uint32_t>(AXState::SupportsAutocompletion) == MARGEN_AX_STATE_SUPPORTS_AUTOCOMPLETION);

namespace {

TreeObjectHandle* handleTo(RefPtr<AccessibilityObject>&& object)
{
    return object ? new TreeObjectHandle { object.releaseNonNull() } : nullptr;
}

// The object, or null when it is not in the tree now.
AccessibilityObject* attached(const TreeObjectHandle* handle)
{
    return AXDocumentTree::contains(handle->object) ? handle->object.ptr() : nullptr;
}

char* copyOut(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    *length = utf8.length();
    auto* out = static_cast<char*>(std::malloc(utf8.length() + 1));
    std::memcpy(out, utf8.data(), utf8.length());
    out[utf8.length()] = 0;
    return out;
}

} // namespace

margen_ax_tree* margen_ax_tree_build(margen_dom_node* node, int* status)
{
    RefPtr document = dynamicDowncast<Document>(node);
    if (!document) {
        *status = 1;
        return nullptr;
    }
    auto result = AXDocumentTree::Status::Ok;
    auto tree = AXDocumentTree::build(*document, result);
    switch (result) {
    case AXDocumentTree::Status::Ok:
        *status = 0;
        break;
    case AXDocumentTree::Status::NoRenderTree:
        *status = 2;
        break;
    case AXDocumentTree::Status::HasPage:
        *status = 3;
        break;
    case AXDocumentTree::Status::HasTree:
        *status = 4;
        break;
    }
    return tree.release();
}

void margen_ax_tree_update(margen_ax_tree* tree)
{
    tree->update();
}

void margen_ax_tree_free(margen_ax_tree* tree)
{
    delete tree;
}

margen_ax_object* margen_ax_tree_root(margen_ax_tree* tree)
{
    return handleTo(tree->root());
}

margen_ax_object* margen_ax_tree_object_of(margen_ax_tree* tree, margen_dom_node* node)
{
    return handleTo(tree->objectForNode(*node));
}

void margen_ax_object_free(margen_ax_object* object)
{
    delete object;
}

bool margen_ax_object_exists(margen_ax_object* object)
{
    return attached(object);
}

bool margen_ax_object_same(margen_ax_object* a, margen_ax_object* b)
{
    return a->object.ptr() == b->object.ptr();
}

char* margen_ax_object_text(margen_ax_object* handle, uint32_t which, size_t* outLength)
{
    String text;
    if (RefPtr object = attached(handle)) {
        switch (which) {
        case MARGEN_AX_TEXT_KIND:
            text = roleToString(object->role());
            break;
        case MARGEN_AX_TEXT_ROLE:
            text = object->computedRoleString();
            break;
        case MARGEN_AX_TEXT_NAME:
            text = accessibleName(*object);
            break;
        case MARGEN_AX_TEXT_DESCRIPTION:
            text = accessibleDescription(*object);
            break;
        case MARGEN_AX_TEXT_VALUE:
            text = object->stringValue();
            break;
        case MARGEN_AX_TEXT_TEXT:
            text = accessibleText(*object);
            break;
        }
    }
    return copyOut(text, outLength);
}

uint32_t margen_ax_object_states(margen_ax_object* handle)
{
    RefPtr object = attached(handle);
    return object ? accessibleStates(*object).toRaw() : 0;
}

uint32_t margen_ax_object_heading_level(margen_ax_object* handle)
{
    RefPtr object = attached(handle);
    return object && object->role() == AccessibilityRole::Heading ? object->headingLevel() : 0;
}

bool margen_ax_object_range(margen_ax_object* handle, float* current, float* minimum, float* maximum)
{
    RefPtr object = attached(handle);
    if (!object || !object->supportsRangeValue())
        return false;
    *current = object->valueForRange();
    *minimum = object->minValueForRange();
    *maximum = object->maxValueForRange();
    return true;
}

bool margen_ax_object_bounds(margen_ax_object* handle, float outRect[4])
{
    RefPtr object = attached(handle);
    auto bounds = object ? AXDocumentTree::bounds(*object) : std::nullopt;
    if (!bounds)
        return false;
    outRect[0] = bounds->x();
    outRect[1] = bounds->y();
    outRect[2] = bounds->width();
    outRect[3] = bounds->height();
    return true;
}

margen_dom_node* margen_ax_object_node(margen_ax_object* handle)
{
    RefPtr object = attached(handle);
    RefPtr node = object ? object->node() : nullptr;
    return node.leakRef();
}

margen_ax_object* margen_ax_object_parent(margen_ax_object* handle)
{
    RefPtr object = attached(handle);
    return object ? handleTo(AXDocumentTree::parent(*object)) : nullptr;
}

margen_ax_object** margen_ax_object_children(margen_ax_object* handle, size_t* outCount)
{
    *outCount = 0;
    RefPtr object = attached(handle);
    if (!object)
        return nullptr;
    auto children = AXDocumentTree::children(*object);
    if (children.isEmpty())
        return nullptr;
    auto** out = static_cast<margen_ax_object**>(std::malloc(children.size() * sizeof(margen_ax_object*)));
    for (auto& child : children)
        out[(*outCount)++] = new TreeObjectHandle { child };
    return out;
}

void margen_ax_object_array_free(margen_ax_object** objects)
{
    std::free(objects);
}

void margen_ax_string_free(char* string)
{
    std::free(string);
}
