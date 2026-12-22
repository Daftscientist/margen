// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Element, Window } from "margen";

const server = Bun.serve({
  port: 0,
  async fetch(request) {
    const { document } = new Window({ html: await request.text() });
    const page = Element.downcast(document.firstChild);
    return Response.json({ language: page.getAttribute("lang") });
  },
});

const reply = await fetch(server.url, { method: "POST", body: "<html lang=pt></html>" });
console.log(await reply.json());
server.stop();
