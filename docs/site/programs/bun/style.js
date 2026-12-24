// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";
import { Style } from "margen/cssstyle";

const html = `
<style>
  p { color: teal; width: 50vw; margin-left: 2em }
  @media (prefers-color-scheme: dark) { p { color: gold } }
</style>
<p>Lemon</p>`;

for (const colorScheme of ["light", "dark"]) {
  const window = new Window({ html, width: 800, colorScheme, engines: [new Style()] });
  const style = window.getComputedStyle(window.document.querySelector("p"));
  console.log(colorScheme, style.color, style.width, style.marginLeft);
}
