// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Event, Window } from "margen";

const button = new Window().document.createElement("button");

const next = (target, type) =>
  new Promise((resolve) => target.addEventListener(type, resolve, { once: true }));

setTimeout(() => button.dispatchEvent(new Event("click")), 10);

console.log("waiting");
const event = await next(button, "click");
console.log(event.type);
