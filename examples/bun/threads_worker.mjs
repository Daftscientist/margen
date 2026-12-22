// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The worker of threads.mjs: another thread, with a window of its own.

import { Window } from "margen";

self.onmessage = (event) => {
  const window = new Window();
  const note = window.document.createElement("p");
  note.setAttribute("data-title", event.data.title);
  postMessage(note.getAttribute("data-title").split(/\s+/).filter(Boolean).length);
};
