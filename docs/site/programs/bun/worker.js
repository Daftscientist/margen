// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const worker = new Worker(new URL("./worker-worker.js", import.meta.url).href);
const answer = new Promise((resolve) => {
  worker.onmessage = (message) => resolve(message.data);
});
worker.postMessage("<h1>Lemons</h1>");

// This thread goes on with a page of its own.
const { document } = new Window({ html: "<h1>Plums</h1>" });
console.log(document.querySelector("h1").textContent);

console.log(await answer);
worker.terminate();
