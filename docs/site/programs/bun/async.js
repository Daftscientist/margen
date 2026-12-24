// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { runAsync, Window } from "margen";

const { document } = new Window({ html: "<h1>Fruit</h1><ul></ul>" });

// One call.
const title = await document.querySelectorAsync("h1");

// Several calls in one turn.
const basket = await runAsync(() => {
  const list = document.querySelector("ul");
  for (const name of ["Lemon", "Plum"]) {
    const item = document.createElement("li");
    item.textContent = name;
    list.append(item);
  }
  return list;
});
console.log(title.textContent, basket.childElementCount);
