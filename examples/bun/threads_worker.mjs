// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The worker of threads.mjs: another thread, which the library does not belong to.

import { Window } from "margen";

self.onmessage = (event) => {
  const { task, text } = event.data;
  if (task === "make-a-window") {
    // Refused, because the library belongs to the document thread: loading it here fails.
    try {
      new Window();
      postMessage("allowed");
    } catch (error) {
      postMessage(error.message);
    }
  } else if (task === "count-words") {
    // Plain data in, plain data out: the worker never touches the library.
    postMessage(text.split(/\s+/).filter(Boolean).length);
  }
};
