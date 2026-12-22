// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const { document } = new Window();
const card = document.createElement("article");
document.appendChild(card);

console.log(document.firstChild === card);
console.log(document.firstChild.equals(card));
