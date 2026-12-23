'use strict';
/**
 * Prints, as JSON, the size and member offsets that the package uses under Bun for every struct of the generated `abi.js`
 * and for `margen_window_init`: the numbers `bindings/layout/check.py` compares with the C headers'. Needs no library; runs
 * under Bun or Node: bun test/layout.js
 */
const { STRUCTS } = require('../lib/bun/abi');
const { layoutOf, WINDOW_INIT } = require('../lib/bun/layout');

const layouts = { margen_window_init: { size: WINDOW_INIT.size, offsets: WINDOW_INIT.offsets } };
for (const name of Object.keys(STRUCTS)) {
  const { size, offsets } = layoutOf(name);
  layouts[name] = { size, offsets };
}
process.stdout.write(JSON.stringify(layouts) + '\n');
