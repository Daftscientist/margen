// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Parse HTML and read the document with the web's DOM.
//
// A Window is the one object you create: it parses the page you give it, as a browser would, and from there on
// everything is the standard DOM with exactly the web's names (firstChild, classList).
//
// The Bun package binds a first part of the DOM so far (docs/EXAMPLES.md, "What the examples cannot do yet"): there is
// no querySelector or textContent in it yet, so this example reads the parsed tree by walking firstChild from the
// document down, instead of searching it as the Rust, C and C++ examples do.
//
// Run it with `sh examples/bun/run.sh LIBRARY`.

import { Element, Window } from "margen";
import { expect } from "./common.mjs";

// A page whose first node is the <html> element, so that the walk below starts on an element.
const PAGE =
  '<html id="root" lang="en" class="page dark">' +
  "<head><title>Ada Lovelace</title></head>" +
  '<body><article class="card" id="profile"><h1>Ada Lovelace</h1></article></body>' +
  "</html>";

// The content, the settings of a browser window and, here, no engines: the document is only parsed.
const window = new Window({ html: PAGE, baseURL: "https://example.com/users/", width: 800, height: 600 });
const document = window.document;
expect("viewport", `${window.innerWidth} x ${window.innerHeight}`, "800 x 600");

// Every node has a nodeName; an element has more. downcast views a node as an element, and gives null for any other
// kind of node.
const root = Element.downcast(document.firstChild);
expect("the document's first node", `<${root.tagName}> id=${root.id} lang=${root.getAttribute("lang")}`, "<HTML> id=root lang=en");

// An attribute that is not there is null, not an error.
expect("an attribute the page does not have", root.getAttribute("dir"), null);

// classList is a live DOMTokenList.
expect("classes of the root", `${root.classList.value} (${root.classList.length})`, "page dark (2)");

// Walk down the first child of each node: html, its <head>, the <title>, and the text inside it.
const names = [];
for (let node = root; node !== null; node = node.firstChild) names.push(node.nodeName);
expect("first-child chain", names.join(" > "), "HTML > HEAD > TITLE > #text");
expect("the text node has no children", root.firstChild.firstChild.firstChild.hasChildNodes(), false);
