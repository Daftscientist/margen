// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

self.onmessage = (message) => {
  const [longest] = message.data.toSorted((a, b) => b.length - a.length);
  postMessage(longest);
};
