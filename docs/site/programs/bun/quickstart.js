// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Element, Window } from "margen";

const window = new Window({ html: "<html lang=en><h1>Hello</h1></html>" });
const page = Element.downcast(window.document.firstChild);

page.classList.add("dark");
page.setAttribute("data-ready", "yes");

console.log(page.tagName, page.getAttribute("lang"));
console.log(page.classList.value, page.getAttribute("data-ready"));
