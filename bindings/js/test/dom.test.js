'use strict';

/*
 * Tests of the Node package against the C test double (bindings/testdouble), which stands in for the real library.
 * Run: test/run.sh  (it builds the test double and both addons, then runs node --expose-gc --test).
 *
 * Node frees a wrapper's engine object when the garbage collector drops it, which happens after the test has let go of
 * it and some time later, so the tests ask the collector to run and wait until the counters settle.
 */

const assert = require('node:assert/strict');
const { afterEach, beforeEach, describe, test } = require('node:test');

assert.ok(typeof global.gc === 'function', 'run with node --expose-gc (test/run.sh does)');
assert.ok(process.env.MARGEN_NODE_ADDON, 'MARGEN_NODE_ADDON must name the built addon (test/run.sh sets it)');
const counters = require(process.env.MARGEN_TESTDOUBLE_ADDON);   // test-only functions of the test double
const margen = require('../lib');

/** Collects garbage until `count()` returns `expected` (finalizers run in a later turn of the event loop). */
async function settle(count, expected, what) {
  let actual;
  for (let attempt = 0; attempt < 100; attempt++) {
    global.gc();
    await new Promise((resolve) => setImmediate(resolve));
    actual = count();
    if (actual === expected) return;
  }
  assert.equal(actual, expected, what);
}

const settleObjects = (expected, what) => settle(counters.liveObjects, expected, what || 'live engine objects');

beforeEach(async () => {
  margen.load();
  await settleObjects(0, 'objects leaked by an earlier test');
});

afterEach(async () => {
  await settleObjects(0, 'this test leaked objects');
  assert.equal(counters.liveStrings(), 0, 'this test leaked strings');
  assert.equal(counters.wrongThreadCalls(), 0);
});

// A listener's function is kept alive by the engine until the listener dies, and JavaScript gives every closure made in
// one function the same scope object. A listener made inside a test body therefore keeps everything that any other
// closure of that body mentions alive, a loop the collector cannot see (see the README). Listeners that do nothing are
// made here, outside the test bodies.
const noop = () => {};
// Likewise an error caught from a listener remembers the objects of the call that threw it, so the list of reported
// errors is kept outside the test bodies and emptied by the test that fills it.
const reportedErrors = [];
const collectError = (error) => reportedErrors.push(error);
const makeListener = () => new margen.EventListener(noop);

describe('the library', () => {
  test('the ABI version matches and load is idempotent', () => {
    assert.equal(margen.ABI_VERSION, 1);
    assert.equal(margen.load(), margen.load());
  });

  test('a missing addon is reported with what to do', () => {
    // In a child process, so that this process keeps the addon the other tests use.
    const { spawnSync } = require('node:child_process');
    const child = spawnSync(process.execPath, ['-e', "require('./lib/node/runtime').load('/nonexistent/margen.node')"], {
      cwd: require('node:path').join(__dirname, '..'),
      encoding: 'utf8',
    });
    assert.notEqual(child.status, 0);
    assert.match(child.stderr, /was not found.*MARGEN_NODE_ADDON/s);
  });
});

describe('handles', () => {
  test('create and navigate', () => {
    const document = new margen.Window().document;
    const div = document.createElement('div');
    assert.equal(div.tagName, 'DIV');
    assert.equal(div.firstChild, null);
    const same = document.appendChild(div);
    assert.ok(same.equals(div), 'appendChild returns the same object');
    assert.notEqual(same, div, 'as a second wrapper');
    assert.ok(document.hasChildNodes());
    assert.ok(document.firstChild.equals(div));
  });

  test('handles are released when the wrapper is collected', async () => {
    let document = new margen.Window().document;
    let div = document.createElement('div');
    assert.equal(counters.liveObjects(), 2);
    div = null;
    document = null;
    await settleObjects(0);
  });

  test('the tree keeps children alive', async () => {
    let document = new margen.Window().document;
    document.appendChild(document.createElement('p'));
    let child = document.firstChild;
    document = null;
    await settleObjects(1, 'the wrapper alone keeps the detached element alive: the document owned it, nothing else did');
    assert.equal(child.nodeName, 'P');
    child = null;
  });

  test('downcast', async () => {
    const document = new margen.Window().document;
    const element = document.createElement('span');
    const asNode = document.appendChild(element);
    assert.ok(asNode instanceof margen.Node);
    assert.ok(!(asNode instanceof margen.Element), 'a wrapper has the class of the interface that returned it');
    const again = margen.Element.downcast(asNode);
    assert.ok(again instanceof margen.Element);
    assert.equal(again.tagName, 'SPAN');
    assert.equal(margen.Element.downcast(document), null, 'a document is not an element');
    assert.ok(margen.Document.downcast(document) instanceof margen.Document);
  });

  test('an element is a node and an event target', () => {
    const document = new margen.Window().document;
    const element = document.createElement('div');
    assert.ok(element instanceof margen.Node);
    assert.ok(element instanceof margen.EventTarget);
    assert.equal(element.nodeName, 'DIV', 'a Node member, through an Element');
    document.appendChild(element);
  });

  test('handles cannot be made directly', () => {
    assert.throws(() => new margen.Element(), TypeError);
    assert.throws(() => new margen.Node(Symbol('forged'), {}), TypeError);
  });

  test('arguments are checked', () => {
    const document = new margen.Window().document;
    assert.throws(() => document.appendChild({}), TypeError);
    assert.throws(() => document.appendChild(null), TypeError);
    assert.throws(() => document.appendChild(new margen.Event('x')), /not a Node/);
  });
});

describe('strings', () => {
  test('attributes round-trip UTF-8', () => {
    const div = new margen.Window().document.createElement('div');
    const text = 'héllo 世界 \u{1F600}';
    div.id = text;
    assert.equal(div.id, text);
    div.setAttribute('data-x', '');
    assert.equal(div.getAttribute('data-x'), '', 'empty is not null');
  });

  test('null string', () => {
    const div = new margen.Window().document.createElement('div');
    assert.equal(div.getAttribute('missing'), null);
  });

  test('attribute names are case-insensitive', () => {
    const div = new margen.Window().document.createElement('div');
    div.setAttribute('Title', 't');
    assert.equal(div.getAttribute('TITLE'), 't');
  });

  test('strings are passed with their length', () => {
    const document = new margen.Window().document;
    document.createElement('a');
    // The test double checks every byte of a name. If the binding stopped at the NUL ("a") this would succeed.
    assert.throws(() => document.createElement('a\0b'), margen.InvalidCharacterError);
  });

  test('values are converted like DOMString', () => {
    const div = new margen.Window().document.createElement('div');
    div.id = 42;
    assert.equal(div.id, '42');
    div.id = undefined;
    assert.equal(div.id, 'undefined', 'WebIDL: undefined is the text "undefined"');
    assert.throws(() => { div.id = Symbol('no'); }, TypeError);
  });

  test('a lone surrogate does not fail', () => {
    const div = new margen.Window().document.createElement('div');
    div.id = 'a\ud800b';
    assert.equal(div.id[0], 'a');
    assert.equal(div.id, 'a�b', 'it becomes U+FFFD, as TextEncoder does');
  });

  test('sequences of strings', () => {
    const div = new margen.Window().document.createElement('div');
    const classes = div.classList;
    classes.add('a', 'b', 'a');
    assert.equal(classes.value, 'a b');
    assert.equal(classes.length, 2);
    classes.add();
    assert.equal(div.getAttribute('class'), 'a b', 'the list is a live view of the attribute');
  });
});

describe('errors', () => {
  test('invalid character', () => {
    const document = new margen.Window().document;
    assert.throws(() => document.createElement('not a name'), (error) => {
      assert.ok(error instanceof margen.InvalidCharacterError);
      assert.ok(error instanceof margen.DomException);
      assert.ok(error instanceof Error);
      assert.equal(error.code, 5);
      assert.equal(error.name, 'InvalidCharacterError');
      assert.equal(error.message, 'The string contains invalid characters.');
      return true;
    });
  });

  test('hierarchy request', () => {
    const document = new margen.Window().document;
    const parent = document.createElement('div');
    const child = document.createElement('div');
    parent.appendChild(child);
    assert.throws(() => child.appendChild(parent), margen.HierarchyRequestError);
  });

  test('SyntaxError keeps its web name without hiding the global one', () => {
    const div = new margen.Window().document.createElement('div');
    assert.throws(() => div.classList.add(''), (error) => {
      assert.ok(error instanceof margen.SyntaxError);
      assert.ok(!(error instanceof globalThis.SyntaxError));
      assert.equal(error.code, 12);
      assert.equal(error.name, 'SyntaxError');
      return true;
    });
  });

  test('a failed call changes nothing', () => {
    const classes = new margen.Window().document.createElement('div').classList;
    classes.add('ok');
    assert.throws(() => classes.add('fine', 'has space'), margen.InvalidCharacterError);
    assert.equal(classes.value, 'ok');
  });

  test('an unknown code is a plain DomException', () => {
    const error = require('../lib/errors').errorFor(9999, 'Mystery', 'unknown to these bindings');
    assert.equal(error.constructor, margen.DomException);
    assert.equal(error.code, 9999);
  });

  test('WebIDL TypeError and RangeError are the JavaScript ones', () => {
    const { errorFor } = require('../lib/errors');
    assert.ok(errorFor(200, 'TypeError', 'bad') instanceof TypeError);
    assert.ok(errorFor(201, 'RangeError', 'bad') instanceof RangeError);
  });
});

describe('dictionaries and unions', () => {
  test('EventInit', () => {
    const document = new margen.Window().document;
    assert.equal(new margen.Event('click').bubbles, false, 'no dictionary: the defaults');
    assert.equal(new margen.Event('click', { bubbles: true }).bubbles, true);
    assert.equal(new margen.Event('click', {}).bubbles, false);
    assert.equal(new margen.Event('click', null).bubbles, false);
    assert.equal(new margen.Event('click', { bubbles: 1 }).bubbles, true, 'ToBoolean');
  });

  test('a union takes a dictionary, a boolean, null or nothing', () => {
    const document = new margen.Window().document;
    const div = document.createElement('div');
    const calls = [];
    const listener = new margen.EventListener((event) => calls.push(event.type));
    div.addEventListener('a', listener, { once: true });
    div.addEventListener('b', listener, true);
    div.addEventListener('c', listener, null);
    div.addEventListener('d', listener);
    for (const name of ['a', 'a', 'b']) div.dispatchEvent(new margen.Event(name));
    assert.deepEqual(calls, ['a', 'b'], "'a' was once; 'b' ran once");
  });

  test('a union rejects other types', () => {
    const div = new margen.Window().document.createElement('div');
    const listener = makeListener();
    assert.throws(() => div.addEventListener('a', listener, 'capture'), /expected one of/);
  });

  test('a function can stand in for a listener', () => {
    const document = new margen.Window().document;
    const div = document.createElement('div');
    let seen = 0;
    div.addEventListener('x', () => { seen++; });
    div.dispatchEvent(new margen.Event('x'));
    assert.equal(seen, 1);
  });
});

describe('callbacks', () => {
  test('the listener receives the event', () => {
    const document = new margen.Window().document;
    const div = document.createElement('div');
    const seen = [];
    const weakDiv = new WeakRef(div);   // a closure holding its own target would be a loop the collector cannot see
    div.addEventListener('click', new margen.EventListener((event) => {
      seen.push([event.type, event instanceof margen.Event, event.currentTarget.equals(weakDiv.deref())]);
    }));
    assert.equal(div.dispatchEvent(new margen.Event('click')), true);
    assert.deepEqual(seen, [['click', true, true]]);
  });

  test('an event may be kept after the callback', () => {
    const document = new margen.Window().document;
    const div = document.createElement('div');
    const kept = [];
    div.addEventListener('x', (event) => kept.push(event));
    div.dispatchEvent(new margen.Event('x'));
    assert.equal(kept[0].type, 'x', 'the wrapper holds its own reference');
  });

  test('an exception in a listener is reported and dispatch goes on', () => {
    const document = new margen.Window().document;
    const div = document.createElement('div');
    const order = [];
    margen.setCallbackErrorHandler(collectError);
    try {
      div.addEventListener('x', () => { order.push('bad'); throw new Error('boom'); });
      div.addEventListener('x', () => order.push('good'));
      div.dispatchEvent(new margen.Event('x'));
    } finally {
      margen.setCallbackErrorHandler();
    }
    assert.deepEqual(order, ['bad', 'good']);
    assert.equal(reportedErrors.length, 1);
    assert.equal(reportedErrors[0].message, 'boom');
    reportedErrors.length = 0;
  });

  test('a listener needs a function', () => {
    assert.throws(() => new margen.EventListener('not a function'), TypeError);
  });

  test('the callback is freed with the listener', async () => {
    // The listener keeps its function alive through a native reference; the function holds a token whose collection
    // shows when that reference was dropped.
    const registry = { collected: 0 };
    const finalization = new FinalizationRegistry(() => { registry.collected++; });
    let document = new margen.Window().document;
    let div = document.createElement('div');
    (() => {
      const token = {};
      finalization.register(token, 'token');
      div.addEventListener('x', () => token);
    })();
    for (let i = 0; i < 5; i++) {
      global.gc();
      await new Promise((resolve) => setImmediate(resolve));
    }
    assert.equal(registry.collected, 0, 'the target keeps the listener, and the listener its function, alive');
    div = null;
    document = null;
    await settleObjects(0);
    for (let i = 0; i < 20 && registry.collected === 0; i++) {
      global.gc();
      await new Promise((resolve) => setImmediate(resolve));
    }
    assert.equal(registry.collected, 1, 'the engine freed the user data when the listener died');
  });

  test('a listener may change the tree', () => {
    const document = new margen.Window().document;
    const div = document.createElement('div');
    div.addEventListener('x', (event) => {
      margen.Node.downcast(event.currentTarget).appendChild(document.createElement('i'));
    });
    div.dispatchEvent(new margen.Event('x'));
    assert.ok(div.hasChildNodes());
  });
});

describe('threads', () => {
  test('a release on another thread runs at once, through the hand-over, and is not queued', async () => {
    let document = new margen.Window().document;
    let div = document.createElement('div');
    assert.equal(counters.liveObjects(), 2);
    // Another thread drops one reference of the div, as a finalizer on a pool thread would.
    const { kHandle } = require('../lib/node/runtime');
    counters.releaseFromOtherThread(div[kHandle]);
    assert.equal(counters.pendingReleases(), 0, 'nothing waits in the queue');
    assert.equal(counters.liveObjects(), 2, 'the release dropped the extra reference only');
    div = null;
    document = null;
  });

  test('worker threads each load the addon and use documents of their own at the same time', async () => {
    const { Worker } = require('node:worker_threads');
    const source = `
      const { parentPort, workerData } = require('node:worker_threads');
      const margen = require(workerData.lib);
      const document = new margen.Window().document;
      const root = document.createElement('div');
      let wrong = 0;
      for (let n = 0; n < 200; n += 1) {
        const child = document.createElement('span');
        child.setAttribute('data-n', String(n));
        root.appendChild(child);
        root.classList.add('c' + workerData.index + '-' + n);
        if (child.getAttribute('data-n') !== String(n)) wrong += 1;
        try { document.createElement('two words'); wrong += 1; } catch (error) {
          if (error.name !== 'InvalidCharacterError') wrong += 1;
        }
      }
      parentPort.postMessage({ wrong, classes: root.classList.length });
    `;
    const lib = require.resolve('../lib');
    const results = await Promise.all(Array.from({ length: 6 }, (_, index) => new Promise((resolve, reject) => {
      const worker = new Worker(source, { eval: true, workerData: { lib, index } });
      worker.once('message', resolve);
      worker.once('error', reject);
    })));
    for (const result of results) assert.deepEqual(result, { wrong: 0, classes: 200 });
  });

  test('a listener runs on the thread that dispatched, and may call the library again', async () => {
    const { Worker } = require('node:worker_threads');
    const source = `
      const { parentPort, workerData, threadId } = require('node:worker_threads');
      const margen = require(workerData.lib);
      const document = new margen.Window().document;
      const target = document.createElement('p');
      let heardOn = null;
      target.addEventListener('ping', (event) => {
        heardOn = threadId;
        margen.Element.downcast(event.currentTarget).id = 'heard';
      });
      target.dispatchEvent(new margen.Event('ping'));
      parentPort.postMessage({ heardOn, threadId, id: target.id });
    `;
    const lib = require.resolve('../lib');
    const result = await new Promise((resolve, reject) => {
      const worker = new Worker(source, { eval: true, workerData: { lib } });
      worker.once('message', resolve);
      worker.once('error', reject);
    });
    assert.equal(result.heardOn, result.threadId);
    assert.notEqual(result.threadId, 0);
    assert.equal(result.id, 'heard');
  });
});

describe('cost', () => {
  test('what a call costs from the JavaScript thread, and through an Async variant', async () => {
    const document = new margen.Window().document;
    const div = document.createElement('div');
    const calls = 20000;
    for (let i = 0; i < 2000; i += 1) div.tagName; // warm up
    const started = process.hrtime.bigint();
    for (let i = 0; i < calls; i += 1) div.tagName;
    const readNs = Number(process.hrtime.bigint() - started) / calls;
    const asyncCalls = 2000;
    const asyncStarted = process.hrtime.bigint();
    for (let i = 0; i < asyncCalls; i += 1) await div.getAttributeAsync('a');
    const asyncNs = Number(process.hrtime.bigint() - asyncStarted) / asyncCalls;
    console.log(`cost node element.tagName: ${readNs.toFixed(0)} ns; element.getAttributeAsync awaited: ${asyncNs.toFixed(0)} ns`);
    assert.ok(readNs < 1e6 && asyncNs < 1e7);
  });
});

describe('promises', () => {
  test('an Async variant returns a promise for the result, and a failure rejects it', async () => {
    const document = new margen.Window().document;
    const element = await document.createElementAsync('section');
    await element.setAttributeAsync('data-x', 'héllo');
    assert.equal(await element.getAttributeAsync('data-x'), 'héllo');
    assert.equal(await element.getAttributeAsync('missing'), null);
    await assert.rejects(() => document.createElementAsync('two words'), (error) => {
      assert.ok(error instanceof margen.DomException);
      assert.equal(error.name, 'InvalidCharacterError');
      return true;
    });
    assert.equal((await document.createElementAsync('div')).tagName, 'DIV', 'the queue goes on after a failure');
  });

  test('calls run in the order they were started, and the event loop gets turns between them', async () => {
    const document = new margen.Window().document;
    const classes = document.createElement('div').classList;
    let timers = 0;
    const timer = setInterval(() => { timers += 1; }, 1);
    // A fast machine finishes a few batches before the first timer is due, so go on until one has run: a queue that kept
    // the event loop to itself would never let it.
    const deadline = Date.now() + 10000;
    let batches = 0;
    while (batches < 5 || (timers === 0 && Date.now() < deadline)) {
      const first = batches * 40;
      await Promise.all(Array.from({ length: 40 }, (_, n) => classes.addAsync('t' + (first + n))));
      batches += 1;
    }
    clearInterval(timer);
    assert.equal(classes.value, Array.from({ length: batches * 40 }, (_, n) => 't' + n).join(' '));
    assert.ok(timers > 0, 'timers ran while the calls were waiting for their turns');
  });

  test('runAsync runs several calls in one turn and returns what they return', async () => {
    const document = new margen.Window().document;
    const length = await margen.runAsync(() => {
      const classes = document.createElement('div').classList;
      for (let n = 0; n < 100; n += 1) classes.add('c' + n);
      return classes.length;
    });
    assert.equal(length, 100);
    await assert.rejects(margen.runAsync(() => { throw new RangeError('from the call'); }), RangeError);
  });
});
