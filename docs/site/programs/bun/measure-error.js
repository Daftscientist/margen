// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";
import { Layout } from "margen/boxlayout";
import { Style } from "margen/cssstyle";

const window = new Window({
  html: "<!doctype html><div style='content-visibility: auto'>Lemon</div>",
  engines: [new Style(), new Layout()],
});
try {
  window.document.querySelector("div").getBoundingClientRect();
} catch (error) {
  console.log(error.name, error.message);
}
