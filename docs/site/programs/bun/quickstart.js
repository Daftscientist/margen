// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";
import { Style } from "margen/cssstyle";

const html = `
  <style>.on { color: red }</style>
  <h1>Hello</h1>`;
const window = new Window({ html, engines: [new Style()] });

const page = window.document;
const title = page.querySelector("h1");
title.textContent = "Hello from Bun";
title.classList.add("on");

const style = window.getComputedStyle(title);
console.log(title.textContent);
console.log(style.color);
