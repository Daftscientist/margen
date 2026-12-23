// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The demo on the home page. The code comes from programs that ran (docs/site/programs, "demo"), and "Draw it" shows
// the picture that Margen drew. The sheet copies what the program does to the page, step by step.

const stage = one(".stage");
const see = one(".see");
const sheet = one(".sheet");
const lemon = one(".sheet .a");
const chip = one(".chip");
const range = one(".pull input");
const lines = all(".ln");
const STEPS = ["open", "draw", "add", "tap"];
const SAYS = { open: "", draw: "Drawn by Margen", add: "One more button", tap: "Tap the lemon" };
const calm = matchMedia("(prefers-reduced-motion: reduce)");

let step = "open";
let touched = false;
let playing = false;
let timers = [];
/** You take over: the demo no longer plays by itself. */
const stop = () => { touched = true; playing = false; timers.forEach(clearTimeout); timers = []; };

/** How far apart the sheet is at this moment, from 0 (flat) to 1. */
const openNow = () => Number(getComputedStyle(sheet).getPropertyValue("--open"));

function setRange(open) {
  range.value = open;
  range.style.setProperty("--v", open);
}

// While the sheet moves, the slider shows where it is, and the chip follows the lemon. Over a flat sheet the chip would
// hide a tile, so there it rests in the free strip above. It has only these two places and goes quickly from one to the
// other: anywhere between them it would hide the lemon.
let until = 0;
let apart = 0;
let following = false;
function follow(ms) {
  until = Math.max(until, performance.now() + ms);
  if (following) return;
  following = true;
  requestAnimationFrame(function move() {
    const open = openNow();
    if (!sheet.classList.contains("drag")) setRange(open);
    const target = lemon.getBoundingClientRect();
    const frame = see.getBoundingClientRect();
    const half = chip.offsetWidth / 2 + 6;
    // On a phone the tile is small: the chip goes lower, so that the tile's name stays in view.
    const [across, down] = frame.width < 500 ? [0.05, 1.3] : [0.2, 1.08];
    const goal = step !== "draw" && open > 0.85 ? 1 : 0;
    apart = calm.matches || Math.abs(goal - apart) < 0.02 ? goal : apart + (goal - apart) * 0.25;
    const rest = parseFloat(getComputedStyle(see).getPropertyValue("--rest"));
    const x = frame.width / 2 + (target.left - frame.left + target.width * across - frame.width / 2) * apart;
    const y = rest + (target.top - frame.top + target.height * down - rest) * apart;
    chip.style.left = `${Math.min(Math.max(x, half), frame.width - half)}px`;
    chip.style.top = `${y}px`;
    following = apart !== goal || performance.now() < until;
    if (following) requestAnimationFrame(move);
  });
}

function lift(to) {
  sheet.classList.remove("drag");
  sheet.style.setProperty("--open", to);
  if (calm.matches) setRange(to);
  follow(1400);
}

function glide() {
  const line = lines[STEPS.indexOf(step)];
  const mark = one(".glide");
  mark.style.height = `${line.offsetHeight}px`;
  mark.style.transform = `translateY(${line.offsetTop}px)`;
}

function show(next) {
  const moved = next !== step;
  step = next;
  stage.dataset.step = step;
  lines.forEach((line) => line.setAttribute("aria-pressed", line.dataset.step === step));
  lemon.disabled = step !== "tap" && step !== "add";
  // The chip keeps its words while it fades away.
  const says = stage.classList.contains("sold") ? "Sold" : SAYS[step];
  if (says) chip.textContent = says;
  if (moved) lift(step === "draw" ? 0 : 1);
  glide();
  follow(1400);
}
chip.addEventListener("transitionend", () => { if (!SAYS[step]) chip.textContent = ""; });

/** Marks the chosen language; home.css shows its code. */
function markLanguage() {
  all(".langs a").forEach((a) => a.setAttribute("aria-pressed", a.dataset.lang === currentLanguage()));
  // Python and Bun cannot do this job yet.
  one("[data-tools]").href = `${["cpp", "c"].includes(currentLanguage()) ? currentLanguage() : "rust"}/cookbook.html`;
}
document.addEventListener("margen-language", markLanguage);

all(".langs a").forEach((a) => {
  // With this script the links are buttons that change the demo and every link below it.
  a.setAttribute("role", "button");
  a.addEventListener("click", (event) => {
    if (event.metaKey || event.ctrlKey || event.shiftKey) return;
    event.preventDefault();
    if (a.dataset.lang === currentLanguage()) return;
    chooseLanguage(a.dataset.lang);
    if (calm.matches) return;
    all(`.ln [data-for=${a.dataset.lang}]`).forEach((code, n) => code.animate([{ opacity: 0, transform: "translateY(6px)" }, { opacity: 1, transform: "none" }], { duration: 260, delay: n * 35, fill: "backwards", easing: "cubic-bezier(.2,.8,.2,1)" }));
  });
  a.addEventListener("keydown", (event) => { if (event.key === " ") { event.preventDefault(); a.click(); } });
});

lines.forEach((line) => line.addEventListener("click", () => {
  stop();
  stage.classList.remove("sold");
  show(line.dataset.step);
}));

lemon.addEventListener("click", () => {
  stop();
  const sold = stage.classList.toggle("sold");
  show("tap");
  if (sold && !calm.matches) one(".fruit", lemon).animate([{ translate: "0 0 0" }, { translate: "0 0 46px" }, { translate: "0 0 0" }], { duration: 480, easing: "ease-in-out" });
});

/** The picture is flat; pulling the page apart goes back to the page itself. */
function leavePicture() {
  if (step !== "draw") return;
  step = "open";
  show("open");
}

range.addEventListener("input", () => {
  stop();
  leavePicture();
  sheet.classList.add("drag");
  sheet.style.setProperty("--open", range.value);
  range.style.setProperty("--v", range.value);
  follow(100);
});
range.addEventListener("change", () => sheet.classList.remove("drag"));
// A finger that lands on the slider to scroll the page moves it too. That was not meant.
let before = null;
range.addEventListener("pointerdown", () => { before = { open: openNow(), step, touched, playing }; });
range.addEventListener("pointercancel", () => {
  if (!before) return;
  ({ touched } = before);
  if (step !== before.step) show(before.step);
  lift(before.playing ? Number(before.step !== "draw") : before.open);
  if (before.playing) play(900, before.step);
  before = null;
});
range.addEventListener("keydown", (event) => {
  // A hundredth at a time would take a hundred presses.
  const way = { ArrowRight: 1, ArrowUp: 1, ArrowLeft: -1, ArrowDown: -1 }[event.key];
  if (!way) return;
  event.preventDefault();
  range.value = Math.round((Number(range.value) + way * 0.1) * 10) / 10;
  range.dispatchEvent(new Event("input"));
  range.dispatchEvent(new Event("change"));
});
all(".pull button").forEach((button) => button.addEventListener("click", () => {
  stop();
  if (button.dataset.to === "1") leavePicture();
  lift(button.dataset.to);
}));

// The sheet leans a little towards the pointer, which shows that its layers are apart.
if (matchMedia("(hover: hover)").matches) {
  stage.addEventListener("pointermove", (event) => {
    if (calm.matches) return;
    const box = stage.getBoundingClientRect();
    sheet.style.setProperty("--tx", ((event.clientX - box.left) / box.width - 0.5) * 7);
    sheet.style.setProperty("--ty", ((event.clientY - box.top) / box.height - 0.5) * -6);
    follow(500);
  });
  stage.addEventListener("pointerleave", () => {
    sheet.style.setProperty("--tx", 0);
    sheet.style.setProperty("--ty", 0);
    follow(600);
  });
}

addEventListener("resize", () => { glide(); follow(100); });
document.fonts.ready.then(() => { glide(); follow(100); });

// The line between the four parts draws itself when you get there.
const flow = one(".flow");
new IntersectionObserver((entries, observer) => {
  if (entries.some((e) => e.isIntersecting)) { flow.classList.add("in"); observer.disconnect(); }
}, { threshold: 0.35 }).observe(flow);

// First the page lies flat, then it lifts apart. The demo walks through its steps once, when its code is on the screen:
// at a desk right away, on a phone when you have scrolled to it. It stops as soon as you take over.
function play(start, from = "open") {
  playing = true;
  const times = { open: 0, draw: 1500, add: 4200, tap: 6000 };
  for (const [name, ms] of Object.entries(times)) {
    if (ms >= times[from]) timers.push(setTimeout(() => { show(name); playing = name !== "tap"; }, start + ms - times[from]));
  }
}

markLanguage();
if (calm.matches) {
  show("tap");
  lift(1);
} else {
  show("open");
  timers.push(setTimeout(() => lift(1), 450));
  let landing = true;
  new IntersectionObserver(([entry], observer) => {
    const seen = entry.isIntersecting;
    if (landing && !seen) play(1300, "tap");
    if (seen || touched) observer.disconnect();
    if (seen && !touched) { if (!landing) { timers.forEach(clearTimeout); timers = []; } play(landing ? 800 : 200); }
    landing = false;
  }, { threshold: matchMedia("(min-width: 1080px)").matches ? 0.2 : 0.6 }).observe(one(".lines"));
}
