// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const button = new Window().document.createElement("button");

button.setAttribute("aria-label", "Close");
button.setAttribute("disabled", "");

console.log(button.getAttribute("aria-label"));
console.log(JSON.stringify(button.getAttribute("disabled")));
console.log(button.getAttribute("title"));
