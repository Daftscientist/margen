// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Element, Window } from "margen";

const html = "<html lang=pt class='docs wide'><p>Olá</p></html>";
const { document } = new Window({ html });
const page = Element.downcast(document.firstChild);

console.log(page.tagName);
console.log(page.getAttribute("lang"));
console.log(page.getAttribute("title"));
console.log(page.classList.value, page.classList.length);
