// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { DOMException, Window } from "margen";

const { document } = new Window({ html: "<ul><li>Lemon</li></ul>" });

try {
  document.querySelector("li[");
} catch (error) {
  console.log(error.name, error.code);
}

const list = document.querySelector("ul");
try {
  list.firstChild.append(list);
} catch (error) {
  console.log(error instanceof DOMException, error.name);
}
