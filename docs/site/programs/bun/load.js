// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { load, Window } from "margen";

load(process.env.MARGEN_LIBRARY ?? "/opt/hello/libmargen.so");

console.log(new Window({ width: 800 }).innerWidth);
