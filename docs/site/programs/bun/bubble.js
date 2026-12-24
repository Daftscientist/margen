// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Event, Window } from "margen";

const { document } = new Window({ html: "<form><button>Buy</button></form>" });
const button = document.querySelector("button");

document.querySelector("form").addEventListener("order", (event) => {
  console.log("heard by", event.currentTarget.tagName);
});

button.dispatchEvent(new Event("order", { bubbles: true }));
button.dispatchEvent(new Event("order"));
console.log("done");
