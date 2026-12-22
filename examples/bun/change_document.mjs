// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Change the document through the web API, and see the result.
//
// The window starts without content: the document is empty, and the program builds it with createElement,
// setAttribute, classList and appendChild.
//
// The Bun package binds a first part of the DOM so far (docs/EXAMPLES.md, "What the examples cannot do yet"): there is
// no textContent, querySelector or getComputedStyle yet, so this example builds a card from nothing instead of
// changing the page the Rust, C and C++ examples read, and cannot show a style following a change.
//
// Run it with `sh examples/bun/run.sh LIBRARY`.

import { Element, Window } from "margen";
import { expect } from "./common.mjs";

const window = new Window();
const document = window.document;
expect("a document with no content", document.hasChildNodes(), false);

// Create elements. A document made by new Window() is an HTML document, so tag names read back in upper case.
const card = document.createElement("article");
card.id = "profile";
card.classList.add("card");
card.setAttribute("data-state", "new");
const heading = document.createElement("h1");
heading.id = "name";

// Change the document: a node is appended to a parent, and a class is added to the list already there.
document.appendChild(card);
card.appendChild(heading);
card.classList.add("active", "wide");
card.setAttribute("data-state", "ready");

expect("card", `<${card.tagName}> id=${card.id} class=${card.classList.value}`, "<ARTICLE> id=profile class=card active wide");
expect("data-state, set twice", card.getAttribute("data-state"), "ready");
expect("the document's first node", document.firstChild.nodeName, "ARTICLE");
expect("the card's first child", card.firstChild.nodeName, "H1");
expect("the heading's id", Element.downcast(card.firstChild).id, "name");
