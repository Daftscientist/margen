// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Load, Window } from "margen";
import { Style } from "margen/cssstyle";

const site = "https://example.com/";

function answer(request) {
  const name = request.url.replace(site, "");
  if (name !== "theme.css") return new Response(null, { status: 404 });
  return new Response(Bun.file(name));
}

const html = "<link rel=stylesheet href=theme.css><h1>Hello</h1>";
const window = new Window({ html, baseURL: site, engines: [new Style(), new Load(answer)] });
await window.loaded();

const title = window.document.querySelector("h1");
console.log(window.getComputedStyle(title).color);
