// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

self.onmessage = (message) => {
  // A worker opens its own window.
  const { document } = new Window({ html: message.data });
  postMessage(document.querySelector("h1").textContent);
};
