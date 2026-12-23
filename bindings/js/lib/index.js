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
 * executable. Bun has the whole API. Under Node a Node-API addon calls the library, and has a first part of the DOM only:
 * Node is not a supported runtime yet (docs/STUBS.md). Tell the package where the library is with `MARGEN_LIBRARY` (Bun)
 * or `MARGEN_NODE_ADDON` (Node), or `margen.load(path)`; `MARGEN_BACKEND=bun` or `MARGEN_BACKEND=node` chooses by hand
 * (Bun can load the Node addon too). Every JavaScript thread, the main one or a worker, may load the package and use
 * documents of its own; a document cannot be passed from one to another. The engine runs on a thread of its own: each call
 * is handed to it and the JavaScript thread waits for the answer (a few microseconds), and a callback runs on the
 * JavaScript thread whose call caused it (docs/BINDINGS.md, section 18).
 */

const underBun = typeof process !== 'undefined' && process.versions != null && process.versions.bun != null;
const wanted = process.env.MARGEN_BACKEND || (underBun ? 'bun' : 'node');

if (wanted === 'bun') {
  if (!underBun) throw new Error('MARGEN_BACKEND=bun needs Bun: it uses bun:ffi');
  module.exports = require('./bun');
} else if (wanted === 'node') {
  module.exports = require('./node');
} else {
  throw new Error(`MARGEN_BACKEND is ${JSON.stringify(wanted)}; use "bun" or "node"`);
}
