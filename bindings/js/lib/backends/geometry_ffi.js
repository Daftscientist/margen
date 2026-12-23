'use strict';

/**
 * The geometry functions of `margen/cssom_view.h` for Bun, and `document.querySelector`, described as dom_ffi.js describes
 * the `dom` group (see there for the kinds of parameters and results).
 *
 * Written by hand until the generator covers the whole web API for Bun. The C test double has no layout and leaves these
 * functions out, so the backend opens them on their own and does without them when the library has none.
 */

/** The attributes of `Element` and `HTMLElement` that are a number of CSS pixels, by the name of the C function. */
const NUMBERS = [
  ...['client_top', 'client_left', 'client_width', 'client_height', 'scroll_top', 'scroll_left', 'scroll_width', 'scroll_height'].map((name) => `margen_element_${name}`),
  ...['offset_top', 'offset_left', 'offset_width', 'offset_height'].map((name) => `margen_html_element_${name}`),
];

/** Describes the functions to the backend `rt` and returns them, by C name. */
function defineGeometry(rt) {
  const { bind } = rt;
  const functions = {};

  functions.margen_document_query_selector = bind('margen_document_query_selector', ['handle', 'str'], { status: true, out: 'handle:margen_element_release' });

  // Element
  functions.margen_element_get_bounding_client_rect = bind('margen_element_get_bounding_client_rect', ['handle'], { status: true, out: 'handle:margen_dom_rect_release' });
  functions.margen_element_get_client_rects = bind('margen_element_get_client_rects', ['handle'], { status: true, out: 'handle:margen_dom_rect_list_release' });
  for (const name of NUMBERS) functions[name] = bind(name, ['handle'], { status: true, out: 'i32' });

  // HTMLElement
  functions.margen_html_element_downcast = rt.downcast('margen_html_element_downcast', 'margen_html_element_retain', 'margen_html_element_release');
  functions.margen_html_element_offset_parent = bind('margen_html_element_offset_parent', ['handle'], { status: true, out: 'handle:margen_element_release' });

  // DOMRect and DOMRectList
  for (const name of ['x', 'y', 'width', 'height']) {
    functions[`margen_dom_rect_${name}`] = bind(`margen_dom_rect_${name}`, ['handle'], { returns: 'f64' });
  }
  functions.margen_dom_rect_list_length = bind('margen_dom_rect_list_length', ['handle'], { returns: 'u32' });
  functions.margen_dom_rect_list_item = bind('margen_dom_rect_list_item', ['handle', 'u32'], { status: true, out: 'handle:margen_dom_rect_release' });

  return functions;
}

module.exports = { defineGeometry };
