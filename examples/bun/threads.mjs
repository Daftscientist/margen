// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Threads: the engine runs on a thread of its own, and any JavaScript thread may use the library.
//
// The main thread and every Worker hand their calls to the engine's thread and wait for the result. A listener runs on
// the JavaScript thread whose call dispatched the event. Every operation also has an Async form that returns a promise.
// Objects stay in the thread that made them: a worker makes its own window.
//
// Run it with `sh examples/bun/run.sh LIBRARY`.

import { Event, EventListener, Window } from "margen";
import { expect } from "./common.mjs";

// Posts one message to a new worker (threads_worker.mjs), waits for its answer and stops the worker.
function askWorker(message) {
  return new Promise((resolve, reject) => {
    const worker = new Worker(new URL("./threads_worker.mjs", import.meta.url));
    worker.onmessage = (event) => {
      worker.terminate();
      resolve(event.data);
    };
    worker.onerror = (event) => {
      worker.terminate();
      reject(new Error(event.message));
    };
    worker.postMessage(message);
  });
}

const window = new Window();
const document = window.document;
const card = document.createElement("article");
card.setAttribute("data-title", "Ada Lovelace");
document.appendChild(card);

// A listener runs synchronously, inside the call that dispatches the event.
let ran = false;
const listener = new EventListener(() => {
  ran = true;
});
card.addEventListener("profile-viewed", listener);
expect("before dispatchEvent, the listener has not run", ran, false);
card.dispatchEvent(new Event("profile-viewed"));
// dispatchEvent has returned, and the listener has already run.
expect("the listener ran inside dispatchEvent", ran, true);

// A worker uses the library too, with a window of its own. Plain values cross between the threads.
const words = await askWorker({ title: card.getAttribute("data-title") });
expect("a worker counted the words in the title with its own window", String(words), "2");
card.setAttribute("data-words", String(words));
expect("data-words, written on the main thread", card.getAttribute("data-words"), "2");
