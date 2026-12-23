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
  // site.css shows the name on the button; read aloud, it is as on a language's own pages.
  if (html.dataset.saved) one(".thumb [data-open=languages]")?.setAttribute("aria-label", `Language: ${NAMES[language]}`);
}
followLanguage();

/** The home page lets you choose without leaving it. */
window.chooseLanguage = (chosen) => {
  language = chosen;
  html.dataset.chosen = html.dataset.saved = chosen;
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
  if (pageLanguage) remember("margen-language", pageLanguage);
  else if (saved in NAMES && saved !== language) chooseLanguage(saved);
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

/** A change of language keeps the page, and the member or section you are looking at. A language without this page shows
 * its first one, which then says what is not there. */
document.addEventListener("click", (event) => {
  const link = event.target.closest(".languages a");
  if (link?.matches(".away")) {
    const title = one("article h1");
    try { sessionStorage.setItem("margen-lacks", JSON.stringify({ language: link.dataset.lang, name: title.textContent, code: !!one("code", title) })); } catch { /* then it only shows its first page */ }
  } else if (link && pageLanguage && !link.matches("[aria-current]") && fileOf(link) === fileOf(location)) link.hash = placeOnPage();
});

const make = (tag, ...inside) => { const element = document.createElement(tag); element.append(...inside); return element; };
const statusLink = (text) => Object.assign(make("a", text), { href: `${root}status.html#what-works-in-each-language` });

/** A line under the title: what you came for is not in this language. */
function sayLacks(name, isCode) {
  const line = make("p", ...(isCode ? [make("code", name), " is ", statusLink(`not in ${NAMES[pageLanguage]} yet`), "."] : [`${NAMES[pageLanguage]} has no page “${name}”. `, statusLink("See what works today"), "."]));
  line.className = "lacks";
  (one("article > .part") ?? one("article h1")).after(line);
}

/** The address may name something that this language does not have yet, or a member as this language writes it. */
function missing() {
  if (location.hash.length < 2 || document.getElementById(idIn(location.hash))) return;
  const name = idIn(location.hash);
  history.replaceState(history.state, "", location.pathname + location.search);
  if (!pageLanguage || !location.pathname.includes("/reference/") || !/^[A-Za-z]\w*$/.test(name)) return;
  const bare = (text = "") => text.toLowerCase().replaceAll("_", "");
  const member = all(".member").find((m) => [m.id, one("h3 a", m).ariaLabel].some((n) => bare(n) === bare(name)));
  if (member) {
    // The browser marks a member as the target only for an address that it goes to itself.
    location.replace(`#${member.id}`);
    return;
  }
  sayLacks(name, true);
}
missing();
try {
  const lacks = JSON.parse(sessionStorage.getItem("margen-lacks"));
  sessionStorage.removeItem("margen-lacks");
  if (lacks && lacks.language === pageLanguage) sayLacks(lacks.name, lacks.code);
} catch { /* private windows may refuse */ }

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

// Read aloud, a button says which file it copies.
all(".code").forEach((block, n) => {
  const file = one(".file", block);
  if (!file) return;
  file.id = `file-${n}`;
  one(".copy", block)?.setAttribute("aria-describedby", file.id);
});

document.addEventListener("click", async (event) => {
  const button = event.target.closest(".copy");
  if (!button) return;
  const done = await copy(one("pre", button.closest(".code")).textContent);
  button.textContent = done ? "Copied" : "Select the code";
  clearTimeout(button.timer);
  button.timer = setTimeout(() => { button.textContent = "Copy"; }, 1600);
});

// --- The menu on a narrow screen: the page's own menu, shown in a dialog so that the keyboard stays inside

const desk = matchMedia("(min-width: 961px)");
const menu = one("#site-menu");
const drawer = document.createElement("dialog");
drawer.className = "drawer";
document.body.append(drawer);
const place = document.createComment("menu");
let leaving = 0;
// What opens a dialog is a button, also where it is a link for a page without this script.
for (const opener of all("[data-open]")) {
  if (opener.tagName === "A") opener.setAttribute("role", "button");
  opener.setAttribute("aria-haspopup", "dialog");
}
addEventListener("keydown", (event) => {
  if (event.key !== " " || event.defaultPrevented || !event.target.matches?.("a[role=button]")) return;
  event.preventDefault();
  event.target.click();
});

/** Brings the current page into the middle of the menu, if it is not in view. Only the menu itself scrolls. */
function showCurrent(scroller, selector) {
  const current = one(selector, scroller);
  if (!current) return null;
  const [box, view] = [current.getBoundingClientRect(), scroller.getBoundingClientRect()];
  // What stays at the top while the menu scrolls hides what is under it.
  const lid = all(".first, .languages", scroller).filter((part) => getComputedStyle(part).position === "sticky").reduce((height, part) => Math.max(height, part.offsetHeight), 0);
  const top = view.top + lid;
  if (box.top < top || box.bottom > view.bottom - 40) scroller.scrollTop += box.top + box.height / 2 - (top + view.bottom) / 2;
  return current;
}

/** Puts the menu back into the page. */
function putBack() {
  clearTimeout(leaving);
  leaving = 0;
  if (place.parentNode) place.replaceWith(menu);
}

function openMenu(only) {
  if (!drawer.open) {
    putBack();
    menu.replaceWith(place);
    drawer.append(menu);
    drawer.setAttribute("aria-label", only === "languages" ? "Language" : "Menu");
    drawer.classList.toggle("only-languages", only === "languages");
    drawer.showModal();
    drawer.scrollTop = 0;
  }
  showCurrent(drawer, only === "languages" ? ".languages [aria-current]" : ".pages [aria-current]")?.focus({ preventScroll: true });
}
// The menu stays in the dialog until that has left the screen.
drawer.addEventListener("close", () => {
  // It may be open again before this is told.
  if (drawer.open) return;
  if (matchMedia("(prefers-reduced-motion: reduce)").matches || desk.matches) putBack();
  else leaving = setTimeout(putBack, 260);
});
drawer.addEventListener("click", (event) => {
  const link = event.target.closest("a");
  // You are there already.
  if (link?.matches("[aria-current]") && link.pathname === location.pathname) event.preventDefault();
  // A tap beside the menu, on its cross or on a link closes it.
  if (event.target === drawer || link || event.target.closest(".close")) drawer.close();
});
/** Beside the page the menu starts at the page you are on, also after a tablet was turned. */
function menuAtDesk() {
  if (!menu || !desk.matches) return;
  if (drawer.open) drawer.close();
  putBack();
  showCurrent(menu, ".pages [aria-current]");
}
desk.addEventListener("change", menuAtDesk);
menuAtDesk();

// --- Search

const search = one("#site-search");
const field = one("input", search);
const hits = one(".hits", search);
const said = one(".said", search);
let index = null;
let failed = false;
let chosen = 0;
// Enter was pressed before the index was there: it opens the first row when that comes.
let eager = false;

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
  if (eager && index) all("a", hits)[0]?.click();
  eager = false;
}

/** Names match however they are written: `get_attribute`, `getAttribute` and "get attribute" are the same. */
const plain = (text = "") => text.toLowerCase().replace(/^margen_(?=.{4})/, "").replace(/[^a-z0-9]+/g, "");
const wordsOf = (text) => text.toLowerCase().split(/[^a-z0-9_+#]+/).filter(Boolean);
// What every page has. Its members come before the same names on one kind of element.
const CORE = ["node", "element", "document", "window", "event", "eventtarget"];

function entryOf([title, url, kind, text, web, type]) {
  // A guide, and a part of the status page, has words that lead to it where a member has its name on the web.
  const guide = kind === "Guide" || kind === "Learn";
  const led = guide || kind === "Status";
  // A function of C is also found without its object: `set_text` for `margen_node_set_text`.
  const names = [plain(title), led ? "" : plain(web), title.startsWith(`${kind}_`) ? plain(title.slice(kind.length)) : ""].filter(Boolean);
  // Who looks for the text of a page wants that of any node, before the `text` of an option or a link.
  if (url.endsWith("/Node.html#textContent")) names.push(names.at(-1).replace("content", ""), names[0].replace("content", ""));
  return { title, url, kind, text, guide, lacks: kind.startsWith("Not in "), names, owner: plain(kind), type: plain(type), words: led ? wordsOf(web) : [], all: `${title} ${kind} ${text} ${web}`.toLowerCase() };
}

/** How well an entry fits. `owners` are the object in `Element.id`: its member comes before the others of that name. */
function score(entry, { query, owners, words }) {
  const short = entry.names[0].length / 10;
  let points = 0;
  if (entry.names.includes(query)) points = 100;
  else if (entry.names.some((n) => n.startsWith(query))) points = 80 - short;
  // Several words, such as the message of an error, that a guide has all of.
  else if (entry.guide && words.length > 1 && words.every((w) => entry.words.some((have) => have.startsWith(w)))) points = 75;
  // A guide's word that starts with `_` is the end of many names: `_release`.
  else if (entry.words.some((w) => w.startsWith(query) || (w[0] === "_" && query.endsWith(w.slice(1))))) points = 72;
  else if (entry.names.some((n) => n.endsWith(query))) points = 70 - short;
  else if (entry.names.some((n) => n.includes(query))) points = 60 - short;
  else if (words.every((w) => entry.all.includes(w))) points = 30;
  if (!points) return 0;
  return points + (entry.guide || (CORE.includes(entry.owner) && !entry.names.includes(entry.owner)) ? 6 : 0) + (owners.includes(entry.owner) ? 15 : 0) - (entry.lacks ? 29 : 0);
}

/** What you look for: a name, the object before it if there is one, and all the words. A pasted call counts without its
 * arguments, and an assignment as the side that names a member. */
function wanted() {
  // A file counts by its name: `libmargen.so`.
  let text = field.value.replace(/(\w)\.(so|py|js)\b/g, "$1");
  for (let before; before !== text;) {
    before = text;
    text = text.replace(/\([^()]*\)/g, "");
  }
  const named = /\.|::|->/;
  text = text.replace(/\([^]*$/, "").split(/=(?!=)/).find((side, n, sides) => sides.length === 1 || named.test(side)) || field.value;
  const parts = text.replace(/^\s*(new|await|return)\s+/, "").split(/\.|::|->/).filter((part) => plain(part));
  const query = plain(parts.at(-1));
  // C has no sign between an object and its function. When nothing is called `margen_element_append_child`, it is the
  // `append_child` that an element has from a node.
  if (language === "c" && parts.length === 1 && !index.some((e) => e.names.some((n) => n.startsWith(query)))) {
    const [object] = index.filter((e) => e.kind.startsWith("margen_") && query.startsWith(e.owner) && query !== e.owner).map((e) => e.owner).sort((a, b) => b.length - a.length);
    if (object) return { query: query.slice(object.length), owners: [object], words: wordsOf(text) };
  }
  const owner = plain(parts.at(-2));
  // In `class_list.add` the object has a type, and `add` is that type's.
  const owners = owner ? [owner, ...index.filter((e) => e.type && e.names.includes(owner)).map((e) => e.type)] : [];
  return { query, owners, words: wordsOf(text) };
}

/** The rows to show: what you can use, best first. A name that this language lacks stands among them if it is just what you
 * typed and nothing else has that name; otherwise two such names come at the end. */
function results(what) {
  const fits = index.map((e) => [score(e, what), e]).filter(([points]) => points > 0).sort((a, b) => b[0] - a[0]);
  const exact = ([, e]) => e.names.includes(what.query);
  // `Text` and `text` are one name to a reader.
  const lacking = fits.filter(([, e]) => e.lacks).filter(([, e], n, list) => list.findIndex(([, other]) => other.names[0] === e.names[0]) === n);
  const named = lacking.filter((row) => exact(row) && !fits.some((other) => !other[1].lacks && exact(other)));
  const usable = fits.filter(([, e]) => !e.lacks).slice(0, 12 - named.length);
  const near = lacking.filter((row) => !named.includes(row));
  const some = near.slice(0, usable.length + named.length ? 2 : 3);
  const rest = near.length - some.length;
  const rows = [...[...usable, ...named].sort((a, b) => b[0] - a[0]), ...some].map(([, e]) => e);
  if (rest) rows.push({ title: `${rest} more ${rest === 1 ? "is" : "are"} not in ${NAMES[language]} yet`, url: "status.html#what-works-in-each-language", kind: "", text: "", more: true });
  return rows;
}

/** The nearest rows when none has all that you typed, such as the whole message of an error: those with the most of its
 * words, and the names in it that look like code. */
function nearest() {
  const words = [...new Set(wordsOf(field.value))].filter((w) => w.length > 2);
  if (words.length < 2) return [];
  const names = (field.value.match(/[A-Za-z]\w*/g) ?? []).filter((w) => /\w_\w|[a-z][A-Z]/.test(w)).map(plain);
  const rate = (entry) => {
    const named = entry.names.some((n) => names.includes(n));
    if (entry.lacks) return named ? 9 : 0;
    const leading = [...entry.words, ...wordsOf(entry.title)];
    const led = words.filter((w) => leading.some((have) => have.startsWith(w))).length;
    // A long text shares a word or two with anything.
    if (!named && led < (words.length > 4 ? 3 : 1)) return 0;
    const told = words.filter((w) => entry.all.includes(w)).length;
    return (named ? 9 : 0) + 3 * led + told + (entry.guide ? 1 : 0);
  };
  const rows = index.map((e) => [rate(e), e]).filter(([points]) => points > 0).sort((a, b) => b[0] - a[0]);
  return rows.slice(0, 4).map(([, e]) => e);
}

/** A name that may break after `_` or before a capital letter. */
function breakable(name) {
  const parts = name.replace(/_(?=.)|[a-z](?=[A-Z])/g, "$&\n").split("\n");
  return parts.flatMap((part, n) => (n ? [document.createElement("wbr"), part] : [part]));
}

function find() {
  if (!search.open) return;
  if (!index) return say(failed ? "Search could not load. Check your connection and try again." : "Loading");
  const what = wanted();
  const fitting = what.query ? results(what) : [];
  const found = what.query ? (fitting.length ? fitting : nearest()) : index.filter((e) => e.kind === "Guide" && /quickstart|cookbook|errors|events|change/.test(e.url) && !e.url.includes("#")).slice(0, 5);
  if (!found.length) return say("Nothing found. ", statusLink("See what works today"));
  hits.replaceChildren(...found.map((entry, n) => {
    // The names of C begin with their object: it need not stand beside them too.
    const kind = entry.title.toLowerCase().startsWith(`${entry.kind.toLowerCase()}_`) ? "" : entry.kind;
    // Read aloud, a name must not fall into the parts it may break into.
    const ariaLabel = [entry.title, kind, entry.text].filter(Boolean).join(", ");
    const link = Object.assign(make("a", make("b", ...breakable(entry.title)), make("span", ...breakable(kind)), make("small", entry.text)), { href: root + entry.url, id: `hit-${n}`, tabIndex: -1, ariaLabel });
    link.setAttribute("role", "option");
    link.classList.toggle("more", !!entry.more);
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
function say(...message) {
  hits.replaceChildren();
  field.setAttribute("aria-expanded", "false");
  field.removeAttribute("aria-activedescendant");
  said.className = "said";
  said.replaceChildren(...message);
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

field.addEventListener("input", () => { eager = false; find(); if (failed) loadIndex(); });
field.addEventListener("keydown", (event) => {
  if (event.key === "ArrowDown") choose(chosen + 1);
  else if (event.key === "ArrowUp") choose(chosen - 1);
  else if (event.key === "Enter" && !index) eager = true;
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
search.addEventListener("close", () => { eager = false; });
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
