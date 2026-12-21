// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's style resolution on a DOM tree created by the domtree crate: the style layer registration, the
// environment (viewport, page zoom, device pixel ratio, colour scheme and media type) a document without a host is styled
// for, computed values by property name, and the CSSOM edits that change style (rules, declarations, disabled sheets).
// Nodes and documents are the raw `WebCore::Node*` handles of domtree's C ABI, and every function runs on the process's
// engine thread (margen_wtf::engine). No render tree, layout or page is behind it: values are computed values (what
// the cascade and the style builder produce), never used values that need a laid-out box.
#include "config.h"
#include "CSSPropertyNames.h"
#include "CSSPropertyParser.h"
#include "CSSSerializationContext.h"
#include "CSSValuePool.h"
#include "ComputedStyleSerializer.h"
#include "CSSRule.h"
#include "CSSStyleDeclaration.h"
#include "CSSStyleProperties.h"
#include "CSSStyleRule.h"
#include "CSSStyleSheet.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ExceptionOr.h"
#include "HTMLStyleElement.h"
#include "StyleComputedStyle.h"
#include "StyledElement.h"
#include "StyleDocumentScope.h"
#include "StyleStandaloneViewport.h"
#include "StyleThemeAdwaita.h"
#include <cstdlib>
#include <cstring>
#include <wtf/text/AtomString.h>
#include <wtf/text/WTFString.h>

using namespace WebCore;

// The C ABI number of a DOMException (its legacy code, or 1000 plus WebKit's own for a newer name): domtree's shim defines it.
extern "C" int margen_dom_error_code(uint8_t exceptionCode);

namespace {

String fromUTF8(const char* data, size_t length)
{
    return String::fromUTF8(std::span<const char8_t> { reinterpret_cast<const char8_t*>(data), length });
}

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

// The computed style of a connected element, resolved (with its ancestors) when missing or out of date, as
// Element::computedStyle() and getComputedStyle() resolve it for an element without a renderer.
const Style::ComputedStyle* resolvedStyle(Element& element)
{
    if (!element.isConnected())
        return nullptr;
    return DOMLayerRegistry::style().resolveComputedStyle(element, ResolveComputedStyleMode::Normal);
}

// The number a failed operation reports across the C ABI, as domtree's functions do (its DOMException legacy code, 12 for
// SyntaxError, 1 for IndexSizeError...), and the one for "this does not apply to that node".
constexpr int notApplicable = -1;

int errorCode(ExceptionCode exceptionCode)
{
    return margen_dom_error_code(static_cast<uint8_t>(exceptionCode));
}

template<typename T> int code(const ExceptionOr<T>& result) { return result.hasException() ? errorCode(result.exception().code()) : 0; }

// The style sheet of a `<style>` element.
CSSStyleSheet* sheetOf(void* ownerNode)
{
    RefPtr style = dynamicDowncast<HTMLStyleElement>(static_cast<Node*>(ownerNode));
    return style ? style->sheet() : nullptr;
}

// The declaration block a CSSOM edit reaches: the `style` of the owner's rule number `ruleIndex`, or, when `ruleIndex` is
// negative, the `style` attribute of the owner element (`element.style`). Null when there is no such block.
CSSStyleDeclaration* declarationOf(void* ownerNode, int ruleIndex)
{
    if (ruleIndex < 0) {
        RefPtr element = dynamicDowncast<StyledElement>(static_cast<Node*>(ownerNode));
        return element ? &element->cssomStyle() : nullptr;
    }
    RefPtr sheet = sheetOf(ownerNode);
    if (!sheet)
        return nullptr;
    RefPtr rule = dynamicDowncast<CSSStyleRule>(sheet->item(static_cast<unsigned>(ruleIndex)));
    return rule ? &rule->style() : nullptr;
}

} // namespace

extern "C" {

// Installs the style theme (Adwaita: system colours and the form control styles) and registers the style layer with the
// DOM layer registry, which the DOM asks for style sheets, style resolution and media queries; without it a document
// has no style. Called once, by the Rust side's STYLE_LAYER initializer on the engine thread, before any other function
// here. The integrated engine installs the same theme and registers the same layer (registerEngineDOMLayers()).
void margen_style_register_layer()
{
    initializeDefaultStyleTheme();
    registerStyleLayer();
}

// The environment a document without a host is styled for. The fields are plain numbers so that every language can fill
// them in (colourScheme: 0 light, 1 dark; mediaType: 0 screen, 1 print).
struct MargenStyleEnvironment {
    unsigned width;
    unsigned height;
    float pageZoomFactor;
    float deviceScaleFactor;
    int colorScheme;
    int mediaType;
};

// Gives a document without a host (every document the domtree crate creates) the viewport size, page zoom, device scale
// factor, colour scheme and media type in `environment`, replacing an earlier one: viewport-percentage units, the viewport
// and display media features, `color-scheme` and `light-dark()`, border snapping and `@media print` measure it, and styles
// computed so far are resolved again on their next read. Returns 1, or 0 when `documentNode` is not a document, the
// document has a host, or the environment is not valid (a zoom or scale factor that is not above zero).
int margen_style_set_environment(void* documentNode, const MargenStyleEnvironment* environment)
{
    RefPtr document = dynamicDowncast<Document>(static_cast<Node*>(documentNode));
    if (!document)
        return 0;
    if (!(environment->pageZoomFactor > 0) || !(environment->deviceScaleFactor > 0))
        return 0;
    Style::StandaloneViewport viewport;
    viewport.size = IntSize(clampTo<int>(environment->width), clampTo<int>(environment->height));
    viewport.pageZoomFactor = environment->pageZoomFactor;
    viewport.deviceScaleFactor = environment->deviceScaleFactor;
    viewport.colorScheme = environment->colorScheme ? Style::StandaloneColorScheme::Dark : Style::StandaloneColorScheme::Light;
    viewport.mediaType = environment->mediaType ? Style::StandaloneMediaType::Print : Style::StandaloneMediaType::Screen;
    return Style::setStandaloneViewport(*document, viewport);
}

// Reads the environment `margen_style_set_environment` gave the document. Returns 1, or 0 when `documentNode` is not a
// document, the document has a host, or it was never given an environment.
int margen_style_environment(void* documentNode, MargenStyleEnvironment* environment)
{
    RefPtr document = dynamicDowncast<Document>(static_cast<Node*>(documentNode));
    if (!document || document->hasHost())
        return 0;
    auto* standalone = Style::documentScope(*document).standaloneEnvironment();
    if (!standalone)
        return 0;
    auto& viewport = standalone->viewport();
    environment->width = viewport.size.width();
    environment->height = viewport.size.height();
    environment->pageZoomFactor = viewport.pageZoomFactor;
    environment->deviceScaleFactor = viewport.deviceScaleFactor;
    environment->colorScheme = viewport.colorScheme == Style::StandaloneColorScheme::Dark;
    environment->mediaType = viewport.mediaType == Style::StandaloneMediaType::Print;
    return 1;
}

// The computed value of a property of an element, serialized as getComputedStyle() serializes computed values: a
// longhand, a shorthand, or a custom property (`--name`). Returns a malloc'd UTF-8 string (free it with free()), or
// null when the node is not a connected element (status 1) or the property name is unknown (status 2).
char* margen_style_computed_value(void* node, const char* name, size_t nameLength, size_t* outLength, int* status)
{
    *status = 0;
    RefPtr element = dynamicDowncast<Element>(static_cast<Node*>(node));
    auto* style = element ? resolvedStyle(*element) : nullptr;
    if (!style) {
        *status = 1;
        return nullptr;
    }
    auto propertyName = fromUTF8(name, nameLength);
    CSS::SerializationContext context;
    if (propertyName.startsWith("--"_s))
        return copyOut(Style::ComputedStyleSerializer::customPropertyValueSerialization(*style, AtomString { propertyName }, context), outLength);
    auto property = cssPropertyID(propertyName);
    if (property == CSSPropertyInvalid) {
        *status = 2;
        return nullptr;
    }
    return copyOut(Style::ComputedStyleSerializer::propertyValueSerialization(*style, property, context, CSSValuePool::singleton()), outLength);
}

// MARK: CSSOM edits
//
// The edits the CSSOM offers that change style: inserting and deleting rules, changing a rule's or an element's
// declarations, and disabling a sheet. `ownerNode` is the `<style>` element that owns the sheet (or, for the declaration
// functions with a negative rule index, the element whose `style` is meant). Every function returns 0 on success, the code
// of the DOMException the CSSOM throws (12 SyntaxError, 1 IndexSizeError, 3 HierarchyRequestError...), or -1 when the node
// is not a `<style>` element or the rule is not a style rule.

// `CSSStyleSheet.cssRules.length`.
int margen_style_sheet_rule_count(void* ownerNode, unsigned* count)
{
    RefPtr sheet = sheetOf(ownerNode);
    if (!sheet)
        return notApplicable;
    *count = sheet->length();
    return 0;
}

// `CSSStyleSheet.insertRule(rule, index)`; `*inserted` is the index the rule took.
int margen_style_sheet_insert_rule(void* ownerNode, const char* rule, size_t ruleLength, unsigned index, unsigned* inserted)
{
    RefPtr sheet = sheetOf(ownerNode);
    if (!sheet)
        return notApplicable;
    auto result = sheet->insertRule(fromUTF8(rule, ruleLength), index);
    if (result.hasException())
        return errorCode(result.exception().code());
    *inserted = result.returnValue();
    return 0;
}

// `CSSStyleSheet.deleteRule(index)`.
int margen_style_sheet_delete_rule(void* ownerNode, unsigned index)
{
    RefPtr sheet = sheetOf(ownerNode);
    if (!sheet)
        return notApplicable;
    return code(sheet->deleteRule(index));
}

// `CSSStyleSheet.disabled`.
int margen_style_sheet_disabled(void* ownerNode, int* disabled)
{
    RefPtr sheet = sheetOf(ownerNode);
    if (!sheet)
        return notApplicable;
    *disabled = sheet->disabled();
    return 0;
}

int margen_style_sheet_set_disabled(void* ownerNode, int disabled)
{
    RefPtr sheet = sheetOf(ownerNode);
    if (!sheet)
        return notApplicable;
    sheet->setDisabled(disabled);
    return 0;
}

// `CSSStyleDeclaration.setProperty(name, value, priority)` on the declarations of rule `ruleIndex` of the owner's sheet, or
// on `element.style` when `ruleIndex` is negative. `priority` is "important" or empty.
int margen_style_declaration_set_property(void* ownerNode, int ruleIndex, const char* name, size_t nameLength, const char* value, size_t valueLength, const char* priority, size_t priorityLength)
{
    RefPtr declaration = declarationOf(ownerNode, ruleIndex);
    if (!declaration)
        return notApplicable;
    return code(declaration->setProperty(fromUTF8(name, nameLength), fromUTF8(value, valueLength), fromUTF8(priority, priorityLength)));
}

// `CSSStyleDeclaration.removeProperty(name)`.
int margen_style_declaration_remove_property(void* ownerNode, int ruleIndex, const char* name, size_t nameLength)
{
    RefPtr declaration = declarationOf(ownerNode, ruleIndex);
    if (!declaration)
        return notApplicable;
    return code(declaration->removeProperty(fromUTF8(name, nameLength)));
}

// `CSSStyleDeclaration.getPropertyValue(name)`: a malloc'd UTF-8 string (free it with free()), or null with `*status` set
// as above.
char* margen_style_declaration_property(void* ownerNode, int ruleIndex, const char* name, size_t nameLength, size_t* outLength, int* status)
{
    RefPtr declaration = declarationOf(ownerNode, ruleIndex);
    *status = declaration ? 0 : notApplicable;
    if (!declaration)
        return nullptr;
    return copyOut(declaration->getPropertyValue(fromUTF8(name, nameLength)), outLength);
}

} // extern "C"
