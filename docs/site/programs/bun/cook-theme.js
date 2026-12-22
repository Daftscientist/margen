// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Element, Window } from "margen";

function themed(html, theme) {
  const { document } = new Window({ html, colorScheme: theme });
  const page = Element.downcast(document.firstChild);
  page.classList.add(`theme-${theme}`);
  return page;
}

for (const theme of ["light", "dark"]) {
  console.log(themed("<html class=docs></html>", theme).classList.value);
}
