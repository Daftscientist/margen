// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { CSSStyleRule, Window } from "margen";
import { Style } from "margen/cssstyle";

const html = `
<style>h1 { color: teal } .old { color: red } p a { color: blue }</style>
<h1>Lemons</h1><p>Fresh.</p>`;
const { document } = new Window({ html, engines: [new Style()] });

for (const rule of document.styleSheets[0].cssRules) {
  if (rule instanceof CSSStyleRule && !document.querySelector(rule.selectorText)) {
    console.log("unused:", rule.selectorText);
  }
}
