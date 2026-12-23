// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Element, Window } from "margen";

const html =
  "<html lang=en><h1>Hi</h1>";
const window = new Window({ html });
const page = Element.downcast(
  window.document.firstChild,
);

page.classList.add("dark");
page.setAttribute("lang", "fr");

console.log(page.tagName);
console.log(page.classList.value);
console.log(page.getAttribute("lang"));
