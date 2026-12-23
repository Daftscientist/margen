// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Threads: the engine runs on a thread of its own, and any JavaScript thread may use the library.
//
// The main thread and every Worker hand their calls to the engine's thread and wait for the result. A listener runs on
// the JavaScript thread whose call dispatched the event. JavaScript objects stay in the thread that made them, so a worker
// opens the page in a window of its own, where the other languages' threads share one document.
//
// Run it with `sh examples/bun/run.sh LIBRARY`.

import assert from "node:assert/strict";
import { Event, runAsync } from "margen";
import { expect, openPage } from "./common.mjs";

// Gives one task to a new worker (threads_worker.mjs), waits for its answer and stops the worker.
function askWorker(task) {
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
    worker.postMessage(task);
  });
}

const window = openPage();
const card = window.document.querySelector(".card");

// A listener runs synchronously, inside the call that dispatches the event, on the thread that made that call. What it
// throws does not reach the engine: it goes to setCallbackErrorHandler's handler instead.
let ranOn = null;
card.addEventListener("profile-viewed", () => {
  ranOn = globalThis; // every JavaScript thread has its own
});
assert.equal(ranOn, null, "nothing has happened yet");
card.dispatchEvent(new Event("profile-viewed"));
// dispatchEvent has returned, and the listener has already run.
expect("the listener ran inside dispatch_event, on the thread that dispatched", ranOn === globalThis, true);

// Workers do the same in their own windows. Plain values cross between the threads.
expect("another thread counted the words in the heading and wrote them in", await askWorker("count words"), "2");
expect("a listener dispatched by another thread ran on that thread", await askWorker("dispatch"), true);
expect("a window made on another thread", await askWorker("make a window"), "allowed");

// Many calls in one turn of the event loop, after the promises and timers that are waiting: one promise for all of them.
const count = await runAsync(() => {
  for (let n = 1; n <= 100; n += 1) card.setAttribute("data-count", String(n));
  return card.getAttribute("data-count");
});
expect("data-count after a batch of 100 updates", count, "100");
