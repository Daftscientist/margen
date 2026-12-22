// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Element, Event, Window } from "margen";

const { document } = new Window();
const form = document.createElement("form");
const button = document.createElement("button");
form.appendChild(button);

form.addEventListener("click", (event) => {
  console.log("heard by", Element.downcast(event.currentTarget).tagName);
});

button.dispatchEvent(new Event("click", { bubbles: true }));
button.dispatchEvent(new Event("click"));
console.log("done");
