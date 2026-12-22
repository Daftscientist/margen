// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { DomException, InvalidCharacterError, Window } from "margen";

const { document } = new Window();

try {
  document.createElement("not a name");
} catch (error) {
  console.log(error instanceof InvalidCharacterError, error.name, error.code);
}

const card = document.createElement("article");
const title = document.createElement("h2");
card.appendChild(title);

try {
  title.appendChild(card);
} catch (error) {
  console.log(error instanceof DomException, error.name);
}
