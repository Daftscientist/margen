// Checks of what is particular to Bun: bun test/bun.test.mjs (with MARGEN_LIBRARY set).
// The behaviour every language shares is in conformance.mjs; this file is about how the package loads.

import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';

const require = createRequire(import.meta.url);
const here = path.dirname(fileURLToPath(import.meta.url));
const library = process.env.MARGEN_LIBRARY;
assert.ok(library, 'MARGEN_LIBRARY must name the library (the test double)');
assert.ok(process.versions.bun, 'this file runs under Bun');

let passed = 0;
function check(name, body) {
  try {
    body();
  } catch (error) {
    console.error(`FAILED ${name}`);
    throw error;
  }
  passed += 1;
  console.log(`ok ${name}`);
}

check('Bun calls the library through bun:ffi by itself', () => {
  const margen = require('../lib');
  assert.equal(margen.backend(), 'bun');
  const document = new margen.Window().document;
  const div = document.createElement('div');
  div.classList.add('card', 'wide');
  assert.equal(div.classList.value, 'card wide');
  assert.equal(div.tagName, 'DIV');
});

check('a document is a node is an event target', () => {
  const margen = require('../lib');
  const document = new margen.Window().document;
  assert.ok(document instanceof margen.Node);
  assert.ok(document instanceof margen.EventTarget);
});

check('a failing call throws the web platform error', () => {
  const margen = require('../lib');
  const document = new margen.Window().document;
  assert.throws(() => document.createElement('not a name'), (error) => error instanceof margen.DOMException && error.name === 'InvalidCharacterError');
});

check('a program using the package still works after bun build --compile', () => {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'margen-compile-'));
  try {
    const entry = path.join(directory, 'app.js');
    fs.writeFileSync(entry, `
      const margen = require(${JSON.stringify(path.join(here, '..', 'lib'))});
      const document = new margen.Window().document;
      const p = document.createElement('p');
      p.id = 'caf\\u00e9';
      document.appendChild(p);
      console.log(margen.backend() + ' ' + p.tagName + ' ' + p.id);
    `);
    const executable = path.join(directory, process.platform === 'win32' ? 'app.exe' : 'app');
    // In the program's folder: Bun writes the executable to the current one and renames it, which fails between file systems.
    const built = Bun.spawnSync([process.execPath, 'build', '--compile', entry, '--outfile', executable], { cwd: directory });
    assert.equal(built.exitCode, 0, built.stderr.toString());
    const ran = Bun.spawnSync([executable], { env: { ...process.env, MARGEN_LIBRARY: library } });
    assert.equal(ran.exitCode, 0, ran.stderr.toString());
    assert.equal(ran.stdout.toString().trim(), 'bun P café');
  } finally {
    fs.rmSync(directory, { recursive: true, force: true });
  }
});

check('MARGEN_BACKEND=node under Bun asks for the addon instead of failing quietly', () => {
  const ran = Bun.spawnSync(
    [process.execPath, '-e', "try { require(process.env.PACKAGE_LIB).load(); console.log('loaded') } catch (e) { console.log(e.message) }"],
    { env: { ...process.env, PACKAGE_LIB: path.join(here, '..', 'lib'), MARGEN_BACKEND: 'node', MARGEN_NODE_ADDON: path.join(os.tmpdir(), 'no-such-addon.node') } },
  );
  assert.match(ran.stdout.toString(), /MARGEN_NODE_ADDON|addon/);
});

check('an unknown MARGEN_BACKEND is refused', () => {
  const ran = Bun.spawnSync(
    [process.execPath, '-e', "try { require(process.env.PACKAGE_LIB).load() } catch (e) { console.log(e.message) }"],
    { env: { ...process.env, PACKAGE_LIB: path.join(here, '..', 'lib'), MARGEN_BACKEND: 'wasm' } },
  );
  assert.match(ran.stdout.toString(), /MARGEN_BACKEND/);
});

async function checkAsync(name, body) {
  try {
    await body();
  } catch (error) {
    console.error(`FAILED ${name}`);
    throw error;
  }
  passed += 1;
  console.log(`ok ${name}`);
}

// The engine runs on a thread of its own (docs/BINDINGS.md, section 18): each call from the JavaScript thread is handed to
// it and waits a few microseconds. These checks are about how that sits with the event loop.

await checkAsync('async tasks that take turns build one document', async () => {
  const margen = require('../lib');
  const document = new margen.Window().document;
  const root = document.createElement('div');
  document.appendChild(root);
  const tokens = root.classList;
  await Promise.all(
    Array.from({ length: 8 }, async (_, index) => {
      for (let n = 0; n < 40; n += 1) {
        tokens.add(`t${index}-${n}`);
        await Promise.resolve(); // yield: the other tasks run between this task's calls
      }
    }),
  );
  assert.equal(tokens.length, 8 * 40);
});

await checkAsync('the Async variants and runAsync give promises, in the order the calls were started', async () => {
  const margen = require('../lib');
  const document = new margen.Window().document;
  const element = await document.createElementAsync('section');
  await element.setAttributeAsync('data-x', 'héllo');
  assert.equal(await element.getAttributeAsync('data-x'), 'héllo');
  await assert.rejects(() => document.createElementAsync('two words'), (error) => error.name === 'InvalidCharacterError');
  const classes = document.createElement('div').classList;
  await Promise.all(Array.from({ length: 100 }, (_, n) => classes.addAsync(`t${n}`)));
  assert.equal(classes.value, Array.from({ length: 100 }, (_, n) => `t${n}`).join(' '));
  assert.equal(await margen.runAsync(() => classes.length), 100);
});

await checkAsync('timers and promises run between engine calls, and a listener runs on the JavaScript thread', async () => {
  const margen = require('../lib');
  const document = new margen.Window().document;
  const div = document.createElement('div');
  let ticks = 0;
  const timer = setInterval(() => { ticks += 1; }, 1);
  let heardOn = null;
  div.addEventListener('ping', () => { heardOn = 'the JavaScript thread'; });
  const started = performance.now();
  while (performance.now() - started < 30) {
    div.setAttribute('a', 'b');
    await new Promise((resolve) => setTimeout(resolve, 0));
  }
  clearInterval(timer);
  assert.ok(ticks > 3, `the event loop kept running between calls (${ticks} ticks)`);
  div.dispatchEvent(new margen.Event('ping'));
  assert.equal(heardOn, 'the JavaScript thread', 'the callback ran before dispatchEvent returned, on this thread');
});

await checkAsync('workers use documents of their own at the same time, and their listeners run on them', async () => {
  // Every worker is another JavaScript thread with its own copy of the package; they all share the engine's one thread.
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'margen-workers-'));
  const workers = [];
  try {
    const script = path.join(directory, 'worker.cjs');
    fs.writeFileSync(script, `
      const margen = require(${JSON.stringify(path.join(here, '..', 'lib'))});
      self.onmessage = (message) => {
        const document = new margen.Window().document;
        const root = document.createElement('div');
        let wrong = 0;
        let heard = 0;
        root.addEventListener('ping', () => { heard += 1; root.id = 'heard'; });
        for (let n = 0; n < 200; n += 1) {
          const child = document.createElement('span');
          child.setAttribute('data-n', String(n));
          root.appendChild(child);
          root.classList.add('c' + message.data + '-' + n);
          if (child.getAttribute('data-n') !== String(n)) wrong += 1;
          try { document.createElement('two words'); wrong += 1; } catch (error) {
            if (error.name !== 'InvalidCharacterError') wrong += 1;
          }
          root.dispatchEvent(new margen.Event('ping'));
        }
        postMessage({ wrong, heard, id: root.id, classes: root.classList.length });
      };
    `);
    const ask = (worker, index) => new Promise((resolve, reject) => {
      worker.onmessage = (message) => resolve(message.data);
      worker.onerror = (error) => reject(new Error(error.message));
      worker.postMessage(index);
    });
    // One after the other first, so that each has made the functions it calls: Bun may crash when several threads make
    // functions of bun:ffi at the same time (docs/KNOWN-ISSUES.md, KI-50).
    const results = [];
    for (let index = 0; index < 6; index += 1) {
      workers.push(new Worker(script));
      results.push(await ask(workers[index], index));
    }
    results.push(...await Promise.all(workers.map(ask)));
    for (const result of results) assert.deepEqual(result, { wrong: 0, heard: 200, id: 'heard', classes: 200 });
  } finally {
    for (const worker of workers) worker.terminate();
    fs.rmSync(directory, { recursive: true, force: true });
  }
});

await checkAsync('what a call costs from the JavaScript thread (never the engine thread)', async () => {
  const margen = require('../lib');
  const div = new margen.Window().document.createElement('div');
  div.id = 'x';
  for (let i = 0; i < 2000; i += 1) div.tagName; // warm up
  const calls = 20000;
  const started = performance.now();
  for (let i = 0; i < calls; i += 1) div.tagName;
  const readNs = ((performance.now() - started) * 1e6) / calls;
  const setStarted = performance.now();
  for (let i = 0; i < calls; i += 1) div.setAttribute('a', 'b');
  const setNs = ((performance.now() - setStarted) * 1e6) / calls;
  console.log(`bun per call from the JavaScript thread: element.tagName ${readNs.toFixed(0)} ns, element.setAttribute ${setNs.toFixed(0)} ns`);
  assert.ok(readNs < 1e6 && setNs < 1e6);
});

console.log(`bun: ${passed} checks passed`);
