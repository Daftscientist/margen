// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const { document } = new Window({ html: "<main></main>" });
const main = document.querySelector("main");

main.innerHTML = "<h1>Lemons<p>Back in stock";
console.log(main.innerHTML);
