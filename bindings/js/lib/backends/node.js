'use strict';

/**
 * The Node backend: a Node-API addon, written in C (../../addon), that calls the library. Node-API gives one build for
 * every Node version from 18. The addon is generated in part (`addon/dom_addon.c`, one function per C function) and
 * in part hand-written (`addon/node_runtime.c`: strings, handles, errors, callbacks and the thread check).
 */

const fs = require('fs');
const path = require('path');

/**
 * Loads the addon, which links the Margen shared library. `file` names it, `margen.node`; without it the environment
 * variable `MARGEN_NODE_ADDON` is used, then `build/margen.node` next to `lib/` (where `build.sh` puts it).
 */
function load(file) {
  const chosen = file || process.env.MARGEN_NODE_ADDON || path.join(__dirname, '..', '..', 'build', 'margen.node');
  if (!fs.existsSync(chosen)) {
    throw new Error(
      `the Margen addon was not found at ${chosen}: build it with bindings/js/build.sh, or set MARGEN_NODE_ADDON ` +
        'to its path, or call margen.load(path)',
    );
  }
  return require(chosen);
}

module.exports = { name: 'node', load };
