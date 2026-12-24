// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const html = "<p onclick=steal()>Nice <b>lemons</b><script>steal()</script></p>";
const { body } = new Window({ html }).document;

for (const element of body.querySelectorAll("script, style, iframe")) {
  element.remove();
}
for (const element of body.querySelectorAll("*")) {
  for (const name of ["onclick", "onload", "onerror", "style"]) {
    element.removeAttribute(name);
  }
}
console.log(body.innerHTML);
