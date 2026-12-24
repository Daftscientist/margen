// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Event, Window } from "margen";

const { document } = new Window({ html: "<form></form>" });
const form = document.querySelector("form");
form.addEventListener("submit", (event) => event.preventDefault());

const allowed = form.dispatchEvent(new Event("submit", { cancelable: true }));
console.log("submit allowed:", allowed);
