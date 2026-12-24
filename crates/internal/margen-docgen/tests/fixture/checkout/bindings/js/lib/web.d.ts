// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// Test input: a few declarations as the real binding writes them.

/** `DOMTokenList`. */
export class DOMTokenList {
  protected constructor(...args: never[]);
  /** `undefined add(DOMString... tokens)` */
  add(...tokens: string[]): void;
  addAsync(...tokens: string[]): Promise<void>;
  [Symbol.iterator](): IterableIterator<string>;
}

/** `Element`. */
export class Element extends Node {
  protected constructor(...args: never[]);
  /** `object` as this interface, or null if it is not one. */
  static downcast(object: EventTarget): Element | null;
  /** `DOMString? getAttribute(DOMString qualifiedName)` */
  getAttribute(qualifiedName: string): string | null;
  getAttributeAsync(qualifiedName: string): Promise<string | null>;
  /** `attribute DOMString id; (getter)` */
  id: string;
  /** `attribute DOMTokenList classList; (getter)` */
  get classList(): DOMTokenList;
  set classList(value: string);
}
