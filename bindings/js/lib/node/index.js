'use strict';

/** The package under Node: a first part of the DOM, called through the Node-API addon. ../index.js chooses it. */

const runtime = require('./runtime');
const dom = require('./dom');
const { Window } = require('./window');
const { Load } = require('./loader');
const { Engine, Style, Layout } = require('../engines');
const { errorFor, ...errors } = require('../errors');

module.exports = {
  ABI_VERSION: runtime.ABI_VERSION,
  load: runtime.load,
  backend: () => 'node',
  drainReleaseQueue: runtime.drainReleaseQueue,
  runAsync: runtime.runAsync,
  setCallbackErrorHandler: runtime.setCallbackErrorHandler,
  ...dom,
  Window,
  Engine,
  Style,
  Layout,
  Load,
  ...errors,
};
