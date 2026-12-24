'use strict';

/**
 * Geometry: the `Layout` engine for `new Window({ engines: [new Style(), new Layout()] })`. With it, elements answer
 * `getBoundingClientRect()`, `offsetTop`, `clientWidth` and the other members about where they are.
 */

const { Layout } = require('./index');

module.exports = { Layout };
