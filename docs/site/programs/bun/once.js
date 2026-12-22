// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Event, Window } from "margen";

const button = new Window().document.createElement("button");
let clicks = 0;

button.addEventListener("click", () => clicks++, { once: true });

button.dispatchEvent(new Event("click"));
button.dispatchEvent(new Event("click"));
console.log(clicks);
