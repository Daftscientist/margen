// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Change the document and its styles through the web API, and see the result.
//
// The document is live. A computed style you hold follows every change to the document, so reading it again shows
// what the change did to the cascade, without asking the window anything.
//
// Run it with `sh examples/bun/run.sh LIBRARY`.

import assert from "node:assert/strict";
import { Style } from "margen/cssstyle";
import { childTags, expect, openPage } from "./common.mjs";

const window = openPage({ engines: [new Style()] });
const { document } = window;
const card = document.querySelector(".card");

// Take the card's computed style once. It is live, so it shows the card as it is whenever it is read.
const style = window.getComputedStyle(card);
const state = () => `class=${card.className} color=${style.color}`;
expect("before", state(), "class=card color=rgb(102, 51, 153)");

// Change the document: a class turns on the .card.active rule.
card.classList.add("active");
expect("after class_list.add", state(), "class=card active color=rgb(255, 99, 71)");

// Change a style: an element's style is a CSSStyleDeclaration over its style attribute, and an inline style beats the
// style sheet's rules. Removing the property gives the sheet's rule back. `card.style.color = "teal"` does the same.
card.style.setProperty("color", "teal");
expect("after style.set_property", state(), "class=card active color=rgb(0, 128, 128)");
card.style.removeProperty("color");
expect("after style.remove_property", state(), "class=card active color=rgb(255, 99, 71)");

// Change text.
const heading = card.querySelector("h1");
heading.textContent = "Ada, Countess of Lovelace";
expect("heading", heading.textContent, "Ada, Countess of Lovelace");

// Add an element: create it, give it text and a style, and append it to the card.
const note = document.createElement("p");
note.textContent = "Wrote the first program.";
note.style.fontWeight = "bold";
card.appendChild(note);
expect("children after appending", childTags(card), "H1, P, A, P");
expect("new paragraph font-weight", window.getComputedStyle(note).fontWeight, "700");

// Remove an element: it leaves the document and querySelector no longer finds it.
card.querySelector("a").remove();
expect("children after removing the link", childTags(card), "H1, P, P");
assert.equal(card.querySelector("a"), null, "the link is gone");
