'use strict';
/**
 * Prints, as JSON, the size and member offsets that the Bun backend uses for every dictionary and union of the generated
 * `dom_ffi.js` and for `margen_window_init`: the numbers `bindings/layout/check.py` compares with the C headers'.
 * Needs no library; runs under Bun or Node: bun test/layout.js
 */
const { define } = require('../lib/backends/dom_ffi');
const { structLayout, unionLayout, WINDOW_INIT } = require('../lib/backends/layout');

const layouts = {};
const noop = () => ({});
// Only dictionaries and unions are recorded; every other call of `define` is accepted and ignored.
const rt = new Proxy({
  dictionary(fill, layout) {
    const { size, offsets } = structLayout(layout);
    layouts[fill.replace(/_default$/, '')] = { size, offsets };
    return { kind: 'dict' };
  },
  union(name, valueKinds) {
    const { size, offsets } = unionLayout(valueKinds);
    layouts[name] = { size, offsets };
    return { kind: 'union' };
  },
}, { get: (target, key) => (key in target ? target[key] : noop) });
define(rt);
layouts.margen_window_init = { size: WINDOW_INIT.size, offsets: WINDOW_INIT.offsets };
process.stdout.write(JSON.stringify(layouts) + '\n');
