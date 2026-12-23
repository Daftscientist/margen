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
const SAYS = { open: "", draw: "Boxes and text, drawn by Margen", add: "One more button", tap: "Tap the lemon" };
const calm = matchMedia("(prefers-reduced-motion: reduce)");

let step = "open";
let touched = false;
let timers = [];
/** You take over: the demo no longer plays by itself. */
const stop = () => { touched = true; timers.forEach(clearTimeout); timers = []; };

/** How far apart the sheet is at this moment, from 0 (flat) to 1; `goal` is where it is going. */
const openNow = () => Number(getComputedStyle(sheet).getPropertyValue("--open"));
let goal = 0;
// A move that began on the slider: its handle is at the goal already, and the sheet follows.
let bySlider = false;

function setRange(open) {
  range.value = open;
  range.style.setProperty("--v", open);
}

// The chip has two places: at the lemon, and in the free strip above a flat sheet. It never travels between them, where
// it would hide a tile: it fades out, moves, and comes back when the sheet has arrived.
let at = "";
let hidden = -Infinity;
function placeChip(open, now) {
  const words = stage.classList.contains("sold") ? "Sold" : SAYS[step];
  const flat = step === "draw" || goal < 0.5;
  const there = flat ? open < (step === "draw" ? 0.01 : 0.15) : open > 0.85;
  stage.classList.toggle("flat", step === "draw" && there);
  const want = words && `${flat ? "strip" : "lemon"}: ${words}`;
  if (want !== at || !there) {
    if (chip.classList.contains("on")) hidden = now;
    chip.classList.remove("on");
    if (!calm.matches && now - hidden < 110) return;
    at = want;
    if (words && there) { chip.textContent = words; chip.classList.add("on"); }
  }
  if (!words) return;
  const frame = see.getBoundingClientRect();
  const half = chip.offsetWidth / 2 + 6;
  let [x, y] = [frame.width / 2, parseFloat(getComputedStyle(see).getPropertyValue("--rest"))];
  if (!flat) {
    const target = lemon.getBoundingClientRect();
    // On a phone the tile is small: the chip goes lower, so that the tile's name stays in view.
    const [across, down] = frame.width < 500 ? [0.05, 1.3] : [0.2, 1.08];
    x = target.left - frame.left + target.width * across;
    y = target.top - frame.top + target.height * down;
  }
  chip.style.left = `${Math.min(Math.max(x, half), frame.width - half)}px`;
  chip.style.top = `${y}px`;
}

// While the sheet moves, the slider shows where it is, and the chip keeps its place at the lemon.
let until = 0;
let following = false;
function follow(ms) {
  until = Math.max(until, performance.now() + ms);
  // The chip answers a press at once, also while the sheet still moves.
  if (following) return placeChip(openNow(), performance.now());
  following = true;
  (function move() {
    const now = performance.now();
    const open = openNow();
    const arrived = Math.abs(open - goal) < 0.001;
    if (arrived) bySlider = false;
    if (!bySlider) setRange(arrived ? goal : open);
    placeChip(open, now);
    following = !arrived || now < until;
    if (following) requestAnimationFrame(move);
  })();
}

function lift(to, fromSlider = false) {
  goal = Number(to);
  bySlider = fromSlider;
  sheet.classList.remove("drag");
  sheet.style.setProperty("--open", goal);
  if (fromSlider) setRange(goal);
  follow(700);
}

/** At a desk the highlight glides to the chosen line. */
function glide() {
  const line = lines[STEPS.indexOf(step)];
  const mark = one(".glide");
  mark.style.height = `${line.offsetHeight}px`;
  mark.style.transform = `translateY(${line.offsetTop}px)`;
}

/** Goes to a step, with the sheet flat for the picture and apart for the others. */
function show(next, to = next === "draw" ? 0 : 1, fromSlider = false) {
  step = next;
  stage.dataset.step = step;
  lines.forEach((line) => line.setAttribute("aria-pressed", line.dataset.step === step));
  lemon.disabled = step !== "tap" && step !== "add";
  glide();
  lift(to, fromSlider);
}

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

/** Lifts the sheet by hand. The picture is flat, so pulling it apart goes back to the page itself. */
function pull(to, fromSlider) {
  stop();
  if (step === "draw" && to > 0) show("open", to, fromSlider);
  else lift(to, fromSlider);
}

// A press on the slider can be a tap, the start of a drag, or a thumb that scrolls the page. The sheet waits until it is
// clear which: a scroll leaves it alone, a tap lets it glide, and a drag takes it along.
let press = null;
range.addEventListener("pointerdown", (event) => { press = { x: event.clientX, touch: event.pointerType === "touch", drag: false, value: null }; });
range.addEventListener("pointermove", (event) => { if (press && Math.abs(event.clientX - press.x) > 5) press.drag = true; });
range.addEventListener("input", () => {
  const value = Number(range.value);
  if (press?.drag) {
    pull(value, true);
    sheet.classList.add("drag");
  } else if (press?.touch) {
    press.value = value;
    range.value = goal;
  } else pull(value, true);
});
addEventListener("pointerup", () => {
  sheet.classList.remove("drag");
  if (press && !press.drag && press.value !== null) pull(press.value, true);
  press = null;
});
addEventListener("pointercancel", () => {
  if (press) setRange(goal);
  press = null;
});
range.addEventListener("keydown", (event) => {
  // A hundredth at a time would take a hundred presses.
  const way = { ArrowRight: 1, ArrowUp: 1, ArrowLeft: -1, ArrowDown: -1 }[event.key];
  if (!way) return;
  event.preventDefault();
  pull(Math.min(Math.max(Math.round(goal * 10 + way) / 10, 0), 1), true);
});
all(".pull button").forEach((button) => button.addEventListener("click", () => pull(Number(button.dataset.to))));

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

// First the page lies flat, then it lifts apart. The demo walks through its steps once, when all of its lines are on the
// screen: at a tall desk right away, elsewhere when you have scrolled to them. It stops as soon as you take over.
function play(start) {
  for (const [name, ms] of Object.entries({ open: 0, draw: 1500, add: 4400, tap: 6200 })) timers.push(setTimeout(show, start + ms, name));
}

markLanguage();
if (calm.matches) {
  show("tap");
} else {
  show("open", 0);
  timers.push(setTimeout(lift, 450, 1));
  let landing = true;
  const code = one(".lines");
  const bar = one(".top").offsetHeight;
  new IntersectionObserver(([entry], observer) => {
    if (entry.isIntersecting || touched) observer.disconnect();
    if (entry.isIntersecting && !touched) play(landing ? 800 : 200);
    landing = false;
  }, { rootMargin: `-${bar}px 0px 0px`, threshold: Math.min(0.98, 0.95 * (innerHeight - bar) / code.offsetHeight) }).observe(code);
}
