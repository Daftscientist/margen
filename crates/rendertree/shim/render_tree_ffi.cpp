// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over the render tree of a document (WebCore::StandaloneRenderTree), for the Rust API in src/tree.rs. Documents and
// nodes are the raw `WebCore::Node*` handles of domtree's C ABI. Every function runs on the process's engine thread
// (margen_wtf::engine), after the crate's render layer is registered.
#include "config.h"
#include "CSSPropertyNames.h"
#include "CSSPropertyParser.h"
#include "CSSSerializationContext.h"
#include "CSSValuePool.h"
#include "ComputedStyleSerializer.h"
#include "ContainerNodeInlines.h"
#include "DOMLayerRegistry.h"
#include "Document.h"
#include "PseudoElement.h"
#include "RenderDOMServices.h"
#include "RenderElementInlines.h"
#include "RenderObjectInlines.h"
#include "RenderText.h"
#include "RenderView.h"
#include "RenderViewOf.h"
#include "StandaloneFrameView.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "document_editing_services.h"
#include "standalone_render_tree.h"
#include <cstdlib>
#include <cstring>
#include <wtf/WeakPtr.h>
#include <wtf/text/WTFString.h>

// A handle to a renderer. It does not keep the renderer: renderers live and die with the tree.
struct TreeRendererHandle {
    WTF::SingleThreadWeakPtr<WebCore::RenderObject> renderer;
};

// The view of a document whose render tree another crate keeps.
struct AttachedFrameView {
    WTF::Ref<WebCore::Document> document;
    WTF::Ref<WebCore::StandaloneFrameView> view;
};

// The handles of margen/domtree.h and margen/rendertree.h are these engine objects.
#define MARGEN_DOMTREE_HANDLE_TYPES
typedef WebCore::Node margen_dom_node;
#define MARGEN_RENDER_TREE_HANDLE_TYPES
typedef WebCore::StandaloneRenderTree margen_render_tree;
typedef TreeRendererHandle margen_render_object;
typedef AttachedFrameView margen_render_frame_view;
#include <margen/rendertree.h>

// Every C function defined here is declared in margen/rendertree.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

namespace {

TreeRendererHandle* handleTo(RenderObject* renderer)
{
    return renderer ? new TreeRendererHandle { *renderer } : nullptr;
}

int statusCode(StandaloneRenderTree::Status status)
{
    switch (status) {
    case StandaloneRenderTree::Status::Ok:
        return 0;
    case StandaloneRenderTree::Status::NoViewport:
        return 2;
    case StandaloneRenderTree::Status::HasRenderTree:
        return 3;
    }
    RELEASE_ASSERT_NOT_REACHED();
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

// No default: the compiler reports a renderer type that has no kind.
uint32_t kindOf(RenderObject::Type type)
{
    switch (type) {
    case RenderObject::Type::BlockFlow:
        return MARGEN_RENDER_KIND_BLOCK_FLOW;
    case RenderObject::Type::Button:
        return MARGEN_RENDER_KIND_BUTTON;
    case RenderObject::Type::CombineText:
        return MARGEN_RENDER_KIND_COMBINE_TEXT;
    case RenderObject::Type::Counter:
        return MARGEN_RENDER_KIND_COUNTER;
    case RenderObject::Type::DeprecatedFlexibleBox:
        return MARGEN_RENDER_KIND_DEPRECATED_FLEXIBLE_BOX;
    case RenderObject::Type::DetailsMarker:
        return MARGEN_RENDER_KIND_DETAILS_MARKER;
    case RenderObject::Type::EmbeddedObject:
        return MARGEN_RENDER_KIND_EMBEDDED_OBJECT;
    case RenderObject::Type::FileUploadControl:
        return MARGEN_RENDER_KIND_FILE_UPLOAD_CONTROL;
    case RenderObject::Type::FlexibleBox:
        return MARGEN_RENDER_KIND_FLEXIBLE_BOX;
    case RenderObject::Type::Frame:
        return MARGEN_RENDER_KIND_FRAME;
    case RenderObject::Type::FrameSet:
        return MARGEN_RENDER_KIND_FRAME_SET;
    case RenderObject::Type::Grid:
        return MARGEN_RENDER_KIND_GRID;
    case RenderObject::Type::HTMLCanvas:
        return MARGEN_RENDER_KIND_CANVAS;
    case RenderObject::Type::IFrame:
        return MARGEN_RENDER_KIND_IFRAME;
    case RenderObject::Type::Image:
        return MARGEN_RENDER_KIND_IMAGE;
    case RenderObject::Type::Inline:
        return MARGEN_RENDER_KIND_INLINE;
    case RenderObject::Type::LineBreak:
        return MARGEN_RENDER_KIND_LINE_BREAK;
    case RenderObject::Type::ListBox:
        return MARGEN_RENDER_KIND_LIST_BOX;
    case RenderObject::Type::ListItem:
        return MARGEN_RENDER_KIND_LIST_ITEM;
    case RenderObject::Type::ListMarker:
        return MARGEN_RENDER_KIND_LIST_MARKER;
    case RenderObject::Type::MenuList:
        return MARGEN_RENDER_KIND_MENU_LIST;
    case RenderObject::Type::Meter:
        return MARGEN_RENDER_KIND_METER;
    case RenderObject::Type::MultiColumnFlow:
        return MARGEN_RENDER_KIND_MULTI_COLUMN_FLOW;
    case RenderObject::Type::MultiColumnSet:
        return MARGEN_RENDER_KIND_MULTI_COLUMN_SET;
    case RenderObject::Type::MultiColumnSpannerPlaceholder:
        return MARGEN_RENDER_KIND_MULTI_COLUMN_SPANNER_PLACEHOLDER;
    case RenderObject::Type::Progress:
        return MARGEN_RENDER_KIND_PROGRESS;
    case RenderObject::Type::Quote:
        return MARGEN_RENDER_KIND_QUOTE;
    case RenderObject::Type::Replica:
        return MARGEN_RENDER_KIND_REPLICA;
    case RenderObject::Type::ScrollbarPart:
        return MARGEN_RENDER_KIND_SCROLLBAR_PART;
    case RenderObject::Type::SearchField:
        return MARGEN_RENDER_KIND_SEARCH_FIELD;
    case RenderObject::Type::Slider:
        return MARGEN_RENDER_KIND_SLIDER;
    case RenderObject::Type::SliderContainer:
        return MARGEN_RENDER_KIND_SLIDER_CONTAINER;
    case RenderObject::Type::Table:
        return MARGEN_RENDER_KIND_TABLE;
    case RenderObject::Type::TableCaption:
        return MARGEN_RENDER_KIND_TABLE_CAPTION;
    case RenderObject::Type::TableCell:
        return MARGEN_RENDER_KIND_TABLE_CELL;
    case RenderObject::Type::TableCol:
        return MARGEN_RENDER_KIND_TABLE_COL;
    case RenderObject::Type::TableRow:
        return MARGEN_RENDER_KIND_TABLE_ROW;
    case RenderObject::Type::TableSection:
        return MARGEN_RENDER_KIND_TABLE_SECTION;
    case RenderObject::Type::Text:
        return MARGEN_RENDER_KIND_TEXT;
    case RenderObject::Type::TextControlInnerBlock:
        return MARGEN_RENDER_KIND_TEXT_CONTROL_INNER_BLOCK;
    case RenderObject::Type::TextControlInnerContainer:
        return MARGEN_RENDER_KIND_TEXT_CONTROL_INNER_CONTAINER;
    case RenderObject::Type::TextControlMultiLine:
        return MARGEN_RENDER_KIND_TEXT_CONTROL_MULTI_LINE;
    case RenderObject::Type::TextControlSingleLine:
        return MARGEN_RENDER_KIND_TEXT_CONTROL_SINGLE_LINE;
    case RenderObject::Type::TextFragment:
        return MARGEN_RENDER_KIND_TEXT_FRAGMENT;
    case RenderObject::Type::View:
        return MARGEN_RENDER_KIND_VIEW;
    case RenderObject::Type::ViewTransitionCapture:
        return MARGEN_RENDER_KIND_VIEW_TRANSITION_CAPTURE;
    case RenderObject::Type::SVGEllipse:
        return MARGEN_RENDER_KIND_SVG_ELLIPSE;
    case RenderObject::Type::SVGForeignObject:
        return MARGEN_RENDER_KIND_SVG_FOREIGN_OBJECT;
    case RenderObject::Type::SVGGradientStop:
        return MARGEN_RENDER_KIND_SVG_GRADIENT_STOP;
    case RenderObject::Type::SVGHiddenContainer:
        return MARGEN_RENDER_KIND_SVG_HIDDEN_CONTAINER;
    case RenderObject::Type::SVGImage:
        return MARGEN_RENDER_KIND_SVG_IMAGE;
    case RenderObject::Type::SVGInline:
        return MARGEN_RENDER_KIND_SVG_INLINE;
    case RenderObject::Type::SVGInlineText:
        return MARGEN_RENDER_KIND_SVG_INLINE_TEXT;
    case RenderObject::Type::SVGPath:
        return MARGEN_RENDER_KIND_SVG_PATH;
    case RenderObject::Type::SVGRect:
        return MARGEN_RENDER_KIND_SVG_RECT;
    case RenderObject::Type::SVGResourceClipper:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_CLIPPER;
    case RenderObject::Type::SVGResourceFilter:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_FILTER;
    case RenderObject::Type::SVGResourceFilterPrimitive:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_FILTER_PRIMITIVE;
    case RenderObject::Type::SVGResourceLinearGradient:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_LINEAR_GRADIENT;
    case RenderObject::Type::SVGResourceMarker:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_MARKER;
    case RenderObject::Type::SVGResourceMasker:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_MASKER;
    case RenderObject::Type::SVGResourcePattern:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_PATTERN;
    case RenderObject::Type::SVGResourceRadialGradient:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_RADIAL_GRADIENT;
    case RenderObject::Type::SVGRoot:
        return MARGEN_RENDER_KIND_SVG_ROOT;
    case RenderObject::Type::SVGTSpan:
        return MARGEN_RENDER_KIND_SVG_TSPAN;
    case RenderObject::Type::SVGText:
        return MARGEN_RENDER_KIND_SVG_TEXT;
    case RenderObject::Type::SVGTextPath:
        return MARGEN_RENDER_KIND_SVG_TEXT_PATH;
    case RenderObject::Type::SVGTransformableContainer:
        return MARGEN_RENDER_KIND_SVG_TRANSFORMABLE_CONTAINER;
    case RenderObject::Type::SVGViewportContainer:
        return MARGEN_RENDER_KIND_SVG_VIEWPORT_CONTAINER;
    case RenderObject::Type::LegacySVGEllipse:
        return MARGEN_RENDER_KIND_SVG_ELLIPSE;
    case RenderObject::Type::LegacySVGForeignObject:
        return MARGEN_RENDER_KIND_SVG_FOREIGN_OBJECT;
    case RenderObject::Type::LegacySVGHiddenContainer:
        return MARGEN_RENDER_KIND_SVG_HIDDEN_CONTAINER;
    case RenderObject::Type::LegacySVGImage:
        return MARGEN_RENDER_KIND_SVG_IMAGE;
    case RenderObject::Type::LegacySVGPath:
        return MARGEN_RENDER_KIND_SVG_PATH;
    case RenderObject::Type::LegacySVGRect:
        return MARGEN_RENDER_KIND_SVG_RECT;
    case RenderObject::Type::LegacySVGResourceClipper:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_CLIPPER;
    case RenderObject::Type::LegacySVGResourceFilter:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_FILTER;
    case RenderObject::Type::LegacySVGResourceFilterPrimitive:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_FILTER_PRIMITIVE;
    case RenderObject::Type::LegacySVGResourceLinearGradient:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_LINEAR_GRADIENT;
    case RenderObject::Type::LegacySVGResourceMarker:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_MARKER;
    case RenderObject::Type::LegacySVGResourceMasker:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_MASKER;
    case RenderObject::Type::LegacySVGResourcePattern:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_PATTERN;
    case RenderObject::Type::LegacySVGResourceRadialGradient:
        return MARGEN_RENDER_KIND_SVG_RESOURCE_RADIAL_GRADIENT;
    case RenderObject::Type::LegacySVGRoot:
        return MARGEN_RENDER_KIND_SVG_ROOT;
    case RenderObject::Type::LegacySVGTransformableContainer:
        return MARGEN_RENDER_KIND_SVG_TRANSFORMABLE_CONTAINER;
    case RenderObject::Type::LegacySVGViewportContainer:
        return MARGEN_RENDER_KIND_SVG_VIEWPORT_CONTAINER;
    case RenderObject::Type::Media:
    case RenderObject::Type::VTTCue:
    case RenderObject::Type::Video:
        break; // No element makes one: ENABLE(VIDEO) is off.
    }
    RELEASE_ASSERT_NOT_REACHED();
}

} // namespace

extern "C" {

void margen_render_tree_register_layer()
{
    registerRenderLayer();
    RenderDOMServices::setEditingLayout(editingServicesByDocument());
}

margen_render_tree* margen_render_tree_build(Node* documentNode, int* status)
{
    RefPtr document = dynamicDowncast<Document>(documentNode);
    if (!document) {
        *status = 1;
        return nullptr;
    }
    auto buildStatus = StandaloneRenderTree::Status::Ok;
    auto tree = StandaloneRenderTree::build(*document, buildStatus);
    *status = statusCode(buildStatus);
    return tree.release();
}

void margen_render_tree_update(StandaloneRenderTree* tree)
{
    tree->update();
}

void margen_render_tree_free(StandaloneRenderTree* tree)
{
    delete tree;
}

TreeRendererHandle* margen_render_tree_root(StandaloneRenderTree* tree)
{
    return handleTo(&tree->view());
}

TreeRendererHandle* margen_render_tree_renderer_of(StandaloneRenderTree* tree, Node* node)
{
    if (renderViewOf(node->document()) != &tree->view())
        return nullptr;
    return handleTo(node->renderer());
}

AttachedFrameView* margen_render_frame_view_attach(Node* documentNode, int* status)
{
    RefPtr document = dynamicDowncast<Document>(documentNode);
    if (!document) {
        *status = 1;
        return nullptr;
    }
    auto treeStatus = StandaloneRenderTree::statusFor(*document);
    *status = statusCode(treeStatus);
    if (treeStatus != StandaloneRenderTree::Status::Ok)
        return nullptr;
    auto* attached = new AttachedFrameView { *document, StandaloneFrameView::create(*document) };
    document->setHostlessFrameView(attached->view.ptr());
    return attached;
}

void margen_render_frame_view_update_size(AttachedFrameView* attached)
{
    attached->view->updateViewportSize();
}

void margen_render_frame_view_detach(AttachedFrameView* attached)
{
    RELEASE_ASSERT(!renderViewOf(attached->document.get()));
    attached->document->setHostlessFrameView(nullptr);
    delete attached;
}

TreeRendererHandle* margen_render_object_of(Node* node)
{
    return handleTo(node->renderer());
}

void margen_render_object_free(TreeRendererHandle* object)
{
    delete object;
}

bool margen_render_object_exists(TreeRendererHandle* object)
{
    return !!object->renderer;
}

bool margen_render_object_same(TreeRendererHandle* a, TreeRendererHandle* b)
{
    return a->renderer && a->renderer.get() == b->renderer.get();
}

uint32_t margen_render_object_kind(TreeRendererHandle* object)
{
    return object->renderer ? kindOf(object->renderer->type()) : 0;
}

Node* margen_render_object_node(TreeRendererHandle* object)
{
    RefPtr node = object->renderer ? object->renderer->node() : nullptr;
    if (auto* pseudoElement = dynamicDowncast<PseudoElement>(node.get()))
        node = pseudoElement->hostElement();
    return node.leakRef();
}

const char* margen_render_object_pseudo_element(TreeRendererHandle* object)
{
    auto* renderer = dynamicDowncast<RenderElement>(object->renderer.get());
    if (!renderer)
        return nullptr;
    auto identifier = renderer->style().pseudoElementIdentifier();
    if (!identifier)
        return nullptr;
    switch (identifier->type) {
    case PseudoElementType::Before:
        return "::before";
    case PseudoElementType::After:
        return "::after";
    case PseudoElementType::Marker:
        return "::marker";
    case PseudoElementType::FirstLetter:
        return "::first-letter";
    case PseudoElementType::Backdrop:
        return "::backdrop";
    default:
        return nullptr;
    }
}

bool margen_render_object_is_anonymous(TreeRendererHandle* object)
{
    return object->renderer && object->renderer->isAnonymous() && !margen_render_object_pseudo_element(object);
}

bool margen_render_object_is_inline(TreeRendererHandle* object)
{
    return object->renderer && object->renderer->isInline();
}

TreeRendererHandle* margen_render_object_parent(TreeRendererHandle* object)
{
    return object->renderer ? handleTo(object->renderer->parent()) : nullptr;
}

TreeRendererHandle* margen_render_object_first_child(TreeRendererHandle* object)
{
    auto* renderer = dynamicDowncast<RenderElement>(object->renderer.get());
    return renderer ? handleTo(renderer->firstChild()) : nullptr;
}

TreeRendererHandle* margen_render_object_next_sibling(TreeRendererHandle* object)
{
    return object->renderer ? handleTo(object->renderer->nextSibling()) : nullptr;
}

char* margen_render_object_text(TreeRendererHandle* object, size_t* outLength)
{
    auto* text = dynamicDowncast<RenderText>(object->renderer.get());
    return text ? copyOut(text->text(), outLength) : nullptr;
}

char* margen_render_object_style_value(TreeRendererHandle* object, const char* name, size_t nameLength, bool firstLine, size_t* outLength, int* status)
{
    *status = 0;
    if (!object->renderer) {
        *status = 1;
        return nullptr;
    }
    CheckedRef<const Style::ComputedStyle> style = object->renderer->style();
    if (firstLine)
        style = object->renderer->firstLineStyle();
    auto propertyName = String::fromUTF8(std::span { reinterpret_cast<const char8_t*>(name), nameLength });
    CSS::SerializationContext context;
    if (propertyName.startsWith("--"_s))
        return copyOut(Style::ComputedStyleSerializer::customPropertyValueSerialization(style.get(), AtomString { propertyName }, context), outLength);
    auto property = cssPropertyID(propertyName);
    if (property == CSSPropertyInvalid) {
        *status = 2;
        return nullptr;
    }
    return copyOut(Style::ComputedStyleSerializer::propertyValueSerialization(style.get(), property, context, CSSValuePool::singleton()), outLength);
}

// The strings returned here are allocated here, so they are freed here.
void margen_render_string_free(char* string)
{
    std::free(string);
}

} // extern "C"
