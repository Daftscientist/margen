'use strict';

/**
 * Where elements are: the geometry members of CSSOM View, in a window that runs `Style` and `Layout`.
 *
 *     const { Window, Style, Layout, HTMLElement } = require('margen');
 *     const window = new Window({ html: '<!doctype html><p style="width: 50%">Hello</p>', width: 800, engines: [new Style(), new Layout()] });
 *     const paragraph = HTMLElement.downcast(window.document.querySelector('p'));
 *     const { x, width } = paragraph.getBoundingClientRect();
 *     console.log(x, width, paragraph.offsetTop);
 *
 * The document is laid out when geometry is asked for, and again after it changed. Without `Layout`, or for a document
 * the engine cannot lay out yet, these members throw a `NotSupportedError`, which says what to add or what is not
 * supported.
 *
 * Written by hand, over the same C functions the generated modules use (`margen/cssom_view.h`), until the generator covers
 * the whole web API for JavaScript; the names are the web's. Only the Bun backend has them.
 */

const { native, kHandle, Handle } = require('./runtime');
const { Document, Element } = require('./dom');

/** Calls a C function of the geometry group with a wrapper's handle and the arguments after it. */
function call(name, wrapper, ...values) {
  const target = native[name];
  if (typeof target !== 'function') {
    throw new Error(`${name} is not available: geometry needs Bun and a Margen library with the Layout engine`);
  }
  return target(wrapper[kHandle], ...values);
}

/** Defines read-only attributes on a class: `{ clientTop: 'margen_element_client_top' }`. */
function defineAttributes(Class, attributes) {
  for (const [name, target] of Object.entries(attributes)) {
    Object.defineProperty(Class.prototype, name, {
      get() {
        return call(target, this);
      },
      enumerable: true,
      configurable: true,
    });
  }
}

/** `DOMRect`: a rectangle in CSS pixels, from the top left corner of the viewport. */
class DOMRect extends Handle {}
defineAttributes(DOMRect, { x: 'margen_dom_rect_x', y: 'margen_dom_rect_y', width: 'margen_dom_rect_width', height: 'margen_dom_rect_height' });

/** `DOMRectList`: the rectangles of an element's boxes. `for (const rect of list)` works too. */
class DOMRectList extends Handle {
  /** `readonly attribute unsigned long length` */
  get length() {
    return call('margen_dom_rect_list_length', this);
  }

  /** `DOMRect? item(unsigned long index)` */
  item(index) {
    return DOMRect._wrap(call('margen_dom_rect_list_item', this, index));
  }

  *[Symbol.iterator]() {
    for (let index = 0; index < this.length; index++) yield this.item(index);
  }
}

/** `HTMLElement`, as far as geometry goes. */
class HTMLElement extends Element {
  /** The same object seen as an `HTMLElement`, or null if it is not one. */
  static downcast(other) {
    return HTMLElement._wrap(call('margen_html_element_downcast', other));
  }

  /** `readonly attribute Element? offsetParent` */
  get offsetParent() {
    return Element._wrap(call('margen_html_element_offset_parent', this));
  }
}
defineAttributes(HTMLElement, {
  offsetTop: 'margen_html_element_offset_top',
  offsetLeft: 'margen_html_element_offset_left',
  offsetWidth: 'margen_html_element_offset_width',
  offsetHeight: 'margen_html_element_offset_height',
});

// The members CSSOM View adds to the generated classes, and querySelector, which finds the element to ask.
defineAttributes(Element, {
  clientTop: 'margen_element_client_top',
  clientLeft: 'margen_element_client_left',
  clientWidth: 'margen_element_client_width',
  clientHeight: 'margen_element_client_height',
  scrollTop: 'margen_element_scroll_top',
  scrollLeft: 'margen_element_scroll_left',
  scrollWidth: 'margen_element_scroll_width',
  scrollHeight: 'margen_element_scroll_height',
});

/** `DOMRect getBoundingClientRect()` */
Element.prototype.getBoundingClientRect = function getBoundingClientRect() {
  return DOMRect._wrap(call('margen_element_get_bounding_client_rect', this));
};

/** `DOMRectList getClientRects()` */
Element.prototype.getClientRects = function getClientRects() {
  return DOMRectList._wrap(call('margen_element_get_client_rects', this));
};

/** `Element? querySelector(DOMString selectors)` */
Document.prototype.querySelector = function querySelector(selectors) {
  return Element._wrap(call('margen_document_query_selector', this, selectors));
};

module.exports = { DOMRect, DOMRectList, HTMLElement };
