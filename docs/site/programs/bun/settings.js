// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const phone = new Window({
  html: "<h1>Hello</h1>",
  width: 390,
  height: 844,
  devicePixelRatio: 3,
  colorScheme: "dark",
});
console.log(phone.innerWidth, phone.innerHeight, phone.devicePixelRatio);
