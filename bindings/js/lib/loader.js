'use strict';

/**
 * Loading: the `Load` engine for `new Window({ engines: [new Style(), new Load(hook)] })`, and what can be put around a
 * hook: `Controls` (rules, limits, a cache, a log) and `Recording`.
 */

const { Load, backend } = require('./index');

module.exports = backend() === 'bun' ? require('./bun/loader').api : { Load };
