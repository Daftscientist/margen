// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Element, Event, Window } from "margen";

const { document } = new Window();
const toolbar = document.createElement("nav");
const log = [];

for (const name of ["open", "save", "print"]) {
  const button = document.createElement("button");
  button.id = name;
  button.addEventListener("click", (event) => {
    log.push(Element.downcast(event.currentTarget).id);
  });
  toolbar.appendChild(button);
  button.dispatchEvent(new Event("click"));
}

console.log(log.join(" > "));
