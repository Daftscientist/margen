// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
'use strict';

/**
 * Runs one web-platform-tests testharness.js page in Bun on Margen's real engine and prints its results as one line
 * of JSON.
 *
 *   bun page.js --thunks libwptthunks.so --api api.json --wpt WPT_ROOT --page dom/nodes/Node-cloneNode.html
 *               [--load] [--trace FILE] [--timeout-ms 60000]
 *
 * The page is parsed into a Margen window (the style, layout and animations engines on, nothing loaded), and its `window` and `document` are
 * Bun's globals, with every interface of the web API (runtime.js). Elements with an id are window properties, and
 * `document.fonts` is a font set with nothing to load. Then, as a browser does after parsing:
 *
 *  1. Each `<script>` runs in document order with Bun: inline ones, and those whose `src` names a file of the WPT
 *     checkout (`/resources/testharness.js`, the page's own helpers, `/common/...`, `/css/support/...`). In place of
 *     `/resources/testharnessreport.js`, a small adapter turns the page's output off and collects the results through
 *     `add_completion_callback`. A `.any.js` or `.window.js` test is wrapped in the page WPT's server would serve.
 *     Each script's top-level declarations are made global first (classic.js), as a browser shares them between the
 *     scripts of a page.
 *  2. `DOMContentLoaded` is dispatched on the document, then `load` on the window. Event handlers (`onclick`), the
 *     window as an event target and `window.event` are JavaScript's, not the engine's: events.js has them.
 *  3. What the engine queues (mutation records, `slotchange`, `toggle`) runs when nothing else is left to run at a moment,
 *     with `margen_window_run_tasks`, but not before the page's scripts have run. On a page with mutation observers or a
 *     `slotchange` listener it also runs in a microtask after a change, as in a browser.
 *  4. Timers, `requestAnimationFrame` and `performance.now()` run on a virtual clock that only moves when nothing else
 *     is left to run, so promise tests and timeouts finish at once and in the same order every time. Only a script that
 *     reads `performance.now()` in a loop, to wait, sees it move meanwhile; the frames of that time are left out. Frames
 *     are 1/60 s apart. Each moves the window's clock (`margen_window_advance`), which updates the animations and
 *     dispatches their events, and then calls the `requestAnimationFrame` callbacks: the order of a browser's rendering
 *     update. Nothing looks at the real time. The page ends when testharness.js reports completion, when the clock passes
 *     the harness timeout, or when nothing but frames was left for QUIET_MS. `animation.ready` and `animation.finished`
 *     are JavaScript's: animations.js has them.
 *
 * A page or script with `.sub.` in its name is filled in first, as WPT's server does (files.js).
 *
 * With --load the window has the load engine too, and its style sheets, fonts and images come from the checkout, answered as
 * WPT's static file server does: every host name of the test server serves the same files, a `.headers` file beside a
 * file has its headers. Requests for the server's Python handlers fail. The page asks for what it needs whenever nothing else is left
 * to run at a moment of the virtual clock, and `load` waits for it.
 *
 * With --trace, every call into Margen's C interface (and every callback out of it, and what only JavaScript did) is
 * written to FILE as JSON lines: the trace the binding replayers read (docs/TESTING.md, "One test suite, five
 * languages").
 */

const fs = require('fs');
const path = require('path');
const vm = require('vm');
const { load } = require('./runtime.js');
const { rewrite } = require('./classic.js');
const events = require('./events.js');
const { serve, fillIn } = require('./files.js');
const animations = require('./animations.js');

const STATUS = ['PASS', 'FAIL', 'TIMEOUT', 'NOTRUN', 'PRECONDITION_FAILED'];
const HARNESS = ['OK', 'ERROR', 'TIMEOUT', 'PRECONDITION_FAILED'];
const FRAME_MS = 1000 / 60;
/** After this many reads of `performance.now()` without a turn of the event loop, a script is waiting for it to change. */
const BUSY_READS = 1000;
const BUSY_READ_MS = 0.1;
/** How long a page without a timer or a frame callback may wait, on the virtual clock, for the event of an animation. */
const QUIET_MS = 10000;
const ORIGIN = 'http://web-platform.test:8000';

function parseArgs(argv) {
  const out = { timeoutMs: 60000 };
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    const v = () => argv[++i];
    if (a === '--thunks') out.thunks = v();
    else if (a === '--api') out.api = v();
    else if (a === '--wpt') out.wpt = v();
    else if (a === '--page') out.page = v();
    else if (a === '--load') out.load = true;
    else if (a === '--trace') out.trace = v();
    else if (a === '--timeout-ms') out.timeoutMs = Number(v());
    else if (a === '--result') out.result = v();
    else throw new Error('unknown argument ' + a);
  }
  return out;
}

/** The HTML WPT's server serves for a `.any.js` or `.window.js` test, with its `// META:` scripts. */
function wrapperFor(file, text) {
  const metas = [...text.matchAll(/^\/\/ META: *(\w+)=(.*)$/gm)].map((m) => [m[1], m[2].trim()]);
  const title = metas.find(([k]) => k === 'title');
  const scripts = metas.filter(([k]) => k === 'script').map(([, v]) => `<script src="${v}"></script>`);
  return '<!doctype html>\n<meta charset=utf-8>\n' + (title ? `<title>${title[1]}</title>\n` : '') +
    '<script src="/resources/testharness.js"></script>\n<script src="/resources/testharnessreport.js"></script>\n' +
    scripts.join('\n') + `\n<div id=log></div>\n<script src="${path.basename(file)}"></script>\n`;
}

function contentTypeOf(file) {
  if (/\.(xhtml|xht)$/.test(file)) return 'application/xhtml+xml';
  if (/\.(svg|xml)$/.test(file)) return 'application/xml';
  return 'text/html';
}

async function main() {
  const args = parseArgs(process.argv.slice(2));
  const started = Date.now();
  const traceLines = [];
  const counts = { engine: 0, callback: 0, 'js-only': 0, mark: 0 };
  const rt = load(args.thunks, args.api);
  if (args.trace) {
    rt.setTracer((step) => {
      counts[step.t] = (counts[step.t] || 0) + 1;
      traceLines.push(JSON.stringify(step));
    });
  }

  const pageFile = path.join(args.wpt, args.page);
  const isWrapped = /\.(any|window)\.js$/.test(args.page);
  const written = fs.readFileSync(pageFile, 'utf8');
  const source = args.page.includes('.sub.') ? fillIn(written, new URL(args.page, ORIGIN + '/')) : written;
  const html = isWrapped ? wrapperFor(args.page, source) : source;
  const pageUrl = new URL(isWrapped ? args.page.replace(/\.js$/, '.html') : args.page, ORIGIN + '/');
  const { windowPointer, document } = rt.createWindow(html, pageUrl.href, isWrapped ? 'text/html' : contentTypeOf(args.page),
    { load: args.load ? rt.loadHook(giveFile) : null });

  // ---- The clock -------------------------------------------------------------------------------------------------
  let now = 0;
  let frame = 0;                  // the frames so far: the last one was at frame * FRAME_MS
  let nextTimer = 1;
  const timers = new Map();       // id -> { at, fn, args, interval }
  let frameCallbacks = new Map(); // id -> fn, for the next frame
  let calledNow = frameCallbacks; // those of the frame in progress
  const realSetImmediate = setImmediate;
  const errors = [];   // the first uncaught errors, kept in the result to say why a page failed

  // ---- The window ------------------------------------------------------------------------------------------------
  const g = globalThis;
  const windowObject = g;
  let done = null;

  // Bun's own AbortController and AbortSignal stay: the engine's cannot abort (abort(reason) takes `any`, which its C
  // interface leaves out), and testharness.js aborts each test's controller when the test ends.
  const KEEP_BUN = new Set(['AbortController', 'AbortSignal']);
  for (const cls of rt.classes.values()) if (!KEEP_BUN.has(cls.name)) g[cls.name] = cls;
  for (const [name, holder] of Object.entries(rt.staticHolders)) g[name] = holder;
  const documentPrototype = rt.classes.get('margen_document').prototype;
  Object.defineProperty(documentPrototype, 'defaultView', {
    get() { return this === document ? windowObject : null; }, configurable: true,
  });
  Object.defineProperty(documentPrototype, 'location', {
    get() { return this === document ? location : null; }, configurable: true,
  });
  // The window loads no fonts (Margen's are bundled, and nothing is fetched), so the document's font set is always
  // loaded: `document.fonts.ready` resolves at once. The engine's FontFaceSet is not in its C interface.
  const fonts = {
    status: 'loaded', size: 0,
    load: () => Promise.resolve([]), check: () => true,
    addEventListener() {}, removeEventListener() {}, forEach() {}, has: () => false,
    [Symbol.iterator]: function* () {},
  };
  fonts.ready = Promise.resolve(fonts);
  Object.defineProperty(documentPrototype, 'fonts', {
    get() { return this === document ? fonts : undefined; }, configurable: true,
  });

  const location = {
    href: pageUrl.href, origin: pageUrl.origin, protocol: pageUrl.protocol, host: pageUrl.host,
    hostname: pageUrl.hostname, port: pageUrl.port, pathname: pageUrl.pathname, search: pageUrl.search, hash: pageUrl.hash,
    toString() { return this.href; }, reload() {}, assign() {}, replace() {},
  };

  const props = {
    window: windowObject, self: windowObject, top: windowObject, parent: windowObject, frames: windowObject,
    opener: null, frameElement: null, name: '', closed: false, length: 0,
    document, location,
    innerWidth: rt.windowNumber('inner_width', windowPointer),
    innerHeight: rt.windowNumber('inner_height', windowPointer),
    devicePixelRatio: rt.windowNumber('device_pixel_ratio', windowPointer),
    getComputedStyle: (element, pseudo) => rt.getComputedStyle(windowPointer, element, pseudo),
    matchMedia: (query) => rt.matchMedia(windowPointer, query),
    setTimeout: (fn, ms, ...rest) => addTimer(fn, ms, rest, false),
    setInterval: (fn, ms, ...rest) => addTimer(fn, ms, rest, true),
    clearTimeout: (id) => timers.delete(id),
    clearInterval: (id) => timers.delete(id),
    requestAnimationFrame: (fn) => { const id = nextTimer++; frameCallbacks.set(id, fn); return id; },
    cancelAnimationFrame: (id) => { frameCallbacks.delete(id); calledNow.delete(id); },
    postMessage() {},
    focus() {}, blur() {}, scrollTo() {}, scrollBy() {}, scroll() {},
  };
  for (const [k, v] of Object.entries(props)) {
    Object.defineProperty(g, k, { value: v, writable: true, configurable: true, enumerable: true });
  }
  let reads = 0;   // of performance.now() since the event loop last turned
  g.performance = { now: () => (++reads > BUSY_READS ? now += BUSY_READ_MS : now), timeOrigin: 0, mark() {}, measure() {} };

  function addTimer(fn, ms, rest, interval) {
    const id = nextTimer++;
    const delay = Math.max(0, Number(ms) || 0);
    timers.set(id, { at: now + delay, delay, fn, args: rest, interval, order: id });
    return id;
  }

  // Events, event handlers and the window as an event target (events.js).
  const eventLayer = events.install({
    window: g, document, reportError, isWrapper: rt.isWrapper,
    prototypeOf: (idl) => [...rt.classes.values()].find((cls) => cls.name === idl).prototype,
  });
  const animationLayer = animations.install({
    advance: (ms) => rt.advance(windowPointer, ms), DOMException, reportError,
    prototypeOf: (idl) => [...rt.classes.values()].find((cls) => cls.name === idl).prototype,
  });
  rt.setAroundListener((event, target, run) => animationLayer.aroundListener(() => eventLayer.withCurrentEvent(event, target, run)));
  for (const [k, v] of Object.entries({ addEventListener: eventLayer.addToWindow, removeEventListener: eventLayer.removeFromWindow,
    dispatchEvent: eventLayer.dispatchToWindow })) {
    Object.defineProperty(g, k, { value: v, writable: true, configurable: true, enumerable: true });
  }

  let reporting = false;
  function reportError(error) {
    const message = error && error.message !== undefined ? String(error.message) : String(error);
    if (errors.length < 5) errors.push(String(error && error.stack ? error.stack : message).slice(0, 600));
    if (reporting) return;   // as a browser does: an error of an error listener is not reported to them again
    reporting = true;
    eventLayer.dispatchToWindow({ type: 'error', message, error, filename: '', lineno: 0, colno: 0, preventDefault() {} });
    reporting = false;
  }
  rt.setAroundTasks(animationLayer.whileEngineCalls);
  rt.setExceptionReporter(reportError);
  process.on('unhandledRejection', (reason, promise) => {
    eventLayer.dispatchToWindow({ type: 'unhandledrejection', reason, promise, preventDefault() {} });
  });
  process.on('uncaughtException', (e) => reportError(e));

  // The adapter in place of testharnessreport.js: no output into the page, results to us.
  g.__margenComplete = (tests, status) => {
    done = {
      harness: HARNESS[status.status] || String(status.status), message: status.message || null,
      tests: tests.map((t) => ({ name: t.name, status: STATUS[t.status] || String(t.status), message: t.message || null })),
    };
  };
  const REPORT = 'setup({ output: false });\n' +
    'add_completion_callback(function (tests, status) { __margenComplete(tests, status); });\n' +
    'add_result_callback(function (test) { if (typeof __margenMark === "function") __margenMark(test); });\n';
  g.__margenMark = (test) => {
    rt.traceMark({ test: test.name, status: STATUS[test.status] });
  };

  const PageEvent = g.Event;   // a page may delete or replace the global

  // Elements with an id are properties of the window, as in a browser (named access on the Window object). The names are
  // the ids the page has when its scripts start and those its text gives elsewhere: in a template, in markup that a
  // script writes, in `element.id = 'target'`. Such a name is undefined as long as no element has it.
  const ids = new Set([...document.querySelectorAll('[id]')].map((element) => element.getAttribute('id')));
  for (const [, id] of html.matchAll(/\bid\s*=\s*\\?["'`]?([A-Za-z_$][\w$]*)/g)) ids.add(id);
  for (const id of ids) {
    if (id && !(id in g)) {
      // A script that assigns the name (a `var` or a function of the same name) replaces it, as in a browser.
      Object.defineProperty(g, id, {
        get: () => document.getElementById(id) ?? undefined,
        set: (value) => Object.defineProperty(g, id, { value, writable: true, configurable: true, enumerable: true }),
        configurable: true,
      });
    }
  }

  // Whether the page's own scripts ever call the engine: the first web API call with one of them on the stack, not
  // counting what this file and testharness.js call for themselves. A page that never does has tested nothing of
  // Margen's, whatever its tests say (run.py, is_enrolled). A page that loads also tests it by asking for a file (giveFile).
  let callsEngine = false;
  rt.watchCalls(() => {
    // "at name (file:line:column)"; the frames of this layer and of Bun itself are passed over.
    const script = new Error().stack.split('\n').slice(1).find((frame) => !frame.includes(__dirname) && !/\(?native\b/.test(frame));
    callsEngine ||= script !== undefined && !script.includes('/resources/testharness.js');
    return callsEngine;
  });

  // `new Image(width, height)`: the bindings of a browser make an <img> of the page's document. Only a window that loads has
  // a use for it: elsewhere the image would never arrive.
  if (args.load) {
    g.Image = function Image(width, height) {
      if (!new.target) throw new TypeError("Constructor Image requires 'new'");
      const image = document.createElement('img');
      if (width !== undefined) image.width = width;
      if (height !== undefined) image.height = height;
      return image;
    };
    g.Image.prototype = rt.classes.get('margen_html_image_element').prototype;
  }

  // ---- Scripts ---------------------------------------------------------------------------------------------------
  // document.currentScript is the script element that is running (the engine runs none, so it would say null).
  let runningScript = null;
  Object.defineProperty(rt.classes.get('margen_document').prototype, 'currentScript', {
    get() { return this === document ? runningScript : null; }, configurable: true,
  });
  const scripts = [...document.querySelectorAll('script')];
  eventLayer.scanPage(html);
  const ran = [];
  for (const script of scripts) {
    const type = (script.getAttribute('type') || '').trim().toLowerCase();
    if (type && !/^(text|application)\/(x-)?(java|ecma)script$/.test(type) && type !== 'text/javascript;charset=utf-8') continue;
    const src = script.getAttribute('src');
    let code = null, name;
    if (src !== null) {
      const resolved = new URL(src, pageUrl);
      if (resolved.origin !== ORIGIN || resolved.search) { ran.push('skipped ' + src); continue; }
      if (resolved.pathname === '/resources/testharnessreport.js') { code = REPORT; name = 'testharnessreport.js (adapter)'; } else {
        const file = path.join(args.wpt, decodeURIComponent(resolved.pathname));
        if (!file.startsWith(path.resolve(args.wpt)) || !fs.existsSync(file)) { ran.push('missing ' + src); continue; }
        code = fs.readFileSync(file, 'utf8');
        if (file.includes('.sub.')) code = fillIn(code, resolved);
        name = resolved.pathname;
      }
    } else {
      code = script.textContent;
      name = args.page + ' (inline script)';
    }
    if (document.body && document.body.contains(script)) eventLayer.bodyParsed();
    runningScript = script;
    try {
      vm.runInThisContext(rewrite(code), { filename: name });
    } catch (e) {
      reportError(e);
    }
    runningScript = null;
    // The page was parsed at once, so what it left waiting (the toggle event of a `<details open>`) may be meant for a
    // handler that a later script sets. It waits for all of them.
    await runReactions();
  }

  eventLayer.bodyParsed();
  await settle();

  // ---- Loading ends ----------------------------------------------------------------------------------------------
  try {
    document.dispatchEvent(new PageEvent('DOMContentLoaded', { bubbles: true }));
  } catch (e) { reportError(e); }
  await settle();
  if (args.load) await loadFiles();
  let loadEvent;
  try { loadEvent = new PageEvent('load'); } catch (e) { loadEvent = { type: 'load' }; }
  eventLayer.dispatchToWindow(loadEvent);

  // ---- The event loop on the virtual clock -----------------------------------------------------------------------
  const realDeadline = started + args.timeoutMs;
  let quietUntil = now + QUIET_MS;
  while (!done && Date.now() < realDeadline) {
    await settle();
    if (args.load) await loadFiles();
    if (done) break;
    let next = null;
    for (const [id, t] of timers) if (!next || t.at < next[1].at || (t.at === next[1].at && t.order < next[1].order)) next = [id, t];
    if (next || frameCallbacks.size) quietUntil = now + QUIET_MS;
    else if (now >= quietUntil) break;
    if (!next || (frame + 1) * FRAME_MS < next[1].at) {
      await runFrame();
      continue;
    }
    const [id, t] = next;
    now = Math.max(now, t.at);
    if (t.interval) { t.at = now + Math.max(1, t.delay); t.order = nextTimer++; } else timers.delete(id);
    try {
      if (typeof t.fn === 'function') t.fn(...t.args); else vm.runInThisContext(String(t.fn));
    } catch (e) { reportError(e); }
  }
  await settle();

  const result = done || { harness: 'TIMEOUT', message: Date.now() >= realDeadline ? 'the page ran past the real-time limit' : 'nothing left to run and testharness.js did not complete', tests: [] };
  result.page = args.page;
  result.ms = Date.now() - started;
  result.virtual_ms = Math.round(now);
  result.scripts = ran;
  result.errors = errors;
  result.calls_engine = callsEngine;
  if (args.trace) {
    result.steps = counts;
    fs.writeFileSync(args.trace, traceLines.join('\n') + (traceLines.length ? '\n' : ''));
  }
  rt.setTracer(null);
  writeResult(args, result);
  rt.releaseWindow(windowPointer);
  process.exit(0);

  /** The answer to one request of the page. Asking for a file is the engine's work, so it is under test from here on. */
  function giveFile(url) {
    callsEngine = true;
    return serve(args.wpt, url);
  }

  /** Gives the page the files it asks for, until it asks for none. Its events' listeners may add more. */
  async function loadFiles() {
    for (let round = 0; round < 100 && !done; round++) {
      if (rt.pollLoaded(windowPointer)) break;
      await settle();
    }
    await settle();
  }

  /**
   * One frame, in the order of the HTML standard's "update the rendering": the animations and their events, then the
   * callbacks of requestAnimationFrame. An animation the page started since the last frame is ready in that one, whose time
   * the window still has: `ready` is resolved before the time moves on.
   */
  async function runFrame() {
    if (animationLayer.startsAnimations) {
      animationLayer.moveClock(0);
      await settle();
      if (done) return;
    }
    const last = frame * FRAME_MS;
    // The next frame after now: usually the one after the last, and a later one when a script waited in a loop.
    frame = Math.max(frame + 1, Math.ceil(now / FRAME_MS - 1e-6));
    now = frame * FRAME_MS;
    animationLayer.moveClock(now - last);
    await settle();
    calledNow = frameCallbacks;
    frameCallbacks = new Map();
    for (const fn of calledNow.values()) {
      try { fn(now); } catch (e) { reportError(e); }
      animations.drainMicrotasks();
    }
  }

  /**
   * Lets every queued promise reaction run (a real macrotask turn of Bun's own loop), then the engine's waiting tasks,
   * until neither has anything left.
   */
  async function settle() {
    for (let round = 0; round < 100; round++) {
      await runReactions();
      if (!rt.runTasks()) break;
    }
  }

  async function runReactions() {
    reads = 0;
    await new Promise((resolve) => realSetImmediate(resolve));
  }
}

/** The result goes to a file (--result): a page may print anything, and Bun may exit before a pipe is drained. */
function writeResult(args, result) {
  const text = JSON.stringify(result) + '\n';
  if (args.result) fs.writeFileSync(args.result, text); else process.stdout.write(text);
}

main().catch((e) => {
  const args = { result: process.argv[process.argv.indexOf('--result') + 1] };
  if (process.argv.indexOf('--result') < 0) delete args.result;
  writeResult(args, { page: process.argv[process.argv.indexOf('--page') + 1], harness: 'CRASH', message: String(e && e.stack || e), tests: [] });
  process.exit(0);
});
