// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const html = "<feed><entry><title>Lemons are back</title></entry></feed>";
const { document } = new Window({ html, contentType: "application/xml" });

const path = [];
for (let node = document.firstChild; node; node = node.firstChild) {
  path.push(node.nodeName);
}
console.log(path.join(" > "));
