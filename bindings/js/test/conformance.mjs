// Runs the shared conformance suite (bindings/conformance/cases.json) against the JavaScript package, on whichever
// backend the runtime picks: Node with the Node-API addon, or Bun with bun:ffi. Both run this one file, so the two
// backends are held to exactly the same behaviour as every other language.
//
// The suite lists what every binding must do; this file is JavaScript's half: it reads the cases and carries out each
// step with the JavaScript API. The vocabulary is described in bindings/conformance/README.md. The result of every case is
// written to the file named by MARGEN_CONFORMANCE_REPORT, which bindings/conformance/check.py reads.
//
//   Node:  MARGEN_NODE_ADDON=... MARGEN_TESTDOUBLE_ADDON=... node --expose-gc test/conformance.mjs
//   Bun:   MARGEN_LIBRARY=... bun test/conformance.mjs

import { createRequire } from 'node:module';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const require = createRequire(import.meta.url);
const here = path.dirname(fileURLToPath(import.meta.url));
const margen = require('../lib');
const { kHandle } = require('../lib/runtime');
const suite = JSON.parse(fs.readFileSync(path.join(here, '..', '..', 'conformance', 'cases.json'), 'utf8'));

margen.load();
const LANGUAGE = margen.backend();   // 'node' or 'bun': the suite names its languages the same way

// ---------------------------------------------------------------------------------------------------------------------
// What the library counts for tests (margen_testing_*): live objects and strings, queued releases, the thread rule
// ---------------------------------------------------------------------------------------------------------------------

function testingCounters() {
  if (LANGUAGE === 'node') {
    // A second addon, only for tests; it also drops a reference from a thread of its own, which JavaScript cannot do.
    const addon = require(process.env.MARGEN_TESTDOUBLE_ADDON);
    return {
      'liveObjects': addon.liveObjects,
      'liveStrings': addon.liveStrings,
      'pendingReleases': addon.pendingReleases,
      'wrongThreadCalls': addon.wrongThreadCalls,
      'dropOnOtherThread': (wrapper) => addon.releaseFromOtherThread(wrapper[kHandle]),
    };
  }
  const { dlopen } = require('bun:ffi');
  const { symbols } = dlopen(process.env.MARGEN_LIBRARY, {
    margen_testing_enable: { args: [], returns: 'void' },
    margen_testing_live_objects: { args: [], returns: 'i32' },
    margen_testing_live_strings: { args: [], returns: 'i32' },
    margen_testing_pending_releases: { args: [], returns: 'i32' },
    margen_testing_wrong_thread_calls: { args: [], returns: 'i32' },
  });
  symbols.margen_testing_enable();
  return {
    'liveObjects': symbols.margen_testing_live_objects,
    'liveStrings': symbols.margen_testing_live_strings,
    'pendingReleases': symbols.margen_testing_pending_releases,
    'wrongThreadCalls': symbols.margen_testing_wrong_thread_calls,
    'dropOnOtherThread': null,
  };
}
const counters = testingCounters();

const sleep = () => new Promise((resolve) => setImmediate(resolve));

/** Runs the collector and lets the finalizers it queued run (they run in a later turn of the event loop). */
async function collect() {
  if (typeof Bun !== 'undefined') Bun.gc(true);
  else global.gc();
  await sleep();
}

// ---------------------------------------------------------------------------------------------------------------------
// A case's variables, and turning the suite's values into JavaScript values
// ---------------------------------------------------------------------------------------------------------------------

function newContext() {
  return { vars: new Map(), log: [], errors: [], liveCallbacks: 0 };
}

function resolve(ctx, value) {
  if (typeof value === 'string' && value.startsWith('$')) return ctx.vars.get(value);
  if (value !== null && typeof value === 'object' && !Array.isArray(value)) {
    if ('dict' in value) {
      const { dict, ...fields } = value;
      return fields;
    }
    if ('repeat' in value) return value.repeat.repeat(value.times);
    if ('utf16' in value) return String.fromCharCode(...value.utf16);
  }
  return value;
}

/** A listener's callback does what the actions say. Made in a function of its own: see the README on listener loops. */
function makeListener(ctx, actions) {
  const callback = (event) => {
    for (const action of actions) {
      if ('log' in action) {
        if (action.log === 'type') ctx.log.push(event.type);
        else if (action.log === 'currentTargetIs') ctx.log.push(event.currentTarget.equals(ctx.vars.get(action.var)));
        else if (action.log === 'eventClass') ctx.log.push(event.constructor.name);
        else if (action.log === 'text') ctx.log.push(action.text);
      } else if ('keep' in action) {
        ctx.vars.set(action.keep, event);
      } else if ('throw' in action) {
        throw new Error(action.throw);
      } else if ('appendChild' in action) {
        const target = margen.Node.downcast(event.currentTarget);
        target.appendChild(ctx.vars.get(action.document).createElement(action.appendChild));
      }
    }
  };
  ctx.liveCallbacks += 1;
  callbackFreed.register(callback, ctx);   // not a WeakRef: reading one keeps its target alive until the job ends
  return new margen.EventListener(callback);
}

/** Counts the callbacks a case made that the collector has not yet found. */
const callbackFreed = new FinalizationRegistry((ctx) => {
  ctx.liveCallbacks -= 1;
});

const OPERATIONS = {
  'Document.new': () => new margen.Window().document,   // an empty HTML document
  'Document.createElement': (ctx, on, a) => on.createElement(...a),
  'Node.nodeName': (ctx, on) => on.nodeName,
  'Node.firstChild': (ctx, on) => on.firstChild,
  'Node.hasChildNodes': (ctx, on) => on.hasChildNodes(),
  'Node.appendChild': (ctx, on, a) => on.appendChild(...a),
  'Element.tagName': (ctx, on) => on.tagName,
  'Element.id': (ctx, on) => on.id,
  'Element.setId': (ctx, on, a) => { on.id = a[0]; },
  'Element.getAttribute': (ctx, on, a) => on.getAttribute(...a),
  'Element.setAttribute': (ctx, on, a) => on.setAttribute(...a),
  'Element.classList': (ctx, on) => on.classList,
  'DOMTokenList.add': (ctx, on, a) => on.add(...a),
  'DOMTokenList.value': (ctx, on) => on.value,
  'DOMTokenList.length': (ctx, on) => on.length,
  'EventTarget.addEventListener': (ctx, on, a) => on.addEventListener(...a),
  'EventTarget.dispatchEvent': (ctx, on, a) => on.dispatchEvent(...a),
  'Event.new': (ctx, on, a) => new margen.Event(...a),
  'Event.type': (ctx, on) => on.type,
  'Event.bubbles': (ctx, on) => on.bubbles,
  'Event.currentTarget': (ctx, on) => on.currentTarget,
  'EventListener.new': (ctx, on, a, step) => makeListener(ctx, step.args[0]),
  'Node.downcast': (ctx, on, a) => margen.Node.downcast(...a),
  'Element.downcast': (ctx, on, a) => margen.Element.downcast(...a),
  'Document.downcast': (ctx, on, a) => margen.Document.downcast(...a),
  'sameObject': (ctx, on, a) => on.equals(a[0]),
  'isA': (ctx, on, a) => on instanceof margen[a[0]],
  // These two take the name of a variable, not its value: handled in runStep.
  'release': null,
  'dropOnOtherThread': null,
  'liveObjects': () => counters.liveObjects(),
  'liveStrings': () => counters.liveStrings(),
  'liveCallbacks': (ctx) => ctx.liveCallbacks,
  'pendingReleases': () => counters.pendingReleases(),
  'wrongThreadCalls': () => counters.wrongThreadCalls(),
  'drainReleaseQueue': () => margen.drainReleaseQueue(),
  'collect': () => collect(),
  'abiVersion': () => margen.ABI_VERSION,
  'log': (ctx) => [...ctx.log],
  'reportedErrors': (ctx) => [...ctx.errors],
};
// Operations whose result is a count that settles after garbage collection.
const SETTLES = new Set(['liveObjects', 'liveCallbacks']);

function describeError(error) {
  if (error instanceof margen.DomException) {
    return { kind: 'DomException', code: error.code, name: error.name, message: error.message };
  }
  if (error instanceof TypeError) return { kind: 'TypeError', message: error.message };
  throw error;
}

function same(actual, expected) {
  return JSON.stringify(actual) === JSON.stringify(expected) && typeof actual === typeof expected;
}

function matches(ctx, actual, expected) {
  if (expected !== null && typeof expected === 'object' && ('startsWith' in expected || 'endsWith' in expected)) {
    return typeof actual === 'string' && actual.startsWith(expected.startsWith ?? '') && actual.endsWith(expected.endsWith ?? '');
  }
  return same(actual, resolve(ctx, expected));
}

async function runStep(ctx, step) {
  const op = step.op;
  if (op === 'release') {
    ctx.vars.delete(step.var);
    await collect();
    return;
  }
  if (op === 'dropOnOtherThread') {
    const wrapper = ctx.vars.get(step.var);
    ctx.vars.delete(step.var);
    counters.dropOnOtherThread(wrapper);
    return;
  }
  const operation = OPERATIONS[op];
  const receiver = 'on' in step ? ctx.vars.get(step.on) : undefined;
  const args = (step.args ?? []).map((arg) => resolve(ctx, arg));
  if ('throws' in step) {
    try {
      await operation(ctx, receiver, args, step);
    } catch (error) {
      const actual = describeError(error);
      for (const [key, want] of Object.entries(step.throws)) {
        if (actual[key] !== want) throw new Error(`${op}: the error's ${key} is ${JSON.stringify(actual[key])}, expected ${JSON.stringify(want)}`);
      }
      return;
    }
    throw new Error(`${op} did not fail`);
  }
  let result = await operation(ctx, receiver, args, step);
  if (SETTLES.has(op) && 'is' in step) {
    for (let attempt = 0; attempt < 100 && !same(result, step.is); attempt++) {
      await collect();
      result = await operation(ctx, receiver, args, step);
    }
  }
  if ('is' in step && !matches(ctx, result, step.is)) {
    throw new Error(`${op}: got ${JSON.stringify(result)}, expected ${JSON.stringify(step.is)}`);
  }
  if ('as' in step) ctx.vars.set(step.as, result);
}

async function settleLive(expected) {
  let live = counters.liveObjects();
  for (let attempt = 0; attempt < 100 && live !== expected; attempt++) {
    await collect();
    live = counters.liveObjects();
  }
  return live;
}

async function runCase(testCase) {
  const ctx = newContext();
  const live = await settleLive(0);
  if (live !== 0) throw new Error(`${live} objects left over from an earlier case`);
  margen.setCallbackErrorHandler((error) => ctx.errors.push(error.message));
  try {
    for (const [index, step] of testCase.steps.entries()) {
      try {
        await runStep(ctx, step);
      } catch (error) {
        throw new Error(`step ${index + 1} (${JSON.stringify(step)}): ${error.message}`);
      }
    }
    ctx.vars.clear();
    const left = await settleLive(0);
    if (left !== 0) throw new Error(`${left} engine objects leaked`);
    if (counters.liveStrings() !== 0) throw new Error('strings leaked');
    if (counters.wrongThreadCalls() !== 0) throw new Error('calls were made off the document thread');
  } finally {
    margen.setCallbackErrorHandler();
    ctx.vars.clear();
  }
}

const lines = [];
let failed = 0;
for (const testCase of suite.cases) {
  const skip = testCase.notApplicable?.[LANGUAGE];
  if (skip) {
    lines.push(`na ${testCase.id} ${skip}`);
    continue;
  }
  try {
    await runCase(testCase);
    lines.push(`ok ${testCase.id}`);
  } catch (error) {
    failed += 1;
    lines.push(`not ok ${testCase.id} ${error.message.split('\n')[0]}`);
    console.error(`FAILED ${testCase.id}: ${error.message}`);
  }
}
const report = process.env.MARGEN_CONFORMANCE_REPORT || path.join(here, '..', 'build', `conformance-${LANGUAGE}.txt`);
fs.mkdirSync(path.dirname(report), { recursive: true });
fs.writeFileSync(report, lines.map((line) => `${line}\n`).join(''));
console.log(`${LANGUAGE}: ${lines.filter((l) => l.startsWith('ok')).length} cases passed, ${failed} failed, ${lines.filter((l) => l.startsWith('na')).length} not applicable`);
process.exit(failed ? 1 : 0);
