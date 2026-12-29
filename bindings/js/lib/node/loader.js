'use strict';

const { Engine } = require('../engines');
const { NotSupportedError } = require('../errors');

/** The Load engine is for Bun: the Node addon does not call the loader (docs/STUBS.md, "Languages"). */
class Load extends Engine {
  static _value = 3;

  constructor() {
    super();
    throw new NotSupportedError(9, 'NotSupportedError', 'the Load engine is not available under Node: use Bun');
  }
}

module.exports = { Load };
