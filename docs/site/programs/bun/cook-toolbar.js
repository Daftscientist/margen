// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const html = "<nav><button>Open</button><button>Save</button></nav>";
const { document } = new Window({ html });
const log = [];

document.querySelector("nav").addEventListener("click", (event) => {
  log.push(event.target.textContent);
});

for (const button of document.querySelectorAll("button")) {
  button.click();
}
console.log(log.join(" > "));
