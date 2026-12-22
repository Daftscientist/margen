// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { runAsync, Window } from "margen";

const { document } = new Window();

// One call.
const basket = await document.createElementAsync("ul");
await basket.setAttributeAsync("title", "Fruit");

// Several calls in one turn.
const items = await runAsync(() =>
  ["lemon", "plum"].map((name) => {
    const item = document.createElement("li");
    item.id = name;
    return basket.appendChild(item);
  }),
);
console.log(basket.getAttribute("title"), items.length);
