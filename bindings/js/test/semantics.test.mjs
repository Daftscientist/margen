// Bun semantics: how the package behaves under JavaScript's own rules, not only what the calls return. The shared suite
// (conformance.mjs) checks that Bun behaves like every other language; this checks what only JavaScript has: the garbage
// collector and finalizers, identity of wrappers, errors as Error subclasses, callbacks that throw, objects that outlive
// their window, and the event loop (microtasks, timers) between calls into an engine that has a thread of its own.
//
//   MARGEN_LIBRARY=... bun test/semantics.test.mjs
//
// Exits non-zero when a check fails. The library counts live objects and strings (margen_testing_*), as in the shared suite.

import assert from 'node:assert/strict';
import { createRequire } from 'node:module';
import { dlopen } from 'bun:ffi';

const require = createRequire(import.meta.url);
assert.ok(process.versions.bun, 'this file runs under Bun');
assert.ok(process.env.MARGEN_LIBRARY, 'MARGEN_LIBRARY must name the library');
const margen = require('../lib');
margen.load();

const { symbols } = dlopen(process.env.MARGEN_LIBRARY, {
  margen_testing_enable: { args: [], returns: 'void' },
  margen_testing_live_objects: { args: [], returns: 'i32' },
  margen_testing_live_strings: { args: [], returns: 'i32' },
  margen_testing_wrong_thread_calls: { args: [], returns: 'i32' },
});
symbols.margen_testing_enable();
const live = () => symbols.margen_testing_live_objects();

const turn = () => new Promise((resolve) => setImmediate(resolve));
/** Runs the collector until `done()` holds (finalizers run in a later turn of the event loop). */
async function collectUntil(done) {
  for (let attempt = 0; attempt < 100 && !done(); attempt += 1) {
    Bun.gc(true);
    await turn();
  }
}

let passed = 0;
async function check(name, body) {
  const before = live();
  try {
    await body();
    await collectUntil(() => live() === before);
    assert.equal(live(), before, 'the check leaked engine objects');
  } catch (error) {
    console.error(`FAILED ${name}`);
    throw error;
  }
  passed += 1;
  console.log(`ok ${name}`);
}

await check('wrappers the program drops are released by the collector', async () => {
  let document = new margen.Window().document;
  let elements = Array.from({ length: 50 }, () => document.createElement('span'));
  assert.equal(live(), 51);
  elements = null;
  await collectUntil(() => live() === 1);
  assert.equal(live(), 1, 'only the document is left');
  document = null;
});

await check('a wrapper is weakly held: the collector may take it once nothing refers to it', async () => {
  const document = new margen.Window().document;
  let element = document.createElement('div');
  const weak = new WeakRef(element);
  element = null;
  await collectUntil(() => weak.deref() === undefined);
  assert.equal(weak.deref(), undefined);
});

await check('one object of the engine is one JavaScript object, as in a page', async () => {
  const document = new margen.Window().document;
  const element = document.createElement('div');
  const node = document.appendChild(element);
  assert.strictEqual(node, element);
  assert.strictEqual(document.firstChild, element);
  assert.ok(node.equals(element));
  const other = document.createElement('div');
  assert.notStrictEqual(node, other);
  assert.ok(!node.equals(other));
});

await check('an object outlives the window that made it', async () => {
  let window = new margen.Window();
  const document = window.document;
  const element = document.createElement('p');
  document.appendChild(element);
  window = null;
  Bun.gc(true);
  await turn();
  assert.equal(element.tagName, 'P');
  assert.ok(document.hasChildNodes());
});

await check('errors are Errors, and DomExceptions with the web name and code', async () => {
  const document = new margen.Window().document;
  try {
    document.createElement('two words');
    assert.fail('did not throw');
  } catch (error) {
    assert.ok(error instanceof Error);
    assert.ok(error instanceof margen.DomException);
    assert.equal(error.name, 'InvalidCharacterError');
    assert.equal(typeof error.stack, 'string');
  }
  assert.equal(document.createElement('ok').tagName, 'OK', 'the failure left the document usable');
});

await check('a listener that throws is reported and the others still run', async () => {
  const document = new margen.Window().document;
  const div = document.createElement('div');
  const calls = [];
  const reported = [];
  const original = console.error;
  console.error = (...args) => reported.push(args.join(' '));
  try {
    div.addEventListener('ping', () => {
      calls.push(1);
      throw new Error('from the listener');
    });
    div.addEventListener('ping', () => calls.push(2));
    div.dispatchEvent(new margen.Event('ping'));
  } finally {
    console.error = original;
  }
  assert.deepEqual(calls, [1, 2]);
  assert.ok(reported.some((line) => line.includes('from the listener')), `reported: ${reported}`);
});

await check('a listener that refers to its target weakly lets both go', async () => {
  let document = new margen.Window().document;
  let div = document.createElement('div');
  const weak = new WeakRef(div);
  div.addEventListener('ping', () => weak.deref()?.tagName);
  div.dispatchEvent(new margen.Event('ping'));
  div = null;
  await collectUntil(() => live() === 1);
  assert.equal(live(), 1, 'only the document is left');
  // The document is used again here, so the collector cannot take it early (it would make the count 0, not 1).
  assert.equal(document.nodeName, '#document');
  document = null;
});

await check('promises and timers run between calls, and an async function can await between them', async () => {
  const document = new margen.Window().document;
  const root = document.createElement('div');
  const tokens = root.classList;
  let ticks = 0;
  const timer = setInterval(() => { ticks += 1; }, 1);
  const order = [];
  await Promise.all([1, 2, 3].map(async (task) => {
    for (let n = 0; n < 20; n += 1) {
      tokens.add(`t${task}-${n}`);
      order.push(task);
      await new Promise((resolve) => setTimeout(resolve, 0));
    }
  }));
  clearInterval(timer);
  assert.equal(tokens.length, 60);
  assert.ok(ticks > 0, 'the event loop was not blocked');
  assert.ok(order.slice(0, 3).some((task, index, all) => task !== all[0]), 'the tasks took turns');
});

await check('strings: UTF-16 in JavaScript, UTF-8 in the engine, with lone surrogates replaced', async () => {
  const document = new margen.Window().document;
  const div = document.createElement('div');
  div.setAttribute('data-x', 'héllo € 😀');
  assert.equal(div.getAttribute('data-x'), 'héllo € 😀');
  div.setAttribute('data-y', 'a\ud800b');
  assert.equal(div.getAttribute('data-y'), 'a�b');
  assert.equal(div.getAttribute('missing'), null, 'null is not the empty string');
});

assert.equal(symbols.margen_testing_live_strings(), 0, 'strings leaked');
assert.equal(symbols.margen_testing_wrong_thread_calls(), 0, 'calls were made from the wrong thread');
console.log(`bun semantics: ${passed} checks passed`);
