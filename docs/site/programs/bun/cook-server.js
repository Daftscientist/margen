// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Window } from "margen";

const server = Bun.serve({
  port: 0,
  async fetch(request) {
    const { document } = new Window({ html: await request.text() });
    const headings = [...document.querySelectorAll("h1, h2")];
    return Response.json(headings.map((heading) => heading.textContent));
  },
});

const reply = await fetch(server.url, { method: "POST", body: "<h1>Lemons</h1><h2>Fresh</h2>" });
console.log(await reply.json());
server.stop();
