// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Parse HTML and read the document with the web's DOM.
//
// A Window is the one object you create: it parses the page you give it, as a browser would, and from there on
// everything is the standard DOM with exactly the web's names (querySelector, textContent).
//
// Run it with `sh examples/bun/run.sh LIBRARY`.

import { childTags, expect, openPage } from "./common.mjs";

// The content, the settings of a browser window and, here, no engines: the document is only parsed.
const window = openPage();
const { document } = window;
expect("viewport", `${window.innerWidth} x ${window.innerHeight}`, "800 x 600");

// querySelector gives null when nothing matches, and throws only for a selector that is not valid.
expect("title", document.querySelector("title").textContent, "Ada Lovelace");

const card = document.querySelector(".card");
expect("card", `<${card.tagName}> id=${card.id} class=${card.className}`, "<ARTICLE> id=profile class=card");

// Elements are searched like documents are, and textContent joins the text of everything inside.
expect("heading", card.querySelector("h1").textContent, "Ada Lovelace");
expect("paragraph", card.querySelector("p").textContent, "Mathematician and first programmer.");

// An attribute is what the page says; the href property is what the page means, resolved against the base URL. href
// belongs to the <a> element's own interface, and as in a browser the object is already of that class
// (HTMLAnchorElement).
const link = card.querySelector("a");
expect("link text", link.textContent, "Profile");
expect("link attribute href", link.getAttribute("href"), "ada");
expect("link property href", link.href, "https://example.com/users/ada");

// The DOM's lists are iterable: childTags (common.mjs) spreads card.children.
expect("children of the card", childTags(card), "H1, P, A");
