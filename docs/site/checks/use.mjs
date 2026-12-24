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
  await tab.until("!document.querySelector('.drawer').open && !!document.querySelector('.columns > #site-menu')");
});

await visit("the cross closes the menu, and so does the page you are on, which stays as it is", PHONE, "python/change.html", async (tab) => {
  await tab.run("window.same = true");
  for (const way of [".drawer .close", ".drawer .pages [aria-current]", ".drawer .languages [aria-current]"]) {
    await tab.click(".thumb [data-open=menu]");
    await tab.until("document.querySelector('.drawer').open");
    await tab.click(way);
    await tab.until("!document.querySelector('.drawer').open");
  }
  assert.ok(await tab.run("window.same"), "the page was not loaded again");
});

await visit("the languages open as a low sheet at the bottom edge", PHONE, "python/change.html", async (tab) => {
  assert.equal(await tab.run("document.querySelector('.thumb [data-open=languages]').ariaLabel"), "Language: Python");
  await tab.click(".thumb [data-open=languages]");
  await tab.until("document.querySelector('.drawer').open");
  const { height, bottom } = await tab.run("(({ height, bottom }) => ({ height, bottom }))(document.querySelector('.drawer').getBoundingClientRect())");
  assert.ok(height < 160 && Math.abs(bottom - PHONE[1]) < 1, `${height} high, ending at ${bottom}`);
});

await visit("the search in the menu opens the search", PHONE, "c/index.html", async (tab) => {
  await tab.click(".thumb [data-open=menu]");
  await tab.click(".drawer .find");
  await tab.until("document.querySelector('#site-search').open && !document.querySelector('.drawer').open");
});

await visit("another language is two taps away and keeps the member", PHONE, "rust/reference/Element.html#getAttribute", async (tab) => {
  await tab.click(".thumb [data-open=languages]");
  await tab.click(".drawer .languages [data-lang=c]");
  await at(tab, "/c/reference/Element.html");
  assert.equal(await tab.run("location.hash"), "#getAttribute");
});

await visit("another language keeps the place you scrolled to", DESK, "rust/reference/Element.html", async (tab) => {
  await tab.run("document.getElementById('setAttribute').scrollIntoView()");
  await tab.click(".languages [data-lang=cpp]");
  await at(tab, "/cpp/reference/Element.html");
  assert.equal(await tab.run("location.hash"), "#setAttribute");
});

await visit("a member that the other language lacks is named, with the way to the status page", PHONE, "bun/reference/Window.html#batch", async (tab) => {
  assert.equal(await tab.run("document.querySelector('.lacks').textContent"), "batch is not in Bun yet.");
  assert.equal(await tab.run("location.hash"), "");
  await tab.click(".lacks a");
  await at(tab, "/status.html");
});

await visit("a page the other language lacks leads to its home", DESK, "rust/pictures.html", async (tab) => {
  assert.ok(await tab.run("document.querySelector('.languages [data-lang=python]').matches('.away')"), "its tile says so");
  await tab.click(".languages [data-lang=python]");
  await at(tab, "/python/index.html");
  await tab.until("document.querySelector('.lacks')?.textContent.startsWith('Python has no page “Make a picture”')");
  await tab.go(`${site.url}python/index.html`);
  assert.equal(await tab.run("document.querySelector('.lacks')"), null, "it is said once");
});

await visit("the cross stays in sight while the menu scrolls", PHONE, "rust/reference/Element.html", async (tab) => {
  await tab.click(".thumb [data-open=menu]");
  await tab.until("document.querySelector('.drawer').open");
  await tab.run("document.querySelector('.drawer').scrollTop = 9999");
  assert.ok(await tab.run("(({ top }) => top >= 0 && top < 40)(document.querySelector('.drawer .close').getBoundingClientRect())"));
  await tab.click(".drawer .close");
  await tab.until("!document.querySelector('.drawer').open && !!document.querySelector('.columns > #site-menu')");
});

await visit("a type in a signature leads to its page", PHONE, "python/reference/EventTarget.html#dispatchEvent", async (tab) => {
  await tab.click("#dispatchEvent .sig a");
  await at(tab, "/python/reference/Event.html");
});

for (const [language, query, address] of [["python", "get_attribute", "getAttribute"], ["python", "getAttribute", "getAttribute"], ["c", "margen_element_get_attribute", "getAttribute"], ["cpp", "querySelector", "querySelector"], ["bun", "classList", "classList"], ["rust", "query selector all", "querySelectorAll"], ["rust", "Element.id", "id"], ["cpp", "DOMTokenList::remove", "remove"]]) {
  await visit(`the ${language} search finds ${query}`, DESK, `${language}/index.html`, async (tab) => {
    await tab.key("/", "Slash", 191);
    await tab.until("document.querySelector('#search-hits a')");
    await type(tab, query);
    await tab.until(`document.querySelector('#search-hits a').hash === "#${address}"`);
    await tab.key("Enter", "Enter", 13);
    await tab.until(`location.hash === "#${address}"`);
    assert.ok(await tab.run(`location.pathname.includes("/${language}/reference/")`));
  });
}

for (const [language, query, title] of [["python", "ModuleNotFoundError", "Install"], ["cpp", "find_package", "CMake"], ["rust", "getBoundingClientRect", "get_bounding_client_rect"], ["rust", "flex", "Measure boxes"], ["c", "margen_str", "margen_str"], ["c", "margen_last_error_message", "margen_last_error_message"], ["bun", "compile", "One file to ship"], ["python", "libmargen.so: cannot open shared object file: No such file or directory", "Install"], ["python", "add class", "Change a page"], ["c", "margen_element_append_child", "margen_node_append_child"], ["rust", "set_te", "set_text_content"], ["cpp", "text", "text_content"], ["c", "set_text", "margen_node_set_text_content"]]) {
  await visit(`the ${language} search leads from ${query} to ${title}`, PHONE, `${language}/index.html`, async (tab) => {
    await tab.click(".top .find");
    await tab.until("document.querySelector('#search-hits a')");
    await type(tab, query);
    await tab.until(`document.querySelector('#search-hits a b')?.textContent === ${JSON.stringify(title)}`);
  });
}

await visit("the search says what a language does not have yet", DESK, "python/index.html", async (tab) => {
  await tab.key("/", "Slash", 191);
  await tab.until("document.querySelector('#search-hits a')");
  await type(tab, "requestAnimationFrame");
  await tab.until("document.querySelector('#search-hits a span')?.textContent === 'Not in Python yet'");
  await tab.key("Enter", "Enter", 13);
  await at(tab, "/status.html");
  assert.equal(await tab.run("location.hash"), "#what-works-in-each-language");
});

for (const [language, pasted, address] of [["python", 'page.class_list.add("big.red")', "/python/reference/DOMTokenList.html#add"], ["rust", "set_text_content", "/rust/reference/Node.html#textContent"], ["bun", 'new Event("click", { bubbles: true })', "/bun/reference/Event.html"], ["cpp", "DomException", "/cpp/errors.html#the-exception"]]) {
  await visit(`the ${language} search understands ${pasted}`, PHONE, `${language}/index.html`, async (tab) => {
    await tab.click(".top .find");
    await tab.until("document.querySelector('#search-hits a')");
    await type(tab, pasted);
    await tab.until(`document.querySelector('#search-hits a')?.href.endsWith(${JSON.stringify(address)})`);
  });
}

await visit("what you can use comes before what is not there yet", PHONE, "python/index.html", async (tab) => {
  await tab.click(".top .find");
  await tab.until("document.querySelector('#search-hits a')");
  await type(tab, "attribute");
  await tab.until("document.querySelectorAll('#search-hits a.more, #search-hits a span').length > 5 && [...document.querySelectorAll('#search-hits b')].some((e) => e.textContent === 'set_attribute')");
  const kinds = await tab.run("[...document.querySelectorAll('#search-hits a:not(.more) span')].map((e) => e.textContent.startsWith('Not in'))");
  assert.deepEqual(kinds, [...kinds].sort(), "the names that Python lacks stand at the end");
  assert.ok(kinds.filter(Boolean).length <= 2, "and are few");
});

await visit("the search tries again after the connection failed", DESK, "python/index.html", async (tab) => {
  await tab.run("window.real = window.fetch; window.fetch = () => Promise.reject(new Error('offline'))");
  await tab.key("/", "Slash", 191);
  await tab.until("document.querySelector('.said').textContent.startsWith('Search could not load')");
  await tab.run("window.fetch = window.real");
  await type(tab, "classList");
  await tab.until("document.querySelector('#search-hits a')?.hash === '#classList'");
});

await visit("the search says when there is nothing, and Escape and Back work", DESK, "learn/index.html", async (tab) => {
  await tab.key("/", "Slash", 191);
  await tab.until("document.querySelector('#search-hits a')");
  await type(tab, "zzzz");
  await tab.until("document.querySelector('.said').textContent.startsWith('Nothing')");
  assert.ok(await tab.run("document.querySelector('.said a').href.includes('/status.html')"), "it leads to what works");
  await tab.key("Escape", "Escape", 27);
  await tab.until("!document.querySelector('#site-search').open");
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
  assert.equal(await tab.run("[...document.querySelectorAll('.tab .file')].filter((e) => e.checkVisibility({ visibilityProperty: true })).map((e) => e.textContent).join()"), "demo.rs");
  assert.ok(await tab.run("document.querySelector('.g1 h3 a').href.endsWith('/rust/quickstart.html')"));
  assert.ok(await tab.run("document.querySelector('.im a:last-child').href.endsWith('/c/quickstart.html')"), "each logo has its own quickstart");
  await tab.go(`${site.url}index.html`);
  assert.equal(await tab.run("[...document.querySelectorAll('.tab .file')].filter((e) => e.checkVisibility({ visibilityProperty: true })).map((e) => e.textContent).join()"), "demo.rs");
});

await visit("the slider moves with its words and its keys, and gives way to the search", DESK, "index.html", async (tab) => {
  const open = "Number(getComputedStyle(document.querySelector('.sheet')).getPropertyValue('--open'))";
  await tab.click(".pull [data-to='0']");
  await tab.until(`${open} === 0 && document.querySelector('.pull input').value === "0"`);
  await tab.run("document.querySelector('.pull input').focus()");
  await tab.key("ArrowRight", "ArrowRight", 39);
  assert.equal(await tab.run(open), 0.1);
  await tab.key("/", "Slash", 191);
  await tab.until("document.querySelector('#site-search').open");
});

const MOVING = { "prefers-reduced-motion": "no-preference", "prefers-color-scheme": "light" };
for (const [where, size] of [["on a phone", PHONE], ["on a small phone", [320, 568]], ["at a desk", DESK]]) {
  await visit(`the label of the demo says what happens and is in sight ${where}`, size, "index.html", async (tab) => {
    await tab.prefer(MOVING);
    const label = async (words) => {
      await tab.until(`(() => { const chip = document.querySelector('.chip'); return chip.matches('.on') && chip.textContent === ${JSON.stringify(words)} && getComputedStyle(chip).opacity === '1'; })()`);
      await tab.run("document.querySelector('.see').scrollIntoView({ behavior: 'instant' })");
      assert.ok(await tab.run("(() => { const chip = document.querySelector('.chip').getBoundingClientRect(); return chip.top >= document.querySelector('.top').getBoundingClientRect().bottom && chip.bottom <= document.querySelector('.pull').getBoundingClientRect().top; })()"), `“${words}” stands between the bar at the top and the slider`);
    };
    await tab.click("[data-step=draw].ln");
    await label("Boxes and text, drawn by Margen");
    await tab.click("[data-step=add].ln");
    await label("One more button");
    await tab.click(".pull [data-to='0']");
    await tab.click("[data-step=tap].ln");
    await label("Tap the lemon");
    await tab.click(".pull [data-to='1']");
    await tab.until("document.querySelector('.pull input').value === '1'");
    await label("Tap the lemon");
  });
}

await visit("the sheet follows the finger on the slider", PHONE, "index.html", async (tab) => {
  await tab.prefer(MOVING);
  await tab.click(".pull [data-to='1']");
  await tab.until("getComputedStyle(document.querySelector('.sheet')).getPropertyValue('--open') === '1'");
  const { x, y, width } = await tab.run("(({ x, y, width, height }) => ({ x: x + 14, y: y + height / 2, width: width - 28 }))(document.querySelector('.pull input').getBoundingClientRect())");
  const touch = (type, part) => tab.send("Input.dispatchTouchEvent", { type, touchPoints: part === undefined ? [] : [{ x: x + width * part, y }] });
  await touch("touchStart", 1);
  for (let part = 0.95; part > 0.3; part -= 0.05) {
    await touch("touchMove", part);
    const apart = await tab.run("new Promise((done) => requestAnimationFrame(() => done(Math.abs(document.querySelector('.pull input').value - getComputedStyle(document.querySelector('.sheet')).getPropertyValue('--open')))))");
    assert.ok(apart < 0.05, `the sheet is ${apart} behind`);
  }
  await touch("touchEnd");
  assert.ok(await tab.run("Number(document.querySelector('.pull input').value) < 0.6"), "the slider moved");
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

await visit("an address with the name as Rust writes it leads to the member", PHONE, "rust/reference/Element.html#query_selector", async (tab) => {
  await tab.until("location.hash === '#querySelector'");
  await tab.until("Math.abs(document.getElementById('querySelector').getBoundingClientRect().top) < 200");
});

await visit("the language you chose stays on the pages that have none", PHONE, "python/index.html", async (tab) => {
  await tab.click(".thumb [data-open=languages]");
  await tab.click(".drawer .languages [data-lang=cpp]");
  await at(tab, "/cpp/index.html");
  await tab.until("localStorage.getItem('margen-language') === 'cpp'");
  await tab.go(`${site.url}learn/threads.html`);
  assert.equal(await tab.run("document.querySelector('.thumb [data-open=languages]').innerText.trim()"), "C++");
  await tab.click(".thumb [data-open=languages]");
  await tab.click(".drawer .languages [data-lang=cpp]");
  await at(tab, "/cpp/threads.html");
});

await visit("Enter pressed before the search has loaded opens the first answer", DESK, "python/index.html", async (tab) => {
  await tab.run("window.real = window.fetch; window.fetch = async (...ask) => { await new Promise((done) => setTimeout(done, 600)); return window.real(...ask); }");
  await tab.key("/", "Slash", 191);
  await tab.until("document.querySelector('#site-search').open");
  await type(tab, "classList");
  await tab.key("Enter", "Enter", 13);
  await at(tab, "/python/reference/Element.html");
  assert.equal(await tab.run("location.hash"), "#classList");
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
