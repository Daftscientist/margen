// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// Uses a built site as a visitor would, in a real browser:
//
//     node docs/site/checks/use.mjs target/margen-docs
//
// On a phone and at a desk, with the keyboard, without JavaScript, and from an address that is wrong.

import assert from "node:assert/strict";
import { openBrowser, serve } from "./browser.mjs";

const site = await serve(process.argv[2]);
const browser = await openBrowser();
const PHONE = [390, 844];
const DESK = [1280, 900];
let failed = 0;

/** One visit, in a tab of its own. */
async function visit(what, [width, height], page, use) {
  const tab = await browser.openTab();
  try {
    await tab.size(width, height);
    await tab.prefer({ "prefers-reduced-motion": "reduce", "prefers-color-scheme": "light" });
    await tab.go(site.url + page);
    await tab.run("localStorage.clear()");
    await tab.go(`${site.url}${page.split("#")[0]}?fresh${page.includes("#") ? `#${page.split("#")[1]}` : ""}`);
    await use(tab);
    assert.deepEqual(tab.errors, [], "the page threw an error");
    console.log(`ok    ${what}`);
  } catch (error) {
    failed += 1;
    console.log(`FAIL  ${what}\n      ${error.message.replaceAll("\n", "\n      ")}`);
  }
}
const type = (tab, text) => tab.send("Input.insertText", { text });
const at = (tab, path) => tab.until(`location.pathname.endsWith(${JSON.stringify(path)})`);

await visit("the menu opens under the thumb, shows where you are, and closes with Escape", PHONE, "python/change.html", async (tab) => {
  await tab.click(".thumb [data-open=menu]");
  await tab.until("document.querySelector('.drawer').open");
  assert.equal(await tab.run("document.activeElement.getAttribute('aria-current')"), "page");
  assert.ok(await tab.run("!!document.querySelector('.drawer .find').checkVisibility()"), "the search is in the menu");
  await tab.key("Escape", "Escape", 27);
  await tab.until("!document.querySelector('.drawer').open && !!document.querySelector('.columns > #menu')");
});

await visit("the search in the menu opens the search", PHONE, "c/index.html", async (tab) => {
  await tab.click(".thumb [data-open=menu]");
  await tab.click(".drawer .find");
  await tab.until("document.querySelector('#search').open && !document.querySelector('.drawer').open");
});

await visit("another language is two taps away and keeps the member", PHONE, "rust/reference/Element.html#getAttribute", async (tab) => {
  await tab.click(".thumb [data-open=languages]");
  await tab.click(".drawer .languages [data-lang=c]");
  await at(tab, "/c/reference/Element.html");
  assert.equal(await tab.run("location.hash"), "#getAttribute");
});

await visit("a page the other language lacks leads to its home", DESK, "rust/measure.html", async (tab) => {
  await tab.click(".languages [data-lang=python]");
  await at(tab, "/python/index.html");
});

for (const [language, query, address] of [["python", "get_attribute", "getAttribute"], ["python", "getAttribute", "getAttribute"], ["c", "margen_element_get_attribute", "getAttribute"], ["cpp", "querySelector", "querySelector"], ["bun", "classList", "classList"], ["rust", "query selector all", "querySelectorAll"]]) {
  await visit(`the ${language} search finds ${query}`, DESK, `${language}/index.html`, async (tab) => {
    await tab.key("/", "Slash", 191);
    await tab.until("document.querySelector('#hits a')");
    await type(tab, query);
    await tab.until(`document.querySelector('#hits a').hash === "#${address}"`);
    await tab.key("Enter", "Enter", 13);
    await tab.until(`location.hash === "#${address}"`);
    assert.ok(await tab.run(`location.pathname.includes("/${language}/reference/")`));
  });
}

await visit("the search says when there is nothing, and Escape and Back work", DESK, "learn/index.html", async (tab) => {
  await tab.key("/", "Slash", 191);
  await tab.until("document.querySelector('#hits a')");
  await type(tab, "zzzz");
  await tab.until("document.querySelector('#hits p')?.textContent.startsWith('Nothing')");
  await tab.key("Escape", "Escape", 27);
  await tab.until("!document.querySelector('#search').open");
  await tab.click(".pages li:nth-child(2) a");
  await at(tab, "/learn/pipeline.html");
  await tab.run("history.back()");
  await at(tab, "/learn/index.html");
});

await visit("the copy button copies the program, however often you press it", PHONE, "bun/quickstart.html", async (tab) => {
  await tab.run("navigator.clipboard.writeText = async (text) => { window.copied = text; }");
  for (let n = 0; n < 4; n += 1) await tab.click(".copy");
  await tab.until("document.querySelector('.copy').textContent === 'Copied'");
  assert.equal(await tab.run("window.copied === document.querySelector('.code pre').textContent && window.copied.includes('margen')"), true);
  await tab.until("document.querySelector('.copy').textContent === 'Copy'");
});

await visit("the theme changes, and stays on the next page", DESK, "status.html", async (tab) => {
  const colour = "getComputedStyle(document.body).backgroundColor";
  const light = await tab.run(colour);
  await tab.click(".theme");
  assert.notEqual(await tab.run(colour), light);
  const dark = await tab.run(colour);
  await tab.go(`${site.url}learn/threads.html`);
  assert.equal(await tab.run(colour), dark);
});

for (const [where, size] of [["on a phone", PHONE], ["at a desk", DESK]]) {
  await visit(`the demo of the home page works ${where}`, size, "index.html", async (tab) => {
    const step = "document.querySelector('.stage').dataset.step";
    await tab.click("[data-step=draw].ln");
    assert.equal(await tab.run(step), "draw");
    assert.ok(await tab.run("(async () => { const picture = document.querySelector('.drawn'); await picture.decode(); return picture.naturalWidth > 100; })()"), "the picture Margen drew");
    await tab.click("[data-step=tap].ln");
    await tab.click(".sheet .a");
    assert.equal(await tab.run("document.querySelector('.chip').textContent"), "Sold");
    // Quick presses end in the state of the last one.
    for (const name of ["open", "add", "draw", "tap", "open"]) await tab.click(`[data-step=${name}].ln`);
    assert.equal(await tab.run(step), "open");
  });
}

await visit("a language chosen at home changes the code and every link, and is remembered", PHONE, "index.html", async (tab) => {
  await tab.click(".langs [data-lang=rust]");
  assert.equal(await tab.run("document.querySelector('.tab .file').textContent"), "demo.rs");
  assert.ok(await tab.run("document.querySelector('.go .g1').href.endsWith('/rust/quickstart.html')"));
  await tab.go(`${site.url}index.html`);
  assert.equal(await tab.run("document.querySelector('.tab .file').textContent"), "demo.rs");
});

await visit("the keyboard reaches the page and shows where it is", DESK, "cpp/find.html", async (tab) => {
  await tab.key("Tab", "Tab", 9);
  assert.equal(await tab.run("document.activeElement.className"), "skip");
  assert.ok(await tab.run("document.activeElement.getBoundingClientRect().top >= 0"), "the skip link shows itself");
  for (let n = 0; n < 12; n += 1) {
    await tab.key("Tab", "Tab", 9);
    assert.ok(await tab.run("(() => { const s = getComputedStyle(document.activeElement); return s.outlineStyle !== 'none' && parseFloat(s.outlineWidth) >= 2; })()"), `no ring on ${await tab.run("document.activeElement.outerHTML.slice(0, 80)")}`);
  }
});

await visit("a wrong address shows a page with a way back", PHONE, "python/reference/nothing/here.html", async (tab) => {
  assert.equal(await tab.run("document.querySelector('h1').textContent"), "There is no page here");
  assert.ok(await tab.run("getComputedStyle(document.querySelector('.go-first')).display === 'flex'"), "it has its style");
  await tab.click(".go-first");
  await at(tab, "/margen/index.html");
});

await visit("a link to a folded part opens it", DESK, "c/reference/Element.html#getAttribute", async (tab) => {
  await tab.until("Math.abs(document.getElementById('getAttribute').getBoundingClientRect().top) < 200");
  assert.ok(await tab.run("document.querySelector('#getAttribute .code').checkVisibility()"), "its example shows");
  assert.ok(!await tab.run("document.querySelector('#setAttribute .code').checkVisibility()"), "the others stay folded");
});

// Without JavaScript every page can still be read, and every menu reached.
const plain = await browser.openTab();
await plain.send("Emulation.setScriptExecutionDisabled", { value: true });
await plain.size(...PHONE);
await plain.go(`${site.url}c/quickstart.html`);
const { nodes } = await plain.send("Accessibility.getFullAXTree");
const names = nodes.filter((n) => !n.ignored).map((n) => n.name?.value ?? "");
const lost = ["Quickstart", "Cookbook", "Reference", "Rust"].filter((name) => !names.some((n) => n.includes(name)));
if (lost.length) failed += 1;
console.log(lost.length ? `FAIL  without JavaScript the page has no ${lost.join(", ")}` : "ok    without JavaScript the text, the menu and the languages are there");

await browser.close();
site.close();
console.log(failed ? `${failed} visits went wrong` : "every visit went well");
process.exitCode = failed ? 1 : 0;
