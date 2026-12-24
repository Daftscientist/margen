// What calls of the JavaScript package cost under Bun on the real engine (bindings/bench.py --engine explains the cases).
// Run it with MARGEN_LIBRARY set to libmargen. Prints one line per case:
//
//     engine bun <direct|handed over> <case> <best> <median>        (nanoseconds per call)
//
// "Handed over" is what a program gets: each call waits for the engine's thread. "Direct" (the argument `direct`) makes
// this JavaScript thread the engine's before the package loads, which the package itself never does, to show what is left
// without the hand-over: the engine's work and the binding's.

import { createRequire } from 'node:module';
import { performance } from 'node:perf_hooks';

const where = process.argv[2] === 'direct' ? 'direct' : 'handed over';
if (where === 'direct') {
  const { dlopen } = await import('bun:ffi');
  const { symbols } = dlopen(process.env.MARGEN_LIBRARY, { margen_init_document_thread: { args: [], returns: 'bool' } });
  if (!symbols.margen_init_document_thread()) throw new Error('the engine already has a thread');
}
// MARGEN_BINDINGS is a bindings folder to measure the package of (another commit's), instead of the one next to this file.
const margen = createRequire(import.meta.url)(process.env.MARGEN_BINDINGS ? `${process.env.MARGEN_BINDINGS}/js/lib` : '../lib');

const ROUNDS = 9;
const ROUND_MILLISECONDS = 50;
const CHUNK = 5000;

const window = new margen.Window({ html: "<!doctype html><main><p id=target class='card wide'>text</p></main>" });
const { document } = window;
const element = document.querySelector('#target');
const parent = document.querySelector('main');
const listening = document.createElement('span');
listening.addEventListener('ping', () => {});
const event = new margen.Event('ping');

let sink;
const cases = {
  'read a number': (count) => { for (let i = 0; i < count; i++) sink = element.nodeType; },
  'read a tag name': (count) => { for (let i = 0; i < count; i++) sink = element.tagName; },
  'read an attribute': (count) => { for (let i = 0; i < count; i++) sink = element.getAttribute('class'); },
  'set an attribute': (count) => { for (let i = 0; i < count; i++) element.setAttribute('title', 'hello, world'); },
  'read a child': (count) => { for (let i = 0; i < count; i++) sink = parent.firstChild; },
  query: (count) => { for (let i = 0; i < count; i++) sink = document.querySelector('#target'); },
  'make an element': (count) => { for (let i = 0; i < count; i++) sink = document.createElement('div'); },
  'call a listener': (count) => { for (let i = 0; i < count; i++) listening.dispatchEvent(event); },
};

// Collected wrappers are released between turns of the event loop, so a long loop pauses now and then (as bench.mjs does).
async function timed(operation, count) {
  const started = performance.now();
  for (let done = 0; done < count; done += CHUNK) {
    operation(Math.min(CHUNK, count - done));
    await new Promise((resolve) => setImmediate(resolve));
  }
  return performance.now() - started;
}

async function measure(operation) {
  let count = 1000;
  while ((await timed(operation, count)) < ROUND_MILLISECONDS / 2) count *= 2;
  const rounds = [];
  for (let round = 0; round < ROUNDS; round++) rounds.push(((await timed(operation, count)) / count) * 1e6);
  return rounds.sort((a, b) => a - b);
}

for (const [name, operation] of Object.entries(cases)) {
  const rounds = await measure(operation);
  console.log(`engine bun ${where} ${name} ${rounds[0].toFixed(0)} ${rounds[ROUNDS >> 1].toFixed(0)}`);
}
process.exit(0);
