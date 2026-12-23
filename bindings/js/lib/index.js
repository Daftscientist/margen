'use strict';

/**
 * Bindings for Margen's web APIs in JavaScript, for Bun first and for Node.
 *
 * Margen is an HTML and CSS engine without a browser around it. This package gives a JavaScript program the same APIs
 * a web page's script has (`Document`, `Element`, `EventTarget`, ...), over the engine's C ABI, with the same names and
 * behaviour.
 *
 *     import { Window } from 'margen';
 *     const { document } = new Window();
 *     const div = document.createElement('div');
 *     div.classList.add('card', 'wide');
 *     document.appendChild(div);
 *
 * Under Bun the library is called directly through `bun:ffi`: nothing to compile, and it works in a `bun build --compile`
 * executable. Under Node a Node-API addon calls it. The classes are the same; the backend is chosen when the library
 * loads (see `backends/index.js`). Tell the package where the library is with `MARGEN_LIBRARY` (Bun) or
 * `MARGEN_NODE_ADDON` (Node), or `margen.load(path)`. Every JavaScript thread, the main one or a worker, may load the
 * package and use documents of its own; a document cannot be passed from one to another. The engine runs on a thread of its
 * own: each call is handed to it and the JavaScript thread waits for the answer (a few microseconds), and a callback runs on
 * the JavaScript thread whose call caused it (docs/BINDINGS.md, section 18).
 */

const runtime = require('./runtime');
const errors = require('./errors');
const dom = require('./dom');
const window = require('./window');
const geometry = require('./geometry');

const { errorFor, ...errorClasses } = errors;

module.exports = {
  ABI_VERSION: runtime.ABI_VERSION,
  load: runtime.load,
  backend: runtime.backend,
  drainReleaseQueue: runtime.drainReleaseQueue,
  runAsync: runtime.runAsync,
  setCallbackErrorHandler: runtime.setCallbackErrorHandler,
  ...dom,
  ...window,
  ...geometry,
  ...errorClasses,
};
