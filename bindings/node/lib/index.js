'use strict';

/**
 * Node bindings for Margen's web APIs.
 *
 * Margen is an HTML and CSS engine without a browser around it. This package gives Node the same APIs a web page's
 * script has (`Document`, `Element`, `EventTarget`, ...), over the engine's C ABI, with the same names and behaviour.
 *
 *     const margen = require('margen');
 *     const document = new margen.Document();
 *     const div = document.createElement('div');
 *     div.classList.add('card', 'wide');
 *     document.appendChild(div);
 *
 * The addon is found through the `MARGEN_NODE_ADDON` environment variable, or `margen.load(path)`. Everything must run
 * on one thread, the one that first uses the library (docs/BINDINGS.md, section 18).
 */

const runtime = require('./runtime');
const errors = require('./errors');
const dom = require('./dom');

const { errorFor, ...errorClasses } = errors;

module.exports = {
  ABI_VERSION: runtime.ABI_VERSION,
  load: runtime.load,
  drainReleaseQueue: runtime.drainReleaseQueue,
  setCallbackErrorHandler: runtime.setCallbackErrorHandler,
  ...dom,
  ...errorClasses,
};
