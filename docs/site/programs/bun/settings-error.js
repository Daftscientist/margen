// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

try {
  new Window({ colorScheme: "sepia" });
} catch (error) {
  console.log(error instanceof TypeError);
}
