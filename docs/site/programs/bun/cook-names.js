// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const { document } = new Window();

function isTagName(name) {
  try {
    return Boolean(document.createElement(name));
  } catch {
    return false;
  }
}

for (const name of ["user-card", "h1", "2-cards", "user card"]) {
  console.log(`${name}: ${isTagName(name)}`);
}
