// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// What every page does: the theme, the language you last chose, copy buttons, the menu on a phone, and search.
// Every page also works without this script; it only adds to what is there.

const root = document.documentElement.dataset.root;
const one = (selector, from = document) => from.querySelector(selector);
const all = (selector, from = document) => [...from.querySelectorAll(selector)];
const LANGUAGES = ["python", "bun", "rust", "cpp", "c"];

const remember = (key, value) => { try { localStorage.setItem(key, value); } catch { /* private windows may refuse */ } };
const recall = (key) => { try { return localStorage.getItem(key); } catch { return null; } };

// --- Theme

one(".theme").addEventListener("click", () => {
  const html = document.documentElement;
  const dark = html.dataset.theme ? html.dataset.theme === "dark" : matchMedia("(prefers-color-scheme: dark)").matches;
  html.dataset.theme = dark ? "light" : "dark";
  remember("margen-theme", html.dataset.theme);
});

// --- Language: a language's pages set it, and pages without one use it

const pageLanguage = document.documentElement.dataset.lang;
let language = pageLanguage || recall("margen-language");
if (!LANGUAGES.includes(language)) language = "python";
if (pageLanguage) remember("margen-language", pageLanguage);

/** Points the links that depend on the language ("API", "Quickstart") at the chosen one. */
function followLanguage() {
  for (const link of all("[data-in-lang]")) link.href = `${root}${language}/${link.dataset.inLang}`;
}
followLanguage();

/** The home page lets you choose without leaving it. */
window.chooseLanguage = (chosen) => {
  language = chosen;
  remember("margen-language", chosen);
  followLanguage();
  index = null;
};
window.currentLanguage = () => language;

/** A change of language keeps the member or section you are looking at. */
document.addEventListener("click", (event) => {
  const link = event.target.closest(".languages a");
  if (link && location.hash.length > 1) link.hash = location.hash;
});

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

const menu = one("#menu");
const drawer = document.createElement("dialog");
drawer.className = "drawer";
drawer.setAttribute("aria-label", "Menu");
document.body.append(drawer);
const place = document.createComment("menu");

function openMenu(only) {
  if (!drawer.open) {
    menu.replaceWith(place);
    drawer.append(menu);
    drawer.classList.toggle("only-languages", only === "languages");
    drawer.showModal();
  }
  const current = one(only === "languages" ? ".languages [aria-current]" : ".pages [aria-current]", drawer);
  current?.focus({ preventScroll: true });
  current?.scrollIntoView({ block: "center" });
}
drawer.addEventListener("close", () => { if (place.parentNode) place.replaceWith(menu); });
drawer.addEventListener("click", (event) => {
  // A tap beside the menu, or on a link within this page, closes it.
  if (event.target === drawer || event.target.closest("a")) drawer.close();
});
matchMedia("(min-width: 961px)").addEventListener("change", (wide) => { if (wide.matches && drawer.open) drawer.close(); });

// --- Search

const search = one("#search");
const field = one("input", search);
const hits = one(".hits", search);
let index = null;
let chosen = 0;

async function loadIndex() {
  const from = language;
  const response = await fetch(`${root}${from}/search.json`);
  if (!response.ok) throw new Error(response.status);
  const rows = await response.json();
  if (from === language) index = rows.map(([title, url, kind, text, web]) => ({ title, url, kind, text, web, key: plain(title), other: plain(web) }));
}

/** Names match however they are written: `get_attribute`, `getAttribute` and "get attribute" are the same. */
const plain = (text) => text.toLowerCase().replace(/^margen_/, "").replace(/[^a-z0-9]+/g, "");

function score(entry, query, words) {
  const names = [entry.key, entry.other].filter(Boolean);
  if (names.includes(query)) return 100;
  if (names.some((n) => n.startsWith(query))) return 80 - entry.key.length / 10;
  if (names.some((n) => n.endsWith(query))) return 70 - entry.key.length / 10;
  if (names.some((n) => n.includes(query))) return 60 - entry.key.length / 10;
  const text = `${entry.title} ${entry.kind} ${entry.text} ${entry.web}`.toLowerCase();
  return words.every((w) => text.includes(w)) ? 30 : 0;
}

function find() {
  const query = plain(field.value);
  const words = field.value.toLowerCase().split(/\s+/).filter(Boolean);
  if (!index) return say("Loading");
  let found;
  if (query) {
    found = index.map((e) => [score(e, query, words) + (e.kind === "Guide" || e.kind === "Learn" ? 6 : 0), e]).filter(([s]) => s > 6).sort((a, b) => b[0] - a[0]).slice(0, 12).map(([, e]) => e);
  } else {
    found = index.filter((e) => e.kind === "Guide" && /quickstart|cookbook|errors|events|change/.test(e.url) && !e.url.includes("#")).slice(0, 5);
  }
  if (!found.length) return say("Nothing by that name. Try a shorter word.");
  chosen = 0;
  hits.replaceChildren(...found.map((entry, n) => {
    const link = Object.assign(document.createElement("a"), { href: root + entry.url, id: `hit-${n}` });
    link.setAttribute("role", "option");
    const title = Object.assign(document.createElement("b"), { textContent: entry.title });
    const kind = Object.assign(document.createElement("span"), { textContent: entry.kind });
    const text = Object.assign(document.createElement("small"), { textContent: entry.text });
    link.append(title, kind, text);
    return link;
  }));
  choose(0);
}

function say(text) {
  hits.replaceChildren(Object.assign(document.createElement("p"), { textContent: text }));
}

function choose(n) {
  const links = all("a", hits);
  if (!links.length) return;
  chosen = (n + links.length) % links.length;
  links.forEach((link, i) => link.setAttribute("aria-selected", i === chosen));
  field.setAttribute("aria-activedescendant", `hit-${chosen}`);
  links[chosen].scrollIntoView({ block: "nearest" });
}

function openSearch() {
  if (search.open) return;
  if (drawer.open) drawer.close();
  field.value = "";
  search.showModal();
  field.focus();
  find();
  if (!index) loadIndex().then(find, () => say("Search could not load. Check your connection and try again."));
}

field.addEventListener("input", find);
field.addEventListener("keydown", (event) => {
  if (event.key === "ArrowDown") choose(chosen + 1);
  else if (event.key === "ArrowUp") choose(chosen - 1);
  else if (event.key === "Enter") all("a", hits)[chosen]?.click();
  // Otherwise the first press would only empty the field.
  else if (event.key === "Escape") search.close();
  else return;
  event.preventDefault();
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
  const typing = event.target.closest?.("input, textarea, select, [contenteditable]");
  const slash = event.key === "/" && !typing && !event.metaKey && !event.ctrlKey && !event.altKey;
  if (slash || (event.key.toLowerCase() === "k" && (event.metaKey || event.ctrlKey))) {
    event.preventDefault();
    openSearch();
  }
});

// --- A link to something folded opens it, and so does a link to a member whose details are folded

function unfold() {
  const target = location.hash.length > 1 && document.getElementById(decodeURIComponent(location.hash.slice(1)));
  const rest = target && one(":scope > .rest", target);
  if (rest) rest.open = true;
  for (let e = target; e; e = e.parentElement) if (e.tagName === "DETAILS") e.open = true;
}
addEventListener("hashchange", unfold);
unfold();

// --- "On this page" shows where you are

const contents = all(".toc a");
if (contents.length && "IntersectionObserver" in window) {
  const heading = (link) => document.getElementById(link.hash.slice(1));
  const mark = () => {
    const passed = contents.filter((link) => heading(link)?.getBoundingClientRect().top < 140);
    contents.forEach((link) => link.toggleAttribute("data-here", link === (passed.at(-1) ?? contents[0])));
  };
  const watcher = new IntersectionObserver(mark, { rootMargin: "-130px 0px -60% 0px" });
  contents.map(heading).filter(Boolean).forEach((h) => watcher.observe(h));
  mark();
}
