// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Event, Window } from "margen";

const worker = new Worker(new URL("./worker-worker.js", import.meta.url).href);
const answer = new Promise((resolve) => {
  worker.onmessage = (message) => resolve(message.data);
});
worker.postMessage(["lemon", "plum"]);

// This thread goes on with a page of its own.
const button = new Window().document.createElement("button");
button.dispatchEvent(new Event("click"));

console.log(await answer);
worker.terminate();
