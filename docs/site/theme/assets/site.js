// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// What every page does: the theme, the language you last chose, copy buttons, the menu on a phone, and search.
// Every page also works without this script; it only adds to what is there.

const root = document.documentElement.dataset.root;
const one = (selector, from = document) => from.querySelector(selector);
const all = (selector, from = document) => [...from.querySelectorAll(selector)];

const remember = (key, value) => { try { localStorage.setItem(key, value); } catch { /* private windows may refuse */ } };
const recall = (key) => { try { return localStorage.getItem(key); } catch { return null; } };

// --- Theme

const html = document.documentElement;
const isDark = () => (html.dataset.theme ? html.dataset.theme === "dark" : matchMedia("(prefers-color-scheme: dark)").matches);

/** Shows the saved theme, all of the page at once: for two frames nothing may fade. */
function applyTheme() {
  const saved = recall("margen-theme");
  if (saved === (html.dataset.theme ?? null)) return;
  html.classList.add("flip");
  if (saved) html.dataset.theme = saved;
  else delete html.dataset.theme;
  requestAnimationFrame(() => requestAnimationFrame(() => html.classList.remove("flip")));
}
one(".theme").addEventListener("click", () => {
  const next = isDark() ? "light" : "dark";
  remember("margen-theme", next);
  if (recall("margen-theme") === next) applyTheme();
  else html.dataset.theme = next;
});

// --- Language: a language's pages set it, and pages without one use it

const NAMES = { python: "Python", bun: "Bun", rust: "Rust", cpp: "C++", c: "C" };
const pageLanguage = html.dataset.lang;
let language = html.dataset.chosen;
if (pageLanguage) remember("margen-language", pageLanguage);

/** Points the links that depend on the language ("API", "Quickstart") at the chosen one. */
function followLanguage() {
  for (const link of all("[data-in-lang]")) link.href = `${root}${language}/${link.dataset.inLang}`;
}
followLanguage();

/** The home page lets you choose without leaving it. */
window.chooseLanguage = (chosen) => {
  language = chosen;
  html.dataset.chosen = chosen;
  remember("margen-language", chosen);
  followLanguage();
  index = null;
  document.dispatchEvent(new Event("margen-language"));
};
window.currentLanguage = () => language;

// Another tab, or the page you come back from, may have changed the theme or the language.
addEventListener("storage", applyTheme);
addEventListener("pageshow", (event) => {
  if (!event.persisted) return;
  applyTheme();
  const saved = recall("margen-language");
  if (!pageLanguage && saved in NAMES && saved !== language) chooseLanguage(saved);
});

const fileOf = (link) => link.pathname.split("/").pop() || "index.html";
const barHeight = () => one(".top").getBoundingClientRect().height;
const idIn = (hash) => { try { return decodeURIComponent(hash.slice(1)); } catch { return hash.slice(1); } };

/** The member or section you are reading: the one the address names, if it is on the screen, or the last above. */
function placeOnPage() {
  const named = location.hash.length > 1 && document.getElementById(idIn(location.hash));
  const box = named && named.getBoundingClientRect();
  if (box && box.bottom > barHeight() && box.top < innerHeight) return location.hash;
  const parts = all(html.dataset.lang && location.pathname.includes("/reference/") ? ".member" : "article :is(h2, h3)[id]");
  const last = parts.filter((part) => part.getBoundingClientRect().top < barHeight() + 40).at(-1);
  return last ? `#${last.id}` : "";
}

/** A change of language keeps the page, and the member or section you are looking at. */
document.addEventListener("click", (event) => {
  const link = event.target.closest(".languages a");
  if (link && !link.matches("[aria-current], .away") && fileOf(link) === fileOf(location)) link.hash = placeOnPage();
});

/** The address may name something that this language does not have yet. */
function missing() {
  if (location.hash.length < 2 || document.getElementById(idIn(location.hash))) return;
  const name = idIn(location.hash);
  history.replaceState(history.state, "", location.pathname + location.search);
  if (!pageLanguage || !location.pathname.includes("/reference/") || !/^[A-Za-z]\w*$/.test(name)) return;
  const line = Object.assign(document.createElement("p"), { className: "lacks" });
  const link = Object.assign(document.createElement("a"), { href: `${root}status.html#what-works-in-each-language`, textContent: `not in ${NAMES[pageLanguage]} yet` });
  line.append(Object.assign(document.createElement("code"), { textContent: name }), " is ", link, ".");
  one("article h1").after(line);
}
missing();

// --- Copy buttons

async function copy(text) {
  try {
    await navigator.clipboard.writeText(text);
    return true;
  } catch {
    // Without a secure connection there is no clipboard, but the old way still works.
    const area = Object.assign(document.createElement("textarea"), { value: text });
    document.body.append(area);
    area.select();
    const done = document.execCommand("copy");
    area.remove();
    return done;
  }
}

document.addEventListener("click", async (event) => {
  const button = event.target.closest(".copy");
  if (!button) return;
  const done = await copy(one("pre", button.closest(".code")).textContent);
  button.textContent = done ? "Copied" : "Select the code";
  clearTimeout(button.timer);
  button.timer = setTimeout(() => { button.textContent = "Copy"; }, 1600);
});

// --- The menu on a narrow screen: the page's own menu, shown in a dialog so that the keyboard stays inside

const menu = one("#site-menu");
const drawer = document.createElement("dialog");
drawer.className = "drawer";
drawer.setAttribute("aria-label", "Menu");
document.body.append(drawer);
const place = document.createComment("menu");

/** Brings the current page into the middle of the menu, if it is not in view. Only the menu itself scrolls. */
function showCurrent(scroller, selector) {
  const current = one(selector, scroller);
  if (!current) return null;
  const [box, view] = [current.getBoundingClientRect(), scroller.getBoundingClientRect()];
  if (box.top < view.top || box.bottom > view.bottom - 40) scroller.scrollTop += box.top + box.height / 2 - view.top - view.height / 2;
  return current;
}

function openMenu(only) {
  if (!drawer.open) {
    menu.replaceWith(place);
    drawer.append(menu);
    drawer.classList.toggle("only-languages", only === "languages");
    drawer.showModal();
    drawer.scrollTop = 0;
  }
  showCurrent(drawer, only === "languages" ? ".languages [aria-current]" : ".pages [aria-current]")?.focus({ preventScroll: true });
}
drawer.addEventListener("close", () => { if (place.parentNode) place.replaceWith(menu); });
drawer.addEventListener("click", (event) => {
  const link = event.target.closest("a");
  // You are there already.
  if (link?.matches("[aria-current]") && link.pathname === location.pathname) event.preventDefault();
  // A tap beside the menu, on its cross or on a link closes it.
  if (event.target === drawer || link || event.target.closest(".close")) drawer.close();
});
const desk = matchMedia("(min-width: 961px)");
desk.addEventListener("change", () => { if (desk.matches && drawer.open) drawer.close(); });
if (menu && desk.matches) showCurrent(menu, ".pages [aria-current]");

// --- Search

const search = one("#site-search");
const field = one("input", search);
const hits = one(".hits", search);
const said = one(".said", search);
let index = null;
let failed = false;
let chosen = 0;

async function loadIndex() {
  const from = language;
  failed = false;
  try {
    const response = await fetch(`${root}${from}/search.json`);
    if (!response.ok) throw new Error(response.status);
    const rows = await response.json();
    if (from === language) index = rows.map(entryOf);
  } catch {
    failed = true;
  }
  find();
}

/** Names match however they are written: `get_attribute`, `getAttribute` and "get attribute" are the same. */
const plain = (text) => text.toLowerCase().replace(/^margen_(?=.{4})/, "").replace(/[^a-z0-9]+/g, "");
const wordsOf = (text) => text.toLowerCase().split(/[^a-z0-9_+#]+/).filter(Boolean);

function entryOf([title, url, kind, text, web]) {
  // A guide has words that lead to it where a member has its name on the web.
  const guide = kind === "Guide" || kind === "Learn";
  return { title, url, kind, text, guide, lacks: kind.startsWith("Not in "), names: [plain(title), guide ? "" : plain(web)].filter(Boolean), owner: plain(kind), words: guide ? wordsOf(web) : [], all: `${title} ${kind} ${text} ${web}`.toLowerCase() };
}

/** How well an entry fits. `owner` is the object in `Element.id`: its member comes before the others of that name. */
function score(entry, { query, owner, words }) {
  const short = entry.names[0].length / 10;
  let points = 0;
  if (entry.names.includes(query)) points = 100;
  else if (entry.names.some((n) => n.startsWith(query))) points = 80 - short;
  else if (entry.words.some((w) => w.startsWith(query))) points = 72;
  else if (entry.names.some((n) => n.endsWith(query))) points = 70 - short;
  else if (entry.names.some((n) => n.includes(query))) points = 60 - short;
  else if (words.every((w) => entry.all.includes(w))) points = 30;
  if (!points) return 0;
  return points + (entry.guide ? 6 : 0) + (owner && entry.owner === owner ? 15 : 0) - (entry.lacks ? 29 : 0);
}

function wanted() {
  const parts = field.value.split(/\.|::|->/).map((part) => part.replace(/\(.*$/, "")).filter((part) => plain(part));
  return { query: plain(parts.at(-1) ?? ""), owner: plain(parts.at(-2) ?? ""), words: wordsOf(field.value) };
}

function find() {
  if (!search.open) return;
  if (!index) return say(failed ? "Search could not load. Check your connection and try again." : "Loading");
  const what = wanted();
  let found;
  if (what.query) {
    found = index.map((e) => [score(e, what), e]).filter(([s]) => s > 0).sort((a, b) => b[0] - a[0]).slice(0, 12).map(([, e]) => e);
  } else {
    found = index.filter((e) => e.kind === "Guide" && /quickstart|cookbook|errors|events|change/.test(e.url) && !e.url.includes("#")).slice(0, 5);
  }
  if (!found.length) return say("Nothing by that name. Try a shorter word.");
  hits.replaceChildren(...found.map((entry, n) => {
    const link = Object.assign(document.createElement("a"), { href: root + entry.url, id: `hit-${n}`, tabIndex: -1 });
    link.setAttribute("role", "option");
    const title = Object.assign(document.createElement("b"), { textContent: entry.title });
    const kind = Object.assign(document.createElement("span"), { textContent: entry.kind });
    const text = Object.assign(document.createElement("small"), { textContent: entry.text });
    link.append(title, kind, text);
    return link;
  }));
  hits.scrollTop = 0;
  field.setAttribute("aria-expanded", "true");
  // Only a screen reader needs the number.
  said.className = "said quiet";
  said.textContent = found.length === 1 ? "1 result" : `${found.length} results`;
  choose(0);
}

/** A message in place of the results. */
function say(text) {
  hits.replaceChildren();
  field.setAttribute("aria-expanded", "false");
  field.removeAttribute("aria-activedescendant");
  said.className = "said";
  said.textContent = text;
}

function choose(n, scroll = true) {
  const links = all("a", hits);
  if (!links.length) return;
  chosen = (n + links.length) % links.length;
  links.forEach((link, i) => link.setAttribute("aria-selected", i === chosen));
  field.setAttribute("aria-activedescendant", `hit-${chosen}`);
  if (scroll) links[chosen].scrollIntoView({ block: "nearest" });
}

function openSearch() {
  if (search.open) return;
  if (drawer.open) drawer.close();
  field.value = "";
  search.showModal();
  field.focus();
  find();
  if (!index) loadIndex();
}

field.addEventListener("input", () => { find(); if (failed) loadIndex(); });
field.addEventListener("keydown", (event) => {
  if (event.key === "ArrowDown") choose(chosen + 1);
  else if (event.key === "ArrowUp") choose(chosen - 1);
  else if (event.key === "Enter") all("a", hits)[chosen]?.click();
  // Otherwise the first press would only empty the field.
  else if (event.key === "Escape") search.close();
  else return;
  event.preventDefault();
});
// The mouse and the arrow keys move one and the same mark.
hits.addEventListener("pointermove", (event) => {
  const at = all("a", hits).indexOf(event.target.closest("a"));
  if (at >= 0 && at !== chosen) choose(at, false);
});
search.addEventListener("click", (event) => { if (event.target === search || event.target.closest("a")) search.close(); });

document.addEventListener("click", (event) => {
  const what = event.target.closest("[data-open]")?.dataset.open;
  if (!what) return;
  event.preventDefault();
  if (what === "search") openSearch();
  else openMenu(what);
});

addEventListener("keydown", (event) => {
  const typing = event.target.closest?.("input:not([type=range]), textarea, select, [contenteditable]");
  const slash = event.key === "/" && !typing && !event.metaKey && !event.ctrlKey && !event.altKey;
  if (slash || (event.key.toLowerCase() === "k" && (event.metaKey || event.ctrlKey))) {
    event.preventDefault();
    openSearch();
  }
});

// --- A link to something folded opens it, and so does a link to a member whose details are folded

function unfold() {
  const target = location.hash.length > 1 && document.getElementById(idIn(location.hash));
  const rest = target && one(":scope > .rest", target);
  if (rest) rest.open = true;
  for (let e = target; e; e = e.parentElement) if (e.tagName === "DETAILS") e.open = true;
}
addEventListener("hashchange", unfold);
unfold();

// --- "On this page" shows where you are

const contents = all(".toc a");
if (contents.length) {
  const headings = contents.map((link) => document.getElementById(idIn(link.hash)));
  let waiting = false;
  const mark = () => {
    waiting = false;
    const passed = headings.filter((heading) => heading?.getBoundingClientRect().top < 140).length;
    // The last sections may be too short to ever reach the top.
    const end = scrollY > 0 && scrollY + innerHeight >= html.scrollHeight - 2;
    contents.forEach((link, n) => link.toggleAttribute("data-here", n === (end ? contents.length - 1 : Math.max(passed - 1, 0))));
  };
  addEventListener("scroll", () => { if (!waiting) { waiting = true; requestAnimationFrame(mark); } }, { passive: true });
  addEventListener("resize", mark);
  mark();
}
