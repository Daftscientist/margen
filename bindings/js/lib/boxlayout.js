'use strict';

/**
 * Geometry: the `Layout` engine for `new Window({ engines: [new Style(), new Layout()] })`. The library does not run it yet: a
 * window asked for it throws a NotSupportedError.
 */

const { Layout } = require('./index');

module.exports = { Layout };
