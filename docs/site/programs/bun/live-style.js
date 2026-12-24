// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";
import { Style } from "margen/cssstyle";

const html = "<style>.sale { color: red }</style><p>Lemon</p>";
const window = new Window({ html, engines: [new Style()] });
const p = window.document.querySelector("p");
const style = window.getComputedStyle(p);
console.log(style.color);

p.classList.add("sale");
console.log(style.color);

p.style.color = "blue";
console.log(style.color);
