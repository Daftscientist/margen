// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { MutationObserver, Window } from "margen";

const window = new Window({ html: "<ul><li>Lemon</li></ul>" });
const list = window.document.querySelector("ul");

const observer = new MutationObserver(window.document, (changes) => {
  for (const change of changes) {
    console.log(change.target.tagName, "lost", change.removedNodes[0].textContent);
  }
});
observer.observe(list, { childList: true });

list.firstChild.remove();
window.runTasks(); // calls the function
