// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
'use strict';

/**
 * Runs one web-platform-tests testharness.js page in Bun on Margen's real engine and prints its results as one line
 * of JSON.
 *
 *   bun page.js --thunks libwptthunks.so --api api.json --wpt WPT_ROOT --page dom/nodes/Node-cloneNode.html
 *               [--trace FILE] [--timeout-ms 60000]
 *
 * The page is parsed into a Margen window (the style engine on, nothing loaded), and its `window` and `document` are
 * Bun's globals, with every interface of the web API (runtime.js). Elements with an id are window properties, and
 * `document.fonts` is a font set with nothing to load. Then, as a browser does after parsing:
 *
 *  1. Each `<script>` runs in document order with Bun: inline ones, and those whose `src` names a file of the WPT
 *     checkout (`/resources/testharness.js`, the page's own helpers, `/common/...`, `/css/support/...`). In place of
 *     `/resources/testharnessreport.js`, a small adapter turns the page's output off and collects the results through
 *     `add_completion_callback`. A `.any.js` or `.window.js` test is wrapped in the page WPT's server would serve.
 *     Each script's top-level declarations are made global first (classic.js), as a browser shares them between the
 *     scripts of a page.
 *  2. `DOMContentLoaded` is dispatched on the document, then `load` on the window (and `<body onload>`).
 *  3. Mutation observers get their records after each script, timer and frame, and after promise reactions, as at a
 *     browser's microtask checkpoint (the engine queues them; its C interface has no event loop to deliver them).
 *  4. Timers, `requestAnimationFrame` and `performance.now()` run on a virtual clock that only moves when nothing else
 *     is left to run, so promise tests and timeouts finish at once and in the same order every time. Frames are 1/60 s
 *     apart. The page ends when testharness.js reports completion, or when the clock passes the harness timeout.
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

const STATUS = ['PASS', 'FAIL', 'TIMEOUT', 'NOTRUN', 'PRECONDITION_FAILED'];
const HARNESS = ['OK', 'ERROR', 'TIMEOUT', 'PRECONDITION_FAILED'];
const FRAME_MS = 1000 / 60;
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
  const source = fs.readFileSync(pageFile, 'utf8');
  const html = isWrapped ? wrapperFor(args.page, source) : source;
  const pageUrl = new URL(isWrapped ? args.page.replace(/\.js$/, '.html') : args.page, ORIGIN + '/');
  const { windowPointer, document } = rt.createWindow(html, pageUrl.href, isWrapped ? 'text/html' : contentTypeOf(args.page));

  // ---- The clock -------------------------------------------------------------------------------------------------
  let now = 0;
  let nextTimer = 1;
  const timers = new Map();       // id -> { at, fn, args, interval }
  let frameCallbacks = new Map(); // id -> fn
  const realSetImmediate = setImmediate;

  // ---- The window ------------------------------------------------------------------------------------------------
  const g = globalThis;
  const listeners = new Map();    // type -> [{ fn, capture, once }]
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
    setTimeout: (fn, ms, ...rest) => addTimer(fn, ms, rest, false),
    setInterval: (fn, ms, ...rest) => addTimer(fn, ms, rest, true),
    clearTimeout: (id) => timers.delete(id),
    clearInterval: (id) => timers.delete(id),
    requestAnimationFrame: (fn) => { const id = nextTimer++; frameCallbacks.set(id, fn); return id; },
    cancelAnimationFrame: (id) => frameCallbacks.delete(id),
    addEventListener(type, fn, options) {
      if (!fn) return;
      const capture = typeof options === 'boolean' ? options : !!(options && options.capture);
      const list = listeners.get(type) || [];
      if (!list.some((l) => l.fn === fn && l.capture === capture)) list.push({ fn, capture, once: !!(options && options.once) });
      listeners.set(type, list);
    },
    removeEventListener(type, fn, options) {
      const capture = typeof options === 'boolean' ? options : !!(options && options.capture);
      const list = listeners.get(type) || [];
      listeners.set(type, list.filter((l) => !(l.fn === fn && l.capture === capture)));
    },
    dispatchEvent(event) { fireWindowEvent(event.type, event); return true; },
    postMessage() {},
    focus() {}, blur() {}, scrollTo() {}, scrollBy() {}, scroll() {},
  };
  for (const [k, v] of Object.entries(props)) {
    Object.defineProperty(g, k, { value: v, writable: true, configurable: true, enumerable: true });
  }
  g.performance = { now: () => now, timeOrigin: 0, mark() {}, measure() {} };
  g.onerror = null;
  g.onload = null;

  function addTimer(fn, ms, rest, interval) {
    const id = nextTimer++;
    const delay = Math.max(0, Number(ms) || 0);
    timers.set(id, { at: now + delay, delay, fn, args: rest, interval, order: id });
    return id;
  }

  function fireWindowEvent(type, event) {
    for (const l of [...(listeners.get(type) || [])]) {
      if (l.once) windowObject.removeEventListener(type, l.fn, l.capture);
      try {
        if (typeof l.fn === 'function') l.fn.call(windowObject, event); else l.fn.handleEvent(event);
      } catch (e) { reportError(e); }
    }
    const handler = g['on' + type];
    if (typeof handler === 'function' && type !== 'error') {
      try { handler.call(windowObject, event); } catch (e) { reportError(e); }
    }
  }

  const errors = [];   // the first uncaught errors, kept in the result to say why a page failed
  function reportError(error) {
    const message = error && error.message !== undefined ? String(error.message) : String(error);
    if (errors.length < 5) errors.push(String(error && error.stack ? error.stack : message).slice(0, 600));
    if (typeof g.onerror === 'function') {
      try { g.onerror(message, '', 0, 0, error); } catch (e) { /* as a browser does: an error in onerror is dropped */ }
    }
    fireWindowEvent('error', { type: 'error', message, error, filename: '', lineno: 0, colno: 0, preventDefault() {} });
  }
  rt.setExceptionReporter(reportError);
  process.on('unhandledRejection', (reason, promise) => {
    fireWindowEvent('unhandledrejection', { type: 'unhandledrejection', reason, promise, preventDefault() {} });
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

  // Elements with an id are properties of the window, as in a browser (named access on the Window object). The ids
  // are those the page has when its scripts start.
  for (const element of document.querySelectorAll('[id]')) {
    const id = element.getAttribute('id');
    if (id && !(id in g)) {
      // A script that assigns the name (a `var` or a function of the same name) replaces it, as in a browser.
      Object.defineProperty(g, id, {
        get: () => document.getElementById(id),
        set: (value) => Object.defineProperty(g, id, { value, writable: true, configurable: true, enumerable: true }),
        configurable: true,
      });
    }
  }

  // Whether the page's own scripts ever call the engine: the first web API call with one of them on the stack, not
  // counting what this file and testharness.js call for themselves. A page that never does has tested nothing of
  // Margen's, whatever its tests say (run.py, is_enrolled).
  let callsEngine = false;
  rt.watchCalls(() => {
    // "at name (file:line:column)"; the frames of this layer and of Bun itself are passed over.
    const script = new Error().stack.split('\n').slice(1).find((frame) => !frame.includes(__dirname) && !/\(?native\b/.test(frame));
    callsEngine = script !== undefined && !script.includes('/resources/testharness.js');
    return callsEngine;
  });

  // ---- Scripts ---------------------------------------------------------------------------------------------------
  // document.currentScript is the script element that is running (the engine runs none, so it would say null).
  let runningScript = null;
  Object.defineProperty(rt.classes.get('margen_document').prototype, 'currentScript', {
    get() { return this === document ? runningScript : null; }, configurable: true,
  });
  const scripts = [...document.querySelectorAll('script')];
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
        name = resolved.pathname;
      }
    } else {
      code = script.textContent;
      name = args.page + ' (inline script)';
    }
    runningScript = script;
    try {
      vm.runInThisContext(rewrite(code), { filename: name });
    } catch (e) {
      reportError(e);
    }
    runningScript = null;
    await settle();
  }

  // ---- Loading ends ----------------------------------------------------------------------------------------------
  try {
    document.dispatchEvent(new PageEvent('DOMContentLoaded', { bubbles: true }));
  } catch (e) { reportError(e); }
  await settle();
  const body = document.body;
  const onload = body ? body.getAttribute('onload') : null;
  let loadEvent;
  try { loadEvent = new PageEvent('load'); } catch (e) { loadEvent = { type: 'load' }; }
  fireWindowEvent('load', loadEvent);
  if (onload) {
    try { new Function('event', onload).call(windowObject, loadEvent); } catch (e) { reportError(e); }
  }

  // ---- The event loop on the virtual clock -----------------------------------------------------------------------
  const realDeadline = started + args.timeoutMs;
  while (!done && Date.now() < realDeadline) {
    await settle();
    if (done) break;
    let next = null;
    for (const [id, t] of timers) if (!next || t.at < next[1].at || (t.at === next[1].at && t.order < next[1].order)) next = [id, t];
    const nextFrame = frameCallbacks.size ? (Math.floor(now / FRAME_MS) + 1) * FRAME_MS : Infinity;
    if (!next && nextFrame === Infinity) break;
    if (nextFrame < (next ? next[1].at : Infinity)) {
      now = nextFrame;
      const callbacks = frameCallbacks;
      frameCallbacks = new Map();
      for (const fn of callbacks.values()) {
        try { fn(now); } catch (e) { reportError(e); }
      }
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

  /**
   * Lets every queued promise reaction run (a real macrotask turn of Bun's own loop), then delivers the mutation
   * observers' records, as a browser's microtask checkpoint does, until neither has anything left.
   */
  async function settle() {
    for (let round = 0; round < 100; round++) {
      await new Promise((resolve) => realSetImmediate(resolve));
      if (!rt.notifyMutationObservers()) break;
    }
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
