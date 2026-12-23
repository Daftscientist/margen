'use strict';

/**
 * The engines a `Window` can run. Construct the ones you want and pass them in `engines`; without any, a window has the DOM
 * only.
 */

class Engine {
  static _value = 0;
}

/** Computed styles (the cascade, media queries, viewport units), from the cssstyle crate. */
class Style extends Engine {
  static _value = 1;
}

/**
 * Geometry (`getBoundingClientRect()`, `offsetTop`, `clientWidth`, ...), from the boxlayout crate; needs `Style`. A document
 * with content the engine cannot lay out yet makes those members throw a `NotSupportedError`.
 */
class Layout extends Engine {
  static _value = 2;
}

/** The numbers the C ABI has for a list of engines (margen/window.h). */
function engineValues(engines) {
  return [...(engines ?? [])].map((engine) => {
    if (!(engine instanceof Engine)) throw new TypeError('engines takes new margen.Style() and new margen.Layout()');
    return engine.constructor._value;
  });
}

module.exports = { Engine, Style, Layout, engineValues };
