// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const { document } = new Window({ html: "<ul><li>Lemon</li></ul>" });
const list = document.querySelector("ul");

const plum = document.createElement("li");
plum.textContent = "Plum";
plum.setAttribute("data-price", "0.30");
list.append(plum);
console.log(plum.getAttribute("data-price"));

document.querySelector("li").remove();
console.log(list.outerHTML);
