// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const prices = { Lemon: "0.40", "Plum & lime": "0.30" };

const { document } = new Window({ html: "<table></table>" });
const table = document.querySelector("table");
for (const [name, price] of Object.entries(prices)) {
  const row = table.insertRow();
  row.insertCell().textContent = name;
  row.insertCell().textContent = price;
}
console.log(table.outerHTML);
