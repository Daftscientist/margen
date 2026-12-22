// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Element, Window } from "margen";

const html = await Bun.file("invoice.html").text();
const { document } = new Window({ html });
const page = Element.downcast(document.firstChild);

console.log(page.getAttribute("lang"), page.getAttribute("data-number"));
