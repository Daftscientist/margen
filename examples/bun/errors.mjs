// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Handle errors.
//
// A failing call throws the web's error: DOMException is the base class, with a subclass per name
// (InvalidCharacterError), the legacy code, the web's name and a message that says what went wrong. The web's
// TypeError is JavaScript's own TypeError. Nothing that is merely absent is an error: a selector with no match gives null.
//
// Run it with `sh examples/bun/run.sh LIBRARY`.

import assert from "node:assert/strict";
import { DOMException, InvalidCharacterError, Window } from "margen";
import { Layout } from "margen/boxlayout";
import { expect, openPage } from "./common.mjs";

// The error a call throws; a call that does not fail is a mistake in this example.
function errorOf(call) {
  try {
    call();
  } catch (error) {
    return error;
  }
  throw new Error("the call was expected to fail");
}

const window = openPage(); // no engines: no computed styles
const { document } = window;
const card = document.querySelector(".card");
const heading = card.querySelector("h1");

// Absent is not an error.
expect('query_selector(".missing")', document.querySelector(".missing") === null ? "no match, no error" : "found", "no match, no error");

// These are errors, each with the name a browser gives it.
expect('query_selector("!!")', errorOf(() => document.querySelector("!!")).name, "SyntaxError");
expect('create_element("not a name")', errorOf(() => document.createElement("not a name")).name, "InvalidCharacterError");
expect("appending the card to its own heading", errorOf(() => heading.appendChild(card)).name, "HierarchyRequestError");

// Each name has a class of its own, and all of them are DOMExceptions.
const invalid = errorOf(() => document.createElement("not a name"));
assert.ok(invalid instanceof InvalidCharacterError && invalid instanceof DOMException);
assert.equal(invalid.code, 5, "the legacy code of DOMException");

// The window's engines are checked too. This window runs none, so it has no computed styles; the error names what to add.
const unsupported = errorOf(() => window.getComputedStyle(card));
expect("get_computed_style without the Style engine", unsupported.name, "NotSupportedError");
console.log(`  the message says: ${unsupported.message}`);
assert.match(unsupported.message, /MARGEN_ENGINE_STYLE/, "the message names the engine to add");

// A setting the window refuses is refused when it is made, with the error of the web for it.
const refused = errorOf(() => new Window({ colorScheme: "sepia" }));
assert.ok(refused instanceof TypeError, "JavaScript's own TypeError");
expect('a colour scheme of "sepia"', refused.name, "TypeError");
// Layout works from computed styles, so a window that lists it must list Style too.
expect("the Layout engine without the Style engine", errorOf(() => new Window({ engines: [new Layout()] })).name, "NotSupportedError");
