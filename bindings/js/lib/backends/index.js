'use strict';

/**
 * Chooses how JavaScript reaches the C ABI. The generated classes (`../dom.js`) are the same for every backend; a
 * backend supplies the functions they call, one per C function, under the C function's name, plus four helpers:
 * `abiVersion()`, `setErrorFactory(fn)`, `sameObject(a, b)` and `drainReleaseQueue()`.
 *
 *   bun    `bun:ffi` calls the shared library directly. Nothing is compiled, so a program that uses it still works after
 *          `bun build --compile`. This is the default under Bun.
 *   node   A Node-API addon (C, in ../addon) calls the library. This is the default under Node and anywhere else.
 *
 * `MARGEN_BACKEND=bun` or `MARGEN_BACKEND=node` overrides the choice (Bun can load the Node-API addon too, which the
 * tests use to compare the two).
 */

function runningUnderBun() {
  return typeof process !== 'undefined' && process.versions != null && process.versions.bun != null;
}

/** The backend to use now. The backend's own file is loaded only when it is chosen, so Node never reads `bun:ffi`. */
function chooseBackend() {
  const wanted = process.env.MARGEN_BACKEND || (runningUnderBun() ? 'bun' : 'node');
  if (wanted === 'bun') {
    if (!runningUnderBun()) throw new Error('MARGEN_BACKEND=bun needs Bun: it uses bun:ffi');
    return require('./bun');
  }
  if (wanted === 'node') return require('./node');
  throw new Error(`MARGEN_BACKEND is ${JSON.stringify(wanted)}; use "bun" or "node"`);
}

module.exports = { chooseBackend, runningUnderBun };
