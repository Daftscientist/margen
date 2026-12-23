// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const { document } = new Window({
  html: `
<ul id=basket>
  <li class=fruit>Lemon</li>
  <li class=fruit>Plum</li>
  <li>Bread</li>
</ul>`,
});

const first = document.querySelector(".fruit");
console.log(first.textContent);

for (const item of document.querySelectorAll("#basket .fruit")) {
  console.log("-", item.textContent);
}

console.log(first.closest("ul").id);
console.log(document.querySelector("table"));
