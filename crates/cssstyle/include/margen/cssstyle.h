/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/cssstyle.h: the C functions of the cssstyle crate.
 *
 * WebKit's style system over the DOM tree (shim/cssstyle_ffi.cpp): the style layer, the environment (viewport, page
 * zoom, device pixel ratio, colour scheme, media type, contrast, motion, pointers), computed values as getComputedStyle() serializes them, and the
 * CSS object model (style sheets, rules, declarations, getComputedStyle(), matchMedia(), the CSS namespace). Nodes are
 * domtree's handles (margen/domtree.h).
 *
 * Strings come back as UTF-8 allocated by this crate; free them with margen_cssstyle_string_free(). Every
 * function runs on the engine thread, after margen_cssstyle_register_layer().
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_CSSSTYLE_H
#define MARGEN_CSSSTYLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <margen/domtree.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Installs the style theme (Adwaita: system colours and the form control styles) and registers the style layer with the
 * DOM layer registry, which the DOM asks for style sheets, style resolution and media queries; without it a document
 * has no style. Called once, by the Rust side's STYLE_LAYER initializer on the engine thread, before any other function
 * here. The integrated engine installs the same theme and registers the same layer (registerEngineDOMLayers()).
 */
void margen_cssstyle_register_layer(void);

/* The environment a document without a host is styled for. The fields are plain numbers so that every language can fill
 * them in (color_scheme: 0 light, 1 dark; media_type: 0 screen, 1 print). From `contrast` on, 0 is what an ordinary
 * screen with no pointer answers, so a program that sets only the fields before it gets that.
 *
 * contrast: 0 no preference, 1 more, 2 less (`prefers-contrast`)
 * reduced_motion, forced_colors: 0 no, 1 yes (`prefers-reduced-motion`, `forced-colors`)
 * primary_pointer, second_pointer: 0 none, 1 coarse (a finger), 2 fine (a mouse), plus MARGEN_CSSSTYLE_POINTER_HOVERS
 *   when the device can rest over an element without pressing it. `pointer` and `hover` ask the primary one, `any-pointer`
 *   and `any-hover` both. */
#define MARGEN_CSSSTYLE_POINTER_NONE 0
#define MARGEN_CSSSTYLE_POINTER_COARSE 1
#define MARGEN_CSSSTYLE_POINTER_FINE 2
#define MARGEN_CSSSTYLE_POINTER_HOVERS 4
typedef struct margen_cssstyle_environment_values {
    unsigned width;
    unsigned height;
    float page_zoom_factor;
    float device_scale_factor;
    int color_scheme;
    int media_type;
    int contrast;
    int reduced_motion;
    int forced_colors;
    int primary_pointer;
    int second_pointer;
} margen_cssstyle_environment_values;

/*
 * Gives a document without a host (every document the domtree crate creates) the viewport size, page zoom, device scale
 * factor, colour scheme, media type and user preferences in `environment`, replacing an earlier one: viewport-percentage units, the viewport
 * and display media features, `color-scheme` and `light-dark()`, border snapping and `@media print` measure it, and styles
 * computed so far are resolved again on their next read. Returns 1, or 0 when `document_node` is not a document, the
 * document has a host, or the environment is not valid (a zoom or scale factor that is not above zero).
 */
int margen_cssstyle_set_environment(margen_dom_node* document_node, const margen_cssstyle_environment_values* environment);

/*
 * Reads the environment margen_cssstyle_set_environment() gave the document. Returns 1, or 0 when `document_node` is not a
 * document, the document has a host, or it was never given an environment.
 */
int margen_cssstyle_environment(margen_dom_node* document_node, margen_cssstyle_environment_values* environment);

/*
 * The computed value of a property of an element, serialized as getComputedStyle() serializes computed values: a
 * longhand, a shorthand, or a custom property (`--name`). Returns a UTF-8 string (free it with margen_cssstyle_string_free()), or
 * null when the node is not a connected element (status 1) or the property name is unknown (status 2).
 */
char* margen_cssstyle_computed_value(margen_dom_node* node, const char* name, size_t name_length, size_t* out_length, int* status);

/* ==== The CSSOM =============================================================================================== */

/*
 * WebKit's CSS object model, live on the document: style sheets (a `<style>` element's, `document.styleSheets`, sheets
 * built with `new CSSStyleSheet()` and adopted), their rules, declaration blocks (a rule's `style`, `element.style`,
 * `getComputedStyle()`), `matchMedia()` with its change events, and the `CSS` namespace (`supports`, `escape`,
 * `registerProperty`). Every edit is seen by the next computed style read.
 *
 * Objects cross as owning handles (one reference each), released with their `_release` function and shared with their
 * `_retain` function. A function that fails returns the code of the DOMException the web throws (margen_dom_error_code():
 * 12 SyntaxError, 1 IndexSizeError, 7 NoModificationAllowedError, 1000 plus WebKit's number for newer names such as
 * NotAllowedError), or MARGEN_CSSSTYLE_NOT_APPLICABLE when the object is not of the kind the function needs (a node that is
 * not a document, a rule that has no declarations). Strings are UTF-8, freed with margen_cssstyle_string_free(); a function
 * that returns a string returns null for the web's `null`.
 */
#ifndef MARGEN_CSSSTYLE_HANDLE_TYPES
/* CSSStyleSheet. */
typedef struct margen_cssstyle_sheet margen_cssstyle_sheet;
/* CSSRule and its kinds. */
typedef struct margen_cssstyle_rule margen_cssstyle_rule;
/* CSSStyleDeclaration: a rule's or an element's declarations, or a computed style. */
typedef struct margen_cssstyle_declaration margen_cssstyle_declaration;
/* MediaQueryList. */
typedef struct margen_cssstyle_media_query_list margen_cssstyle_media_query_list;
/* A change listener added to a MediaQueryList. */
typedef struct margen_cssstyle_listener margen_cssstyle_listener;
#endif

#define MARGEN_CSSSTYLE_NOT_APPLICABLE (-1)

/* ---- Style sheets ---- */

/* The sheet of a `<style>` element (HTMLStyleElement.sheet), or null when the node is not one or has no sheet. */
margen_cssstyle_sheet* margen_cssstyle_sheet_of(margen_dom_node* style_element);

/* `document.styleSheets` (or a shadow root's `styleSheets`): the number of sheets, 0 for any other node. */
unsigned margen_cssstyle_sheet_list_length(margen_dom_node* document_or_shadow_root);

/* `document.styleSheets[index]`, or null past the end. Only CSS style sheets are listed. */
margen_cssstyle_sheet* margen_cssstyle_sheet_list_item(margen_dom_node* document_or_shadow_root, unsigned index);

/*
 * `new CSSStyleSheet(options)` for `document`: an empty sheet with no owner node, which a document or shadow root can
 * adopt. `base_url` (when `has_base_url`) is resolved against the document's base URL; `media` is the media list's text.
 * Returns 0 and the sheet in `*sheet`, or the error (NotAllowedError for a base URL that is not valid).
 */
int margen_cssstyle_sheet_new(margen_dom_node* document, bool has_base_url, const char* base_url, size_t base_url_length, const char* media, size_t media_length, bool disabled, margen_cssstyle_sheet** sheet);

margen_cssstyle_sheet* margen_cssstyle_sheet_retain(margen_cssstyle_sheet* sheet);
void margen_cssstyle_sheet_release(margen_cssstyle_sheet* sheet);

/* `CSSStyleSheet.replaceSync(text)`: the rules of `text` replace the sheet's (only for a constructed sheet: NotAllowedError otherwise). */
int margen_cssstyle_sheet_replace_sync(margen_cssstyle_sheet* sheet, const char* text, size_t text_length);

/* `cssRules.length`. */
unsigned margen_cssstyle_sheet_rule_count(margen_cssstyle_sheet* sheet);

/* `cssRules[index]`, or null past the end. */
margen_cssstyle_rule* margen_cssstyle_sheet_rule(margen_cssstyle_sheet* sheet, unsigned index);

/* `insertRule(rule, index)`; `*inserted` is the index the rule took. */
int margen_cssstyle_sheet_insert_rule(margen_cssstyle_sheet* sheet, const char* rule, size_t rule_length, unsigned index, unsigned* inserted);

/* `deleteRule(index)`. */
int margen_cssstyle_sheet_delete_rule(margen_cssstyle_sheet* sheet, unsigned index);

/* `disabled`, and setting it. A disabled sheet takes no part in the cascade. */
bool margen_cssstyle_sheet_disabled(margen_cssstyle_sheet* sheet);
void margen_cssstyle_sheet_set_disabled(margen_cssstyle_sheet* sheet, bool disabled);

/* `media.mediaText`, and setting it. */
char* margen_cssstyle_sheet_media_text(margen_cssstyle_sheet* sheet, size_t* length);
void margen_cssstyle_sheet_set_media_text(margen_cssstyle_sheet* sheet, const char* media, size_t media_length);

/* `title` and `href` (null when the sheet has none). */
char* margen_cssstyle_sheet_title(margen_cssstyle_sheet* sheet, size_t* length);
char* margen_cssstyle_sheet_href(margen_cssstyle_sheet* sheet, size_t* length);

/* `ownerNode`: the `<style>` or `<link>` element (an owning node handle), or null for a constructed sheet. */
margen_dom_node* margen_cssstyle_sheet_owner_node(margen_cssstyle_sheet* sheet);

/* ---- Adopted style sheets ---- */

/* `adoptedStyleSheets.length` of a document or shadow root, 0 for any other node. */
unsigned margen_cssstyle_adopted_sheet_count(margen_dom_node* document_or_shadow_root);

/* `adoptedStyleSheets[index]`, or null past the end. */
margen_cssstyle_sheet* margen_cssstyle_adopted_sheet(margen_dom_node* document_or_shadow_root, unsigned index);

/*
 * Sets `adoptedStyleSheets` to the `count` sheets in `sheets`, in order: they follow the document's own sheets in the
 * cascade. Fails with NotAllowedError for a sheet that was not constructed or was constructed for another document.
 */
int margen_cssstyle_set_adopted_sheets(margen_dom_node* document_or_shadow_root, margen_cssstyle_sheet* const* sheets, size_t count);

/* ---- Rules ---- */

margen_cssstyle_rule* margen_cssstyle_rule_retain(margen_cssstyle_rule* rule);
void margen_cssstyle_rule_release(margen_cssstyle_rule* rule);

/*
 * The kind of rule: WebKit's StyleRuleType numbers, which match `CSSRule.type` for the kinds that have one (1 style,
 * 3 @import, 4 @media, 5 @font-face, 6 @page, 7 @keyframes, 8 a keyframe, 10 @namespace, 11 @counter-style,
 * 12 @supports, 14 @font-feature-values) and continue for the newer kinds: 15 @view-transition, 16 an @layer block,
 * 17 an @layer statement, 18 @container, 19 @font-palette-values, 20 a @font-feature-values block, 21 @property,
 * 23 @scope, 24 @starting-style, 25 nested declarations, 26 @position-try,
 * 27 @function, 28 @function declarations.
 */
unsigned margen_cssstyle_rule_kind(margen_cssstyle_rule* rule);

/* `cssText`. */
char* margen_cssstyle_rule_css_text(margen_cssstyle_rule* rule, size_t* length);

/* The sheet the rule is in (`parentStyleSheet`), or null once it was removed. */
margen_cssstyle_sheet* margen_cssstyle_rule_parent_sheet(margen_cssstyle_rule* rule);

/* `selectorText` of a style or @page rule, null for other kinds; and setting it (an invalid selector is ignored). */
char* margen_cssstyle_rule_selector_text(margen_cssstyle_rule* rule, size_t* length);
int margen_cssstyle_rule_set_selector_text(margen_cssstyle_rule* rule, const char* selector, size_t selector_length);

/* `style`: the declarations of a style, @font-face, @page or keyframe rule or of nested declarations; null for other kinds. */
margen_cssstyle_declaration* margen_cssstyle_rule_style(margen_cssstyle_rule* rule);

/* `cssRules.length` of a rule that holds rules (@media, @supports, @container, @layer, @scope, @starting-style, a style
 * rule with nested rules, @keyframes); MARGEN_CSSSTYLE_NOT_APPLICABLE for other kinds. */
int margen_cssstyle_rule_child_count(margen_cssstyle_rule* rule, unsigned* count);

/* `cssRules[index]` of such a rule, or null. */
margen_cssstyle_rule* margen_cssstyle_rule_child(margen_cssstyle_rule* rule, unsigned index);

/* `insertRule(rule, index)` and `deleteRule(index)` of a grouping rule (not of @keyframes, whose rules are keyed). */
int margen_cssstyle_rule_insert_rule(margen_cssstyle_rule* rule, const char* text, size_t text_length, unsigned index, unsigned* inserted);
int margen_cssstyle_rule_delete_rule(margen_cssstyle_rule* rule, unsigned index);

/* `conditionText` of @media, @supports and @container rules; null for other kinds. */
char* margen_cssstyle_rule_condition_text(margen_cssstyle_rule* rule, size_t* length);

/*
 * The name of a named rule, null for other kinds: an @layer block's `name` (empty for an anonymous layer), an @layer
 * statement's `nameList` joined with ", ", @property's, @keyframes', @counter-style's and @font-palette-values' `name`,
 * @container's `containerName`, a keyframe's `keyText`.
 */
char* margen_cssstyle_rule_name(margen_cssstyle_rule* rule, size_t* length);

/* The descriptors of an @property rule: `syntax`, `inherits` and `initialValue` (null when it has none). For other kinds
 * the strings are null and margen_cssstyle_property_rule_inherits() returns MARGEN_CSSSTYLE_NOT_APPLICABLE. */
char* margen_cssstyle_property_rule_syntax(margen_cssstyle_rule* rule, size_t* length);
int margen_cssstyle_property_rule_inherits(margen_cssstyle_rule* rule, bool* inherits);
char* margen_cssstyle_property_rule_initial_value(margen_cssstyle_rule* rule, size_t* length);

/* ---- Declarations ---- */

/* `element.style`: the declarations of the element's `style` attribute, or null for a node that has none. */
margen_cssstyle_declaration* margen_cssstyle_inline_style(margen_dom_node* element);

/*
 * `getComputedStyle(element, pseudo_element)`: the element's computed style as a read-only, live declaration block.
 * `pseudo_element` is empty or a pseudo-element (`::before`, `::after`, `::marker`, `::first-line`, `::placeholder`...);
 * an unknown one gives an empty block, as on the web. Null for a node that is not an element.
 */
margen_cssstyle_declaration* margen_cssstyle_computed_style(margen_dom_node* element, const char* pseudo_element, size_t pseudo_element_length);

/*
 * Every function below takes null as a block with no declarations, as margen_cssstyle_inline_style() gives for a node
 * that is not an element: it reads as empty, and changing it gives MARGEN_CSSSTYLE_NOT_APPLICABLE.
 */
margen_cssstyle_declaration* margen_cssstyle_declaration_retain(margen_cssstyle_declaration* declaration);
void margen_cssstyle_declaration_release(margen_cssstyle_declaration* declaration);

/* `cssText`, and setting it (NoModificationAllowedError on a computed style). */
char* margen_cssstyle_declaration_css_text(margen_cssstyle_declaration* declaration, size_t* length);
int margen_cssstyle_declaration_set_css_text(margen_cssstyle_declaration* declaration, const char* text, size_t text_length);

/* `length` and `item(index)` (null past the end): the longhands set in the block, or every property of a computed style. */
unsigned margen_cssstyle_declaration_length(margen_cssstyle_declaration* declaration);
char* margen_cssstyle_declaration_item(margen_cssstyle_declaration* declaration, unsigned index, size_t* length);

/* `getPropertyValue(name)` and `getPropertyPriority(name)`: empty when the block has no such declaration. */
char* margen_cssstyle_declaration_property_value(margen_cssstyle_declaration* declaration, const char* name, size_t name_length, size_t* length);
char* margen_cssstyle_declaration_property_priority(margen_cssstyle_declaration* declaration, const char* name, size_t name_length, size_t* length);

/*
 * `setProperty(name, value, priority)`; `priority` is "important" or empty. A value that does not parse is ignored, as on
 * the web. NoModificationAllowedError on a computed style.
 */
int margen_cssstyle_declaration_set_property(margen_cssstyle_declaration* declaration, const char* name, size_t name_length, const char* value, size_t value_length, const char* priority, size_t priority_length);

/* `removeProperty(name)`; `*removed` (when not null) receives the value it had, freed with margen_cssstyle_string_free(). */
int margen_cssstyle_declaration_remove_property(margen_cssstyle_declaration* declaration, const char* name, size_t name_length, char** removed, size_t* removed_length);

/* ---- Typed computed values ---- */

/* What a typed computed value is (`computedStyleMap().get(name)`). */
#define MARGEN_CSSSTYLE_TYPED_KEYWORD 1     /* CSSKeywordValue: `text` is the keyword. */
#define MARGEN_CSSSTYLE_TYPED_UNIT 2        /* CSSUnitValue: `number` in `unit` ("px", "number", "percent", "deg"...). */
#define MARGEN_CSSSTYLE_TYPED_OTHER 3       /* A CSSStyleValue with no type of its own (a colour, a list...). */
#define MARGEN_CSSSTYLE_TYPED_UNPARSED 4    /* CSSUnparsedValue: the tokens of a custom property without a syntax. */
#define MARGEN_CSSSTYLE_TYPED_IMAGE 5       /* CSSImageValue. */
/* The CSSMathValues. Their parts are UNIT or math values. */
#define MARGEN_CSSSTYLE_TYPED_SUM 10
#define MARGEN_CSSSTYLE_TYPED_PRODUCT 11
#define MARGEN_CSSSTYLE_TYPED_NEGATE 12     /* One part. */
#define MARGEN_CSSSTYLE_TYPED_INVERT 13     /* One part. */
#define MARGEN_CSSSTYLE_TYPED_MIN 14
#define MARGEN_CSSSTYLE_TYPED_MAX 15
#define MARGEN_CSSSTYLE_TYPED_CLAMP 16      /* Three parts: lower, value, upper. */
/* CSSTransformValue: its parts are the components below, whose parts are UNIT or math values. */
#define MARGEN_CSSSTYLE_TYPED_TRANSFORM 20
#define MARGEN_CSSSTYLE_TYPED_TRANSLATE 21  /* x, y, z */
#define MARGEN_CSSSTYLE_TYPED_ROTATE 22     /* x, y, z, angle */
#define MARGEN_CSSSTYLE_TYPED_SCALE 23      /* x, y, z */
#define MARGEN_CSSSTYLE_TYPED_SKEW 24       /* ax, ay */
#define MARGEN_CSSSTYLE_TYPED_SKEW_X 25     /* ax */
#define MARGEN_CSSSTYLE_TYPED_SKEW_Y 26     /* ay */
#define MARGEN_CSSSTYLE_TYPED_PERSPECTIVE 27 /* The length, or the keyword `none`. */
#define MARGEN_CSSSTYLE_TYPED_MATRIX 28     /* The sixteen numbers m11, m12... m44. */

/* One value of a tree of them. `text` is the serialization (the keyword of a KEYWORD). */
typedef struct margen_cssstyle_typed_value {
    int kind;
    int is_2d;           /* Of a transform component: whether it stays in the plane (`is2D`). */
    size_t part_count;   /* How many parts it has. */
    double number;       /* Of a UNIT. */
    char* text;
    size_t text_length;
    char* unit;          /* Of a UNIT, else null. */
    size_t unit_length;
} margen_cssstyle_typed_value;

/*
 * `element.computedStyleMap().get(name)`: the value and all its parts in one array, each value followed by its parts.
 * `*values` and `*count` receive it (null and 0 when the property has no value); free it with
 * margen_cssstyle_typed_values_free(). Returns 0, MARGEN_CSSSTYLE_NOT_APPLICABLE for a node that is not an element, or the
 * error (TypeError, as 1000 plus WebKit's number, for an unknown property).
 */
int margen_cssstyle_computed_typed_value(margen_dom_node* element, const char* name, size_t name_length, margen_cssstyle_typed_value** values, size_t* count);
void margen_cssstyle_typed_values_free(margen_cssstyle_typed_value* values, size_t count);

/* ---- matchMedia ---- */

/* `matchMedia(query)` for a document: null when the node is not a document. */
margen_cssstyle_media_query_list* margen_cssstyle_match_media(margen_dom_node* document, const char* query, size_t query_length);

margen_cssstyle_media_query_list* margen_cssstyle_media_query_list_retain(margen_cssstyle_media_query_list* list);
void margen_cssstyle_media_query_list_release(margen_cssstyle_media_query_list* list);

/* `media` (the query list, serialized) and `matches` (against the document's environment now). */
char* margen_cssstyle_media_query_list_media(margen_cssstyle_media_query_list* list, size_t* length);
bool margen_cssstyle_media_query_list_matches(margen_cssstyle_media_query_list* list);

/* A `change` event: the list's `media` and its new `matches`. Called on the engine thread. */
typedef void (*margen_cssstyle_media_change_callback)(void* context, const char* media, size_t media_length, bool matches);
/* Frees a listener's context, when its listener is destroyed. */
typedef void (*margen_cssstyle_context_free)(void* context);

/*
 * `addEventListener("change", ...)`: `callback` runs with `context` each time the list's answer changes, which happens when
 * the environment changes (margen_cssstyle_set_environment()). Returns the listener (an owning handle), whose release does not
 * remove it. A list with a listener lives as long as its document, also when its handles are released. `free_context` runs
 * once the listener is removed and released, or when the document is destroyed.
 */
margen_cssstyle_listener* margen_cssstyle_media_query_list_add_change_listener(margen_cssstyle_media_query_list* list, margen_cssstyle_media_change_callback callback, margen_cssstyle_context_free free_context, void* context);

/* `removeEventListener("change", listener)`. */
void margen_cssstyle_media_query_list_remove_change_listener(margen_cssstyle_media_query_list* list, margen_cssstyle_listener* listener);

void margen_cssstyle_listener_release(margen_cssstyle_listener* listener);

/* ---- The CSS namespace ---- */

/* `CSS.supports(property, value)` and `CSS.supports(condition)` for a document (false for another node). */
bool margen_cssstyle_supports(margen_dom_node* document, const char* property, size_t property_length, const char* value, size_t value_length);
bool margen_cssstyle_supports_condition(margen_dom_node* document, const char* condition, size_t condition_length);

/* `CSS.escape(ident)`. */
char* margen_cssstyle_escape(const char* ident, size_t ident_length, size_t* length);

/*
 * `CSS.registerProperty({ name, syntax, inherits, initialValue })` for a document. `initial_value` is used when
 * `has_initial_value`. Fails with SyntaxError for an invalid name, syntax or initial value, and InvalidModificationError
 * (13) for a name already registered.
 */
int margen_cssstyle_register_property(margen_dom_node* document, const char* name, size_t name_length, const char* syntax, size_t syntax_length, bool inherits, bool has_initial_value, const char* initial_value, size_t initial_value_length);

/*
 * Frees a string returned by a margen_cssstyle_* function. The strings are allocated here, so they are freed here.
 */
void margen_cssstyle_string_free(char* string);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_CSSSTYLE_H */
