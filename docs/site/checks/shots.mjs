// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Pictures of a built site, to look at before a change goes in:
//
//     node docs/site/checks/shots.mjs target/margen-docs target/shots [page...]
//
// Writes <page>-<width>-<theme>.png for each page at 1280 and 390 pixels, in light and in dark.

import { mkdir, writeFile } from "node:fs/promises";
import { join } from "node:path";
import { openBrowser, serve } from "./browser.mjs";

const [folder, out, ...asked] = process.argv.slice(2);
const languages = ["python", "bun", "rust", "cpp", "c"];
const pages = asked.length ? asked : ["index", "learn/pipeline", ...languages.flatMap((l) => [`${l}/index`, `${l}/quickstart`]), "python/reference/Element", "status"];
const full = process.env.FULL !== "0";

const site = await serve(folder);
const browser = await openBrowser();
const tab = await browser.openTab();
await mkdir(out, { recursive: true });
for (const [width, height] of [[1280, 900], [390, 844]]) {
  await tab.size(width, height);
  for (const theme of ["light", "dark"]) {
    // Reduced motion shows every page in its final state.
    await tab.prefer({ "prefers-color-scheme": theme, "prefers-reduced-motion": "reduce" });
    for (const page of pages) {
      await tab.go(`${site.url}${page}.html`);
      await tab.run("document.fonts.ready.then(() => new Promise((done) => setTimeout(done, 250)))");
      await writeFile(join(out, `${page.replaceAll("/", "-")}-${width}-${theme}.png`), await tab.picture(full));
    }
  }
}
await browser.close();
site.close();
