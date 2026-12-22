// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Element, Window } from "margen";

const { document } = new Window();

const card = document.createElement("article");
card.id = "ada";
card.classList.add("card", "wide");

card.appendChild(document.createElement("h2"));
document.appendChild(card);

const root = Element.downcast(document.firstChild);
console.log(root.tagName, root.id, root.classList.value);
console.log(root.firstChild.nodeName);
