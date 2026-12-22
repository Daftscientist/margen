// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The thread rules: one thread owns the document, and other threads get plain data.
//
// The thread that loads the library and makes the first Window is the document thread: here, the main thread. The
// library does no locking, so every call on every object of that document is made there, and the library calls your
// listeners there too, from inside your own call. A Worker is another thread: it cannot make a window, and what it
// works on is plain values (strings, numbers) that the main thread posts to it and takes back.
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

// This thread makes the first window, so it is the document thread from here on.
const window = new Window();
const document = window.document;
const card = document.createElement("article");
card.setAttribute("data-title", "Ada Lovelace");
document.appendChild(card);

// A listener runs on the document thread, synchronously, inside the call that dispatches the event.
let ran = false;
const listener = new EventListener(() => {
  ran = true;
});
card.addEventListener("profile-viewed", listener);
expect("before dispatchEvent, the listener has not run", ran, false);
card.dispatchEvent(new Event("profile-viewed"));
// dispatchEvent has returned, and the listener has already run.
expect("the listener ran inside dispatchEvent", ran, true);

// Another thread cannot use the library: it belongs to this one. The worker's attempt to load it fails with an Error
// (not a DomException: no call reached the engine). The rest of the message points at the rules in docs/BINDINGS.md.
const refused = await askWorker({ task: "make-a-window" });
expect("a window made in a worker", refused.split(" (")[0], "Margen can be used from one thread only");

// What a worker can do: take a plain value, work on it, and hand a plain value back. The main thread reads the text
// out, the worker counts, and the main thread writes the result in.
const words = await askWorker({ task: "count-words", text: card.getAttribute("data-title") });
expect("a worker counted the words in the title", String(words), "2");
card.setAttribute("data-words", String(words));
expect("data-words, written on the document thread", card.getAttribute("data-words"), "2");
