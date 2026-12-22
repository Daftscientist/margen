// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Element, Window } from "margen";

const worker = new Worker(new URL("./worker-worker.js", import.meta.url).href);
const names = ["lemon", "orange", "plum"];

const longest = await new Promise((resolve) => {
  worker.onmessage = (message) => resolve(message.data);
  worker.postMessage(names);
});
worker.terminate();

const { document } = new Window({ html: "<html></html>" });
const page = Element.downcast(document.firstChild);
page.setAttribute("data-longest", longest);
console.log(page.getAttribute("data-longest"));
