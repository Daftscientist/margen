'use strict';

/**
 * The Window: the one object you construct to get a document (docs/BINDINGS.md, "The public API").
 *
 *     const { Window, Style } = require('margen');
 *     const window = new Window({
 *       html: '<!doctype html><article class=card><h1>Hello</h1></article>',
 *       baseURL: 'https://example.com/users/',
 *       width: 800, height: 600,
 *       engines: [new Style()],
 *     });
 *     console.log(window.innerWidth, window.document.nodeName);   // 800 #document
 *
 * A window holds a document made from the content you give it and the settings a browser window has. Nothing is
 * fetched and no script runs: style sheets, fonts and images named by URL are not loaded, and `<script>` elements stay
 * in the document as inert elements.
 */

const { Handle, TOKEN, kHandle, native } = require('./runtime');
const { Document } = require('./dom');

/** An engine a `Window` runs. Construct the ones you want and pass them in `engines`. */
class Engine {
  static _value = 0;
}

/** Computed styles (the cascade, media queries, viewport units), from the cssstyle crate. */
class Style extends Engine {
  static _value = 1;
}

/**
 * Geometry (`getBoundingClientRect`, `offsetTop`, `clientWidth`, ...), from the boxlayout crate; needs `Style`. A document
 * with content the engine cannot lay out yet makes those members throw a `NotSupportedError`.
 */
class Layout extends Engine {
  static _value = 2;
}

class Window extends Handle {
  /**
   * `init` holds the content and settings, every one optional: `html` (parsed as a browser parses a page; leave it out
   * for an empty document to build with the DOM), `contentType` ("text/html", "application/xhtml+xml" or
   * "application/xml"), `baseURL` (default about:blank), `width` and `height` (default 1280 by 720), `devicePixelRatio`
   * (default 1), `mediaType` ("screen" or "print"), `colorScheme` ("light" or "dark") and `engines`. A setting the
   * library refuses throws the web's error for it (TypeError, RangeError, NotSupportedError).
   */
  constructor(init = {}) {
    const engines = [...(init.engines || [])].map((engine) => {
      if (!(engine instanceof Engine)) throw new TypeError('engines takes new margen.Style() and new margen.Layout()');
      return engine.constructor._value;
    });
    super(TOKEN, native.windowNew({ ...init, engines }));
  }

  /** `window.document`. */
  get document() {
    return Document._wrap(native.windowDocument(this[kHandle]));
  }

  /** `window.innerWidth`: the viewport's width in CSS pixels. */
  get innerWidth() {
    return native.windowInnerWidth(this[kHandle]);
  }

  /** `window.innerHeight`. */
  get innerHeight() {
    return native.windowInnerHeight(this[kHandle]);
  }

  /** `window.devicePixelRatio`. */
  get devicePixelRatio() {
    return native.windowDevicePixelRatio(this[kHandle]);
  }
}

module.exports = { Window, Engine, Style, Layout };
