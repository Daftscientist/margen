// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";
import { Style } from "margen/cssstyle";

const html = "<link rel=stylesheet href=theme.css><h1>Hello</h1>";
const window = new Window({ html, engines: [new Style()] });
const { document } = window;

for (const link of document.querySelectorAll("link[rel=stylesheet]")) {
  const style = document.createElement("style");
  style.textContent = await Bun.file(link.getAttribute("href")).text();
  link.replaceWith(style);
}

console.log(window.getComputedStyle(document.querySelector("h1")).color);
