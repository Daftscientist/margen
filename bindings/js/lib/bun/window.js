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
 * A window holds a document made from the content you give it and the settings a browser window has. No script runs:
 * `<script>` elements stay in the document as inert elements. Style sheets, fonts and images named by URL are loaded only
 * when `engines` has a `new Load(hook)`, through your hook.
 */

const rt = require('./runtime');
const { memory } = require('./library');
const { WINDOW_INIT } = require('./layout');
const { Document, Element, CSSStyleDeclaration, EventTarget, MediaQueryList } = require('./web');
const { nextAnswer } = require('./loader');
const { Engine, engineValues } = require('../engines');
const { errorFor } = require('../errors');
const animations = require('./animations');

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
  margen_window_match_media: ['status', 'ptr', 'str', 'ptr'],
  margen_window_resize_to: ['status', 'ptr', 'u32', 'u32'],
  margen_window_advance: ['status', 'ptr', 'f64'],
  margen_window_run_tasks: ['status', 'ptr', 'ptr'],
  margen_window_poll_loaded: ['status', 'ptr', 'ptr'],
  margen_window_event_target: ['ptr', 'ptr'],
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
    const given = [...(init.engines ?? [])];
    const engines = Int32Array.from(engineValues(given));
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
    for (const engine of given) {
      keep[0].push(engine);
      engine._fill((member, kind, value, index = 0) => rt.store(view, WINDOW_INIT.offsets[member] + 8 * index, kind, value));
    }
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
    animations.attach(this);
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

  /**
   * `window.matchMedia(query)`: whether the window fits a media query, now and whenever that changes. `matches` of the result
   * is measured against this window, and its `change` event comes when the answer changes (`resizeTo`). A query with a syntax
   * error is no error: as on the web it reads `not all` and matches nothing.
   *
   * The window keeps a list that has a `change` listener, also when the program does not. Needs the `Style` engine.
   */
  matchMedia(query) {
    rt.need(arguments, 1);
    rt.check(_c.margen_window_match_media(this.#live, rt.str(query), rt.out.address));
    return rt.wrap(rt.out.ptr(), MediaQueryList);
  }

  /**
   * `window.resizeTo(width, height)`: gives the window another viewport, in CSS pixels. Styles and geometry are those of the
   * new size when it returns, and the lists of `matchMedia` whose answer changed have had their `change` event. There is no
   * `resize` event. A width or height of 0 is a RangeError.
   */
  resizeTo(width, height) {
    rt.need(arguments, 2);
    rt.check(_c.margen_window_resize_to(this.#live, width >>> 0, height >>> 0));
  }

  /**
   * Moves the window's clock forward and runs the animations to that time: `document.timeline.currentTime` is the new time,
   * computed styles are those of that time, and the events of the animations that started or ended are dispatched. Needs the
   * `Animations` engine.
   *
   * The clock starts at 0 and only this moves it, so the same calls give the same values. One call is one frame, however
   * long: use `advance(1000 / 60)` in a loop to see each frame of a 60 Hz screen. `advance(0)` applies what the program did
   * since the last call without moving the time. In a callback it throws an InvalidStateError, as `runTasks` does.
   */
  advance(milliseconds) {
    rt.need(arguments, 1);
    try {
      rt.check(_c.margen_window_advance(this.#live, Number(milliseconds)));
    } finally {
      animations.advanced(this);
    }
  }

  /**
   * Runs what waits in the window, as a browser does when a script has ended: the callbacks of mutation observers, and the
   * `slotchange`, `toggle` and `select` events. Returns whether anything ran; `while (window.runTasks()) {}` runs until
   * nothing waits.
   *
   * The web dispatches these a moment after the call that caused them. Here that moment is this call, `advance` and `loaded`:
   * the event loop of Bun does not run them. In a callback it throws an InvalidStateError, because a task never runs in the
   * middle of another call. What still waits when the window is closed is dropped.
   */
  runTasks() {
    try {
      rt.check(_c.margen_window_run_tasks(this.#live, rt.out.address));
      return rt.out.bool();
    } finally {
      animations.advanced(this);
    }
  }

  /**
   * Loads the page: the promise is fulfilled when every style sheet, font and image it asked for has arrived or failed.
   * `document.readyState` is then "complete" and the window's `load` event has fired. Call it again after a change that
   * needs something new. What waits in the window runs too (`runTasks`); without a `Load` engine that is all it does.
   *
   * The hook runs on this JavaScript thread, while the engine is free, so it may use the window, and the event loop goes
   * on while its promises are pending. What it throws goes to `setCallbackErrorHandler`'s function, and that load fails.
   */
  async loaded() {
    for (;;) {
      const answer = nextAnswer();   // before the step, so that an answer that comes during it is not missed
      rt.check(_c.margen_window_poll_loaded(this.#live, rt.out.address));
      if (rt.out.bool()) return;
      await answer;
    }
  }

  get #eventTarget() {
    return rt.wrap(_c.margen_window_event_target(this.#live), EventTarget);
  }

  /**
   * `window.addEventListener(type, listener, options)`. The page's `load` event fires here, and events that bubble past the
   * document arrive here.
   */
  addEventListener(type, listener, options) {
    rt.need(arguments, 2);
    this.#eventTarget.addEventListener(type, listener, options);
  }

  /** `window.removeEventListener(type, listener, options)`. */
  removeEventListener(type, listener, options) {
    rt.need(arguments, 2);
    this.#eventTarget.removeEventListener(type, listener, options);
  }

  /** `window.dispatchEvent(event)`: false if a listener cancelled the event. */
  dispatchEvent(event) {
    rt.need(arguments, 1);
    return this.#eventTarget.dispatchEvent(event);
  }
}

module.exports = { Window };
