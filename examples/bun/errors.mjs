// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Handle errors.
//
// A failing call throws the web's error: DomException is the base class, with a subclass per name
// (InvalidCharacterError), the legacy code, the web's name and a message that says what went wrong. The web's
// TypeError is JavaScript's own TypeError. Nothing that is merely absent is an error: an attribute that is not there is
// null.
//
// Run it with `sh examples/bun/run.sh LIBRARY`.

import { DomException, InvalidCharacterError, Layout, Window } from "margen";
import { expect } from "./common.mjs";

// The name of the error a call throws; a call that does not fail is a mistake in this example.
function errorName(call) {
  try {
    call();
  } catch (error) {
    return error.name;
  }
  throw new Error("the call was expected to fail");
}

const window = new Window();
const document = window.document;
const card = document.createElement("article");
const heading = document.createElement("h1");
card.appendChild(heading);

// Absent is not an error.
expect('getAttribute("missing")', card.getAttribute("missing"), null);

// These are errors, each with the name a browser gives it.
expect('createElement("not a name")', errorName(() => document.createElement("not a name")), "InvalidCharacterError");
expect("appending the card to its own heading", errorName(() => heading.appendChild(card)), "HierarchyRequestError");

// The subclass can be caught on its own, and the base class catches all of them.
try {
  document.createElement("not a name");
} catch (error) {
  expect("an InvalidCharacterError is a DomException", `${error instanceof InvalidCharacterError} ${error instanceof DomException}`, "true true");
  expect("and has the legacy code", String(error.code), "5");
}

// A setting the window refuses is refused when it is made, with the error of the web for it.
expect('a colour scheme of "sepia"', errorName(() => new Window({ colorScheme: "sepia" })), "TypeError");
// Layout works from computed styles, so a window that lists it must list Style too.
expect(
  "the Layout engine without the Style engine",
  errorName(() => new Window({ engines: [new Layout()] })),
  "NotSupportedError",
);
