'use strict';

// Where the library comes from when nothing names it: the package for this operating system and CPU, which npm installs as an
// optional dependency of `margen` (`@margen/margen-linux-x64`, ...). It holds the library as `margen/<file>`, with the system
// libraries it needs beside it. No package for this platform (or an install made without optional dependencies) gives
// `undefined`, and the caller falls back to the system's search for the library.

const path = require('node:path');

function prebuilt(filename) {
  const name = `@margen/margen-${process.platform}-${process.arch}`;
  let manifest;
  try {
    manifest = require.resolve(`${name}/package.json`);
  } catch (error) {
    if (error.code === 'MODULE_NOT_FOUND') return undefined;
    throw error;
  }
  return path.join(path.dirname(manifest), 'margen', filename);
}

module.exports = { prebuilt };
