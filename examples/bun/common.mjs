// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// What the Bun examples share: the little function that checks what they print.
// None of it is Margen's API; the examples are the part to copy.

import assert from "node:assert/strict";

// Prints `label: actual` and stops the program if it is not what the example says it should be.
export function expect(label, actual, expected) {
  console.log(`${label}: ${actual}`);
  assert.equal(actual, expected, label);
}
