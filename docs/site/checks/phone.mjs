// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Every page of a built site must fit a phone:
//
//     node docs/site/checks/phone.mjs target/margen-docs [width...]
//
// Fails if a page or an open dialog is wider than its room, if something sticks out of it, if a page asks for a file that is not there or
// throws an error, or, up to 960 pixels, where the menu is a drawer, if a button or a link of the menu is too small for a
// thumb. The default width is 390 pixels.

import { readdir } from "node:fs/promises";
import { openBrowser, serve } from "./browser.mjs";

const [folder, ...asked] = process.argv.slice(2);
const widths = asked.length ? asked.map(Number) : [390];
const THUMB = 44;

/** Runs in the page: what is wrong with it. */
function look(thumb) {
  const problems = [];
  const name = (e) => `<${e.tagName.toLowerCase()}${e.className && typeof e.className === "string" ? ` class="${e.className}"` : ""}> ${(e.textContent || e.ariaLabel || "").trim().slice(0, 40)}`;
  const screen = document.documentElement.clientWidth;
  if (document.documentElement.scrollWidth > screen) problems.push(`the page is ${document.documentElement.scrollWidth} pixels wide on a screen of ${screen}`);
  const cuts = (e) => { for (let p = e.parentElement; p; p = p.parentElement) if (/auto|scroll|hidden|clip/.test(getComputedStyle(p).overflowX) && p !== document.body && p !== document.documentElement) return true; return false; };
  for (const e of document.body.querySelectorAll("*")) {
    if (!e.checkVisibility({ visibilityProperty: true, opacityProperty: true }) || e.closest("svg") || e.closest(".skip")) continue;
    const box = e.getBoundingClientRect();
    if (box.width && (box.right > screen + 1 || box.left < -1) && !cuts(e)) problems.push(`sticks out of the screen: ${name(e)}`);
    // A link inside a sentence is as tall as its line; everything else is for a thumb.
    const inText = e.matches(".sig a, article :is(p, li, td, dd, h1, h2, h3) a:not(.cards a, .go-first), .short a, .foot p a");
    if (e.matches("a, button, summary, input") && !inText && (box.height < thumb - 0.5 || box.width < thumb - 0.5)) problems.push(`${Math.round(box.width)} by ${Math.round(box.height)} is too small for a thumb: ${name(e)}`);
    if (e.matches("pre") && e.scrollWidth > e.clientWidth && !/auto|scroll/.test(getComputedStyle(e).overflowX)) problems.push(`code that cannot be scrolled: ${name(e)}`);
  }
  return problems;
}

/** Runs in the page: what is wrong with a dialog that is open. */
function lookInside() {
  const dialog = document.querySelector("dialog[open]");
  const box = dialog.getBoundingClientRect();
  const problems = [];
  if (dialog.scrollWidth > dialog.clientWidth) problems.push(`the open ${dialog.ariaLabel} is ${dialog.scrollWidth} pixels wide in a box of ${dialog.clientWidth}`);
  if (box.left < 0 || box.right > innerWidth) problems.push(`the open ${dialog.ariaLabel} sticks out of the screen`);
  return problems;
}

const pages = (await readdir(folder, { recursive: true })).filter((p) => p.endsWith(".html")).sort();
const site = await serve(folder);
const browser = await openBrowser();
let failed = 0;
// A few pages at a time: there are hundreds.
const queue = widths.flatMap((width) => pages.map((page) => [width, page]));
await Promise.all(Array.from({ length: 6 }, async () => {
  const tab = await browser.openTab();
  await tab.prefer({ "prefers-reduced-motion": "reduce" });
  for (let next = queue.shift(); next; next = queue.shift()) {
    const [width, page] = next;
    await tab.size(width, 844);
    await tab.go(site.url + page);
    const problems = [...await tab.run(`(${look})(${width <= 960 ? THUMB : 0})`), ...tab.errors.splice(0).map((e) => `error: ${e}`)];
    if (problems.length) {
      failed += 1;
      console.log(`${page} at ${width} pixels:\n  ${[...new Set(problems)].slice(0, 8).join("\n  ")}`);
    }
  }
}));
// The search and the menu, each open, in every language, also on the smallest phones.
const tab = await browser.openTab();
await tab.prefer({ "prefers-reduced-motion": "reduce" });
for (const width of new Set([...widths, 320, 360, 390].filter((w) => w <= 960))) {
  for (const page of ["index", "python/index", "bun/index", "rust/index", "cpp/index", "c/index"]) {
    await tab.size(width, 844);
    await tab.go(`${site.url}${page}.html`);
    const problems = [];
    await tab.click(".top .find");
    await tab.until("document.querySelector('.hits a')");
    problems.push(...await tab.run(`(${lookInside})()`));
    await tab.run("document.querySelector('#site-search').close()");
    for (const what of page === "index" ? [] : ["menu", "languages"]) {
      await tab.click(`.thumb [data-open=${what}]`);
      problems.push(...await tab.run(`(${lookInside})()`));
      await tab.run("document.querySelector('.drawer').close()");
    }
    if (problems.length) { failed += 1; console.log(`${page}.html at ${width} pixels:\n  ${problems.join("\n  ")}`); }
  }
}
await browser.close();
site.close();
for (const path of new Set(site.missing.filter((p) => !p.endsWith("favicon.ico")))) { failed += 1; console.log(`a page asks for ${path}, which is not there`); }
console.log(failed ? `${failed} pages need work` : `${pages.length} pages fit ${widths.join(" and ")} pixels`);
process.exitCode = failed ? 1 : 0;
