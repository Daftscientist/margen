// Per-call overhead of the JavaScript package, under Bun (bun:ffi) or Node (the Node-API addon). Run it with bench.sh. Prints one line per case:
//
//     bench <node|bun> <case> <nanoseconds per operation>
//
// The cases are the same in every language (bindings/bench.py explains them). The test double does almost no work, so
// the numbers are the cost of the binding itself: argument conversion, the foreign call and wrapping the result.

import { createRequire } from 'node:module';
import { performance } from 'node:perf_hooks';

const require = createRequire(import.meta.url);
const margen = require('../lib');

margen.load();
const language = margen.backend();
const TARGET_MILLISECONDS = 250;
const CHUNK = 20000;

// Wrappers are released by the garbage collector, whose finalizers run between turns of the event loop: a long loop that
// makes wrappers must pause now and then, or nothing is freed until it ends. Every case runs in chunks, so all are alike.
const pause = () => new Promise((resolve) => setImmediate(resolve));

async function run(operation, count) {
  const started = performance.now();
  for (let done = 0; done < count; done += CHUNK) {
    operation(Math.min(CHUNK, count - done));
    await pause();
    margen.drainReleaseQueue();
  }
  return performance.now() - started;
}

async function measure(operation) {
  let count = CHUNK;
  let elapsed = await run(operation, count);
  while (elapsed < TARGET_MILLISECONDS / 4) {
    count *= 4;
    elapsed = await run(operation, count);
  }
  let best = elapsed / count;
  for (let round = 0; round < 3; round++) best = Math.min(best, (await run(operation, count)) / count);
  return best * 1e6;
}

const { document } = new margen.Window();
const element = document.createElement('div');
document.appendChild(element);
const target = document.createElement('span');
target.addEventListener('ping', language === 'node' ? new margen.EventListener(() => {}) : () => {});
const event = new margen.Event('ping');
// The cheapest call there is, on the function each runtime makes for it.
const { abiVersion } = language === 'node' ? require('../lib/node/runtime').native : require('../lib/bun/library').core;

const cases = [
  ['no-op call', (count) => { for (let i = 0; i < count; i++) abiVersion(); }],
  ['string round trip', (count) => { for (let i = 0; i < count; i++) { element.id = 'hello, world'; element.id; } }],
  ['handle retain and release', (count) => { for (let i = 0; i < count; i++) document.firstChild; }],
  ['callback', (count) => { for (let i = 0; i < count; i++) target.dispatchEvent(event); }],
];
for (const [name, operation] of cases) {
  console.log(`bench ${language} ${name} ${(await measure(operation)).toFixed(0)}`);
}
process.exit(0);
