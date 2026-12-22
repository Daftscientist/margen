// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The demo on the home page. The code comes from programs that ran (docs/site/programs, "demo"), and "Draw it" shows
// the picture that Margen drew. The sheet copies what the program does to the page, step by step.

const demo = JSON.parse(one("#demo").textContent);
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
let timers = [];
const stop = () => { timers.forEach(clearTimeout); timers = []; };

// The chip follows the tile (or the sheet) while things move.
let until = 0;
let following = false;
function follow(ms) {
  until = Math.max(until, performance.now() + ms);
  if (following) return;
  following = true;
  requestAnimationFrame(function move() {
    const target = (step === "draw" ? sheet : lemon).getBoundingClientRect();
    const frame = see.getBoundingClientRect();
    const half = chip.offsetWidth / 2 + 6;
    // On a phone the tile is small: the chip goes lower, so that the tile's name stays in view.
    const [across, down] = frame.width < 500 ? [0.05, 1.3] : [0.2, 1.08];
    const x = target.left - frame.left + target.width * (step === "draw" ? 0.5 : across);
    chip.style.left = `${Math.min(Math.max(x, half), frame.width - half)}px`;
    chip.style.top = `${step === "draw" ? Math.max(target.top - frame.top, 24) : target.top - frame.top + target.height * down}px`;
    following = performance.now() < until;
    if (following) requestAnimationFrame(move);
  });
}

function lift(to) {
  sheet.style.setProperty("--open", to);
  range.value = to;
  range.style.setProperty("--v", to);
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
  if (step === "open" || step === "draw") stage.classList.remove("sold");
  chip.textContent = step === "tap" && stage.classList.contains("sold") ? "Sold" : SAYS[step];
  if (moved) lift(step === "draw" ? 0 : 1);
  glide();
  follow(1400);
}

/** Colours a line of code and lets it break where a reader would break it. */
function paint(code) {
  const safe = code.replace(/&/g, "&amp;").replace(/</g, "&lt;");
  return safe
    .replace(/"[^"]*"/g, "<i>$&</i>")
    .replace(/\b([a-zA-Z_]+)(?=\()/g, "<u>$1</u>")
    .replace(/\((?!\))/g, "(<wbr>")
    .replace(/(\.|-&gt;|::)(?=<u>)/g, "<wbr>$1")
    .replace(/_/g, "_<wbr>");
}

function showLanguage(chosen, animate) {
  const { name, file, steps, calls } = demo[chosen];
  all(".langs a").forEach((a) => a.setAttribute("aria-pressed", a.dataset.lang === chosen));
  one(".tab img").src = `assets/logos/${chosen}.svg`;
  one(".tab .file").textContent = file;
  one(".tab .read").textContent = `${name} quickstart`;
  lines.forEach((line, n) => {
    const code = one("code", line);
    code.innerHTML = paint(steps[n]);
    if (animate && !calm.matches) code.animate([{ opacity: 0, transform: "translateY(6px)" }, { opacity: 1, transform: "none" }], { duration: 260, delay: n * 35, fill: "backwards", easing: "cubic-bezier(.2,.8,.2,1)" });
  });
  all(".g3 code").forEach((code, n) => { code.textContent = calls[n] ?? ""; });
  glide();
}

all(".langs a").forEach((a) => {
  // With this script the links are buttons that change the demo and every link below it.
  a.setAttribute("role", "button");
  a.addEventListener("click", (event) => {
    if (event.metaKey || event.ctrlKey || event.shiftKey) return;
    event.preventDefault();
    chooseLanguage(a.dataset.lang);
    showLanguage(a.dataset.lang, true);
  });
  a.addEventListener("keydown", (event) => { if (event.key === " ") { event.preventDefault(); a.click(); } });
});

lines.forEach((line) => line.addEventListener("click", () => { stop(); show(line.dataset.step); }));

lemon.addEventListener("click", () => {
  stop();
  const sold = stage.classList.toggle("sold");
  show("tap");
  if (sold && !calm.matches) one(".fruit", lemon).animate([{ translate: "0 0 0" }, { translate: "0 0 46px" }, { translate: "0 0 0" }], { duration: 480, easing: "ease-in-out" });
});

range.addEventListener("input", () => {
  stop();
  // The picture is flat; pulling the page apart goes back to the page itself.
  if (step === "draw") { step = "open"; stage.dataset.step = step; show("open"); }
  sheet.classList.add("drag");
  sheet.style.setProperty("--open", range.value);
  range.style.setProperty("--v", range.value);
  follow(100);
});
range.addEventListener("change", () => sheet.classList.remove("drag"));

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
if ("IntersectionObserver" in window) {
  new IntersectionObserver((entries, observer) => {
    if (entries.some((e) => e.isIntersecting)) { flow.classList.add("in"); observer.disconnect(); }
  }, { threshold: 0.35 }).observe(flow);
} else flow.classList.add("in");

// First the page lies flat, then it lifts apart and the demo walks to its last step, unless you take over.
showLanguage(currentLanguage(), false);
if (calm.matches) {
  show("tap");
} else {
  sheet.classList.add("drag");
  lift(0);
  show("open");
  requestAnimationFrame(() => requestAnimationFrame(() => sheet.classList.remove("drag")));
  timers.push(
    setTimeout(() => { lift(1); follow(1400); }, 450),
    setTimeout(() => show("draw"), 2300),
    setTimeout(() => show("add"), 4300),
    setTimeout(() => show("tap"), 5900),
  );
}
