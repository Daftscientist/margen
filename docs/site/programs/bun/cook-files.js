// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

import { Element, Window } from "margen";

const names = ["invoice.html", "shop.html"];
const pages = await Promise.all(names.map((name) => Bun.file(name).text()));

pages.forEach((html, index) => {
  const { document } = new Window({ html });
  const page = Element.downcast(document.firstChild);
  console.log(names[index], page.getAttribute("lang"));
});
