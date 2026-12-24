// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { MutationObserver, Window } from "margen";

const { document } = new Window({ html: "<ul><li>Lemon</li></ul>" });
const list = document.querySelector("ul");

const observer = new MutationObserver(document, () => {});
observer.observe(list, { childList: true });

list.firstChild.remove();
for (const change of observer.takeRecords()) {
  console.log(change.target.tagName, "lost", change.removedNodes[0].textContent);
}
