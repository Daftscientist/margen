// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// What the Bun examples share: the page they all read, and the little functions that check what they print.
// None of it is Margen's API; the examples are the part to copy. The labels are the same in every language's examples, so
// that their output can be compared.

import assert from "node:assert/strict";
import { Window } from "margen";

// The page every example reads. Nothing is fetched: the style sheet is inside the page.
export const PAGE = `<!doctype html>
<title>Ada Lovelace</title>
<style>
  .card { color: rebeccapurple; width: 50vw }
  .card.active { color: tomato }
  @media (prefers-color-scheme: dark) { .card { color: white } }
  h1 { font-size: 2em; margin-left: 1em }
  a { color: inherit }
</style>
<article class="card" id="profile">
  <h1>Ada Lovelace</h1>
  <p>Mathematician and <em>first programmer</em>.</p>
  <a href="ada">Profile</a>
</article>`;

// A window on the page. `settings` are more of the window's settings, such as `engines`.
export function openPage(settings = {}) {
  return new Window({ html: PAGE, baseURL: "https://example.com/users/", width: 800, height: 600, ...settings });
}

// Prints `label: actual` and stops the program if it is not what the example says it should be.
export function expect(label, actual, expected) {
  console.log(`${label}: ${actual}`);
  assert.equal(actual, expected, label);
}

// The tag names of an element's children, as "H1, P, A".
export function childTags(parent) {
  return [...parent.children].map((child) => child.tagName).join(", ");
}
