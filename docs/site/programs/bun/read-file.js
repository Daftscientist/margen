// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const html = await Bun.file("invoice.html").text();
const { document } = new Window({ html });

for (const price of document.querySelectorAll(".price")) {
  console.log(price.textContent);
}
