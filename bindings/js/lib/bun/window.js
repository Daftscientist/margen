'use strict';

/**
 * The Window for Bun: the one object you construct to get a document (docs/BINDINGS.md, "The public API").
 *
 *     import { Window, Style } from 'margen';
 *     const window = new Window({
 *       html: '<!doctype html><article class=card><h1>Hello</h1></article>',
 *       baseURL: 'https://example.com/users/',
 *       width: 800, height: 600,
 *       engines: [new Style()],
 *     });
 *     const card = window.document.querySelector('.card');
 *     console.log(card.children[0].textContent, window.getComputedStyle(card).display);   // Hello block
 *
 * A window holds a document made from the content you give it and the settings a browser window has. Nothing is
 * fetched and no script runs: style sheets, fonts and images named by URL are not loaded, and `<script>` elements stay
 * in the document as inert elements.
 */

const rt = require('./runtime');
const { memory } = require('./library');
const { WINDOW_INIT } = require('./layout');
const { Document, Element, CSSStyleDeclaration } = require('./web');
const { Engine, engineValues } = require('../engines');
const { errorFor } = require('../errors');

/** The functions of margen/window.h, which is written by hand rather than generated. */
const _c = rt.library({
  margen_window_init_default: ['void', 'ptr'],
  margen_window_new: ['status', 'ref', 'ptr'],
  margen_window_release: ['void', 'ptr'],
  margen_window_document: ['ptr', 'ptr'],
  margen_window_inner_width: ['u32', 'ptr'],
  margen_window_inner_height: ['u32', 'ptr'],
  margen_window_device_pixel_ratio: ['f64', 'ptr'],
  margen_window_has_engine: ['bool', 'ptr', 'i32'],
  margen_window_get_computed_style: ['status', 'ptr', 'ptr', 'str', 'ptr'],
});

/** Releases the window of a wrapper that was collected without being closed. */
const collected = new FinalizationRegistry((address) => _c.margen_window_release(address));

class Window {
  #address = 0;

  /**
   * `init` holds the content and settings, every one optional: `html` (parsed as a browser parses a page; leave it out
   * for an empty document to build with the DOM), `contentType` ("text/html", "application/xhtml+xml" or
   * "application/xml"), `baseURL` (default about:blank), `width` and `height` (default 1280 by 720), `devicePixelRatio`
   * (default 1), `mediaType` ("screen" or "print"), `colorScheme` ("light" or "dark") and `engines`. A setting the
   * library refuses throws the web's error for it (TypeError, RangeError, NotSupportedError).
   */
  constructor(init = {}) {
    rt.load();
    const engines = Int32Array.from(engineValues(init.engines));
    const struct = memory(WINDOW_INIT.size);
    _c.margen_window_init_default(struct.address);
    const { view } = struct;
    const keep = [struct.keep = []];
    const put = (member, kind, value) => {
      if (value === undefined || value === null) return;
      const converted = kind === 'str' ? rt.str(value) : kind === 'u32' ? value >>> 0 : Number(value);
      keep[0].push(converted);
      rt.store(view, WINDOW_INIT.offsets[member], kind, converted);
    };
    put('html', 'str', init.html);
    put('content_type', 'str', init.contentType);
    put('base_url', 'str', init.baseURL);
    put('width', 'u32', init.width);
    put('height', 'u32', init.height);
    put('device_pixel_ratio', 'f64', init.devicePixelRatio);
    put('media_type', 'str', init.mediaType);
    put('color_scheme', 'str', init.colorScheme);
    if (engines.length > 0) {
      const values = memory(engines.byteLength);
      values.bytes.set(new Uint8Array(engines.buffer));
      keep[0].push(values);
      rt.store(view, WINDOW_INIT.offsets.engines, 'ref', values);
      rt.store(view, WINDOW_INIT.offsets.engine_count, 'ptr', engines.length);
    }
    rt.check(_c.margen_window_new(struct, rt.out.address));
    this.#address = rt.out.ptr();
    collected.register(this, this.#address, this);
    rt.noteWindow(this);
  }

  get #live() {
    if (!this.#address) throw errorFor(11, 'InvalidStateError', 'the window is closed');
    return this.#address;
  }

  /** `window.document`. It stays valid after the window is closed or collected: it is a reference of its own. */
  get document() {
    return rt.wrap(_c.margen_window_document(this.#live), Document);
  }

  /** `window.innerWidth`: the viewport's width in CSS pixels. */
  get innerWidth() {
    return _c.margen_window_inner_width(this.#live);
  }

  /** `window.innerHeight`. */
  get innerHeight() {
    return _c.margen_window_inner_height(this.#live);
  }

  /** `window.devicePixelRatio`. */
  get devicePixelRatio() {
    return _c.margen_window_device_pixel_ratio(this.#live);
  }

  /** `window.closed`: whether `close` was called. */
  get closed() {
    return this.#address === 0;
  }

  /**
   * Lets go of the window now instead of when it is collected. Documents and elements already taken from it stay valid.
   * Closing twice does nothing; using a closed window throws an InvalidStateError.
   */
  close() {
    if (!this.#address) return;
    collected.unregister(this);
    const address = this.#address;
    this.#address = 0;
    _c.margen_window_release(address);
  }

  /** Whether the window runs an engine: `window.hasEngine(Style)`. */
  hasEngine(engine) {
    if (typeof engine !== 'function' || !(engine.prototype instanceof Engine)) throw new TypeError('hasEngine takes an engine class, such as margen.Style');
    return _c.margen_window_has_engine(this.#live, engine._value);
  }

  /**
   * `window.getComputedStyle(element, pseudoElement)`: the live computed style of an element of this window, read as
   * `style.width` or `style.getPropertyValue('--name')`. Needs the `Style` engine.
   *
   * The style keeps the element's document alive, not the window: read what you need before the window is closed.
   */
  getComputedStyle(element, pseudoElement) {
    rt.need(arguments, 1);
    rt.check(_c.margen_window_get_computed_style(this.#live, rt.handle(element, Element), rt.nullableStr(pseudoElement), rt.out.address));
    return rt.wrap(rt.out.ptr(), CSSStyleDeclaration);
  }
}

module.exports = { Window };
