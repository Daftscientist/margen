// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";
import { Layout } from "margen/boxlayout";
import { Style } from "margen/cssstyle";

const html = `<!doctype html>
<style>body { margin: 20px } div { width: 50%; padding: 10px; height: 40px }</style>
<div>Lemon</div>`;

const window = new Window({ html, width: 800, engines: [new Style(), new Layout()] });
const div = window.document.querySelector("div");
const box = div.getBoundingClientRect();
console.log("at", box.x, box.y);
console.log(box.width, "by", box.height);

div.style.width = "100px";
console.log("now", div.offsetWidth, "wide");
