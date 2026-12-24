// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const { document } = new Window({ html: "<button>Buy</button>" });
const button = document.querySelector("button");

button.addEventListener("click", (event) => {
  console.log("clicked", event.target.textContent);
});

button.click();
