// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// Test input: a few declarations as the real binding writes them.

class DOMTokenList extends Handle {
  /**
   * `undefined add(DOMString... tokens)`
   * @param {...string} tokens
   */
  add(...tokens) {
  }
}

class Element extends Handle {
  /**
   * `DOMString? getAttribute(DOMString qualifiedName)`
   * @param {string} qualifiedName
   * @returns {string|null}
   */
  getAttribute(qualifiedName) {
  }

  /**
   * `getAttribute` as a promise: the call runs in a later turn of the event loop (see `runAsync`).
   *
   * @param {string} qualifiedName
   */
  getAttributeAsync(qualifiedName) {
  }

  /**
   * `attribute DOMString id`
   * @type {string}
   */
  get id() {
  }

  set id(value) {
  }

  /**
   * `attribute DOMTokenList classList`
   * @type {DOMTokenList}
   */
  get classList() {
  }
}

class EventListener extends Handle {
  /**
   * `callback interface EventListener { undefined handleEvent(Event event); }`
   * @param {function(Event): void} callback
   */
  constructor(callback) {
  }
}
