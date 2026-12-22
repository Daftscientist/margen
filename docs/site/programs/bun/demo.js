// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { $ } from "bun";
import { Element, Event, Window } from "margen";

const html = await Bun.file("shop.html").text();

function sellOut(event) {
  Element.downcast(event.currentTarget).classList.add("sold");
}

// [step open]
const window = new Window({ html });
// [step draw]
await $`html-to-png --scale 2 shop.html shop.png`;
// [step add]
const lemon = window.document.createElement("button");
// [step tap]
lemon.addEventListener("click", sellOut);
// [step end]

lemon.id = "lemon";
window.document.firstChild.appendChild(lemon);
lemon.dispatchEvent(new Event("click"));
console.log(lemon.id, lemon.classList.value);
