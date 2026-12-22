// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Element, Window } from "margen";

const html = '<ul class="fruit"><li>Lemon</li></ul>';
const { document } = new Window({ html, contentType: "application/xml" });
const fruit = Element.downcast(document.firstChild);

const item = document.createElement("li");
item.setAttribute("data-name", "Plum");
const added = Element.downcast(fruit.appendChild(item));

console.log(fruit.classList.value, added.getAttribute("data-name"));
