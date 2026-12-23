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

// The chip has two places: at the lemon, and between a flat sheet and the slider, like a caption. It never travels
// between them, where it would hide a tile: it fades out, moves, and comes back when the sheet has arrived.
// `at` is the place and the words it shows now, or "" while it shows nothing.
let at = "";
let hidden = -Infinity;
function placeChip(open, now) {
  const words = stage.classList.contains("sold") ? "Sold" : SAYS[step];
  const flat = step === "draw" || goal < 0.5;
  const there = flat ? open < (step === "draw" ? 0.01 : 0.15) : open > 0.85;
  stage.classList.toggle("flat", step === "draw" && there);
  const want = words && there ? `${flat ? "caption" : "lemon"}: ${words}` : "";
  if (want !== at) {
    if (at) hidden = now;
    at = "";
    chip.classList.remove("on");
    if (!calm.matches && now - hidden < 110) return;
    at = want;
    if (at) { chip.textContent = words; chip.classList.add("on"); }
  }
  if (!at) return;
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
  // Under a dragging finger the sheet is where the handle is; everything else lets it glide.
  sheet.classList.toggle("drag", fromSlider && Boolean(press?.drag));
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
  if (press?.touch && !press.drag) {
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

addEventListener("resize", () => follow(100));
document.fonts.ready.then(() => follow(100));
// The lines change height with the font, the width and the language.
new ResizeObserver(glide).observe(one(".lines"));

// First the page lies flat, then it lifts apart. The demo walks through its steps once, while you can see both the page
// and the code: at a tall desk right away, elsewhere when you have scrolled to them. If you leave before its end, it
// starts again when you are back. It stops for good as soon as you take over.
const STARTS = { open: 0, draw: 1500, add: 4400, tap: 6200 };
const END = 7600;

function playWhenSeen() {
  const parts = [[see, 0.75], [one(".lines"), 0.9]];
  const shown = new Map();
  const bar = one(".top").offsetHeight;
  const room = innerHeight - bar;
  // A screen that is too low for the whole demo asks for the share that fits, unless the page stays while the code scrolls.
  const whole = one(".ed").getBoundingClientRect().bottom - see.getBoundingClientRect().top;
  const fits = getComputedStyle(see).position === "sticky" ? 1 : Math.min(1, room / whole);
  const enough = new Map(parts.map(([part, share]) => [part, fits * Math.min(share, 0.95 * room / part.offsetHeight)]));
  let state = "away";
  const observer = new IntersectionObserver((entries) => {
    for (const { target, intersectionRatio } of entries) shown.set(target, intersectionRatio / enough.get(target));
    const least = Math.min(...shown.values());
    if (touched) observer.disconnect();
    else if (state === "away" && least >= 1) {
      // The wait lets a flick pass by, and the page that has just loaded lift itself first.
      state = "waiting";
      timers.push(setTimeout(() => {
        state = "playing";
        for (const [name, ms] of Object.entries(STARTS)) timers.push(setTimeout(show, ms, name));
        timers.push(setTimeout(() => observer.disconnect(), END));
      }, performance.now() < 800 ? 800 : 250));
    } else if (least < (state === "waiting" ? 1 : 0.6) && state !== "away") {
      timers.forEach(clearTimeout);
      timers = [];
      if (state === "playing") show("open");
      state = "away";
    }
  }, { rootMargin: `-${bar}px 0px 0px`, threshold: Array.from({ length: 51 }, (_, n) => n / 50) });
  parts.forEach(([part]) => observer.observe(part));
  return observer;
}

markLanguage();
if (calm.matches) {
  show("tap");
} else {
  show("open", 0);
  setTimeout(() => { if (step === "open" && !touched) lift(1); }, 450);
  let watching = playWhenSeen();
  // Another size asks for other shares, and nobody watches a page that is hidden: both begin again.
  const again = () => {
    if (touched || step === "tap") return;
    watching.disconnect();
    timers.forEach(clearTimeout);
    timers = [];
    if (step !== "open") show("open");
    if (!document.hidden) watching = playWhenSeen();
  };
  let width = innerWidth;
  addEventListener("resize", () => { if (innerWidth !== width) { width = innerWidth; again(); } });
  document.addEventListener("visibilitychange", again);
  addEventListener("pagehide", again);
  addEventListener("pageshow", (event) => { if (event.persisted) again(); });
}
