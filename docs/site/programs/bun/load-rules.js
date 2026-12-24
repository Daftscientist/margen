// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Load, Window } from "margen";
import { Controls } from "margen/loader";

const answer = () => new Response("h1 { color: seagreen }", { headers: { "content-type": "text/css" } });
const controls = new Controls(answer, {
  allow: [{ host: "*.example.com" }],
  limits: { requests: 50, pageTimeout: 10_000 },
});

const html = `<link rel=stylesheet href="https://cdn.example.com/theme.css">
<link rel=stylesheet href="https://ads.example.org/ad.css">`;
await new Window({ html, engines: [new Load(controls)] }).loaded();

for (const { url, loaded, errorKind } of controls.log) console.log(url, loaded ? "loaded" : errorKind);
