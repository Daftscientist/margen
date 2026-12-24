// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const html = "<a href=/fruit>Fruit</a> <a href=lemon>Lemon</a> <a>No link</a>";
const { document } = new Window({ html, baseURL: "https://example.com/shop/" });

for (const link of document.querySelectorAll("a[href]")) {
  console.log(link.href);
}
