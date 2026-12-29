'use strict';

/** The package under Bun: the whole web API, called directly through `bun:ffi`. ../index.js chooses it. */

const runtime = require('./runtime');
const { _c, ...web } = require('./web');
const { Window } = require('./window');
const { Load } = require('./loader');
const { Engine, Style, Layout, Animations } = require('../engines');
const { errorFor, ...errors } = require('../errors');

module.exports = {
  ABI_VERSION: runtime.ABI_VERSION,
  load: runtime.load,
  backend: () => 'bun',
  drainReleaseQueue: runtime.drainReleaseQueue,
  runAsync: runtime.runAsync,
  setCallbackErrorHandler: runtime.setCallbackErrorHandler,
  ...web,
  Window,
  Engine,
  Style,
  Layout,
  Animations,
  Load,
  ...errors,
};
