// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Event, setCallbackErrorHandler, Window } from "margen";

const button = new Window().document.createElement("button");
setCallbackErrorHandler((error) => console.log("caught:", error.message));

button.addEventListener("click", () => {
  throw new Error("out of lemons");
});
button.addEventListener("click", () => console.log("still runs"));

button.dispatchEvent(new Event("click"));
