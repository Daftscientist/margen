// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Event, Window } from "margen";

const button = new Window().document.createElement("button");

button.addEventListener("click", (event) => {
  console.log("clicked", event.type);
});

button.dispatchEvent(new Event("click"));
