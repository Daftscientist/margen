// Runs the shared web suite (bindings/conformance/web-cases.json) through the package under Bun, against the real engine:
// MARGEN_LIBRARY=.../libmargen.so bun test/web-conformance.mjs
//
// The suite's operations are the web API's own members (`Element.querySelector`), so this runner has no list of them: it
// looks each up by name. The result of every case is written to the file named by MARGEN_WEB_CONFORMANCE_REPORT (default:
// build/web-conformance.txt), which bindings/conformance/check.py reads.

import fs from 'node:fs';
import path from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';

const require = createRequire(import.meta.url);
const here = path.dirname(fileURLToPath(import.meta.url));
const margen = require('../lib');
const suite = JSON.parse(fs.readFileSync(path.join(here, '..', '..', 'conformance', 'web-cases.json'), 'utf8'));

margen.load();
const { symbols: counters } = require('bun:ffi').dlopen(process.env.MARGEN_LIBRARY, {
  margen_testing_enable: { args: [], returns: 'void' },
  margen_testing_live_objects: { args: [], returns: 'i32' },
  margen_testing_live_strings: { args: [], returns: 'i32' },
});
counters.margen_testing_enable();

/** What the callbacks wrote since the last "log" step. */
let logged = [];

/**
 * A callback of the suite writes its name and what it was called with. One that runs tasks asks the window to, which must
 * fail, and writes the error's name; one with `path` writes the names of the event's path. One that fails throws its name, and
 * what is reported is written too. It finds the window in `variables`, which the case empties: a callback that held the window
 * would keep it, because the window's document holds the callback.
 */
const makeCallback = ({ callback, runsTasks, fails, path: writesPath }, variables) => (what) => {
  const line = Array.isArray(what) ? [callback, ...what.map((record) => record.type)] : [callback, what.type];
  if (writesPath) line.push(...what.composedPath().map((target) => target.nodeName ?? 'window'));
  if (runsTasks) {
    try {
      variables.get('$window').runTasks();
      line.push('ran');
    } catch (error) {
      line.push(error.name);
    }
  }
  logged.push(line.join(' '));
  if (fails) throw new Error(callback);
};
margen.setCallbackErrorHandler((error) => logged.push(`reported ${error.message}`));

/** The function that makes the value a case writes: a `$variable`, a callback, a dictionary, a date, a list. */
function valueMaker(variables) {
  const value = (v) => {
    if (Array.isArray(v)) return v.map(value);
    if (v?.callback) return makeCallback(v, variables);
    if (v?.date !== undefined) return new Date(v.date);
    if (v?.dict) return Object.fromEntries(Object.entries(v.dict).map(([name, member]) => [name, value(member)]));
    return typeof v === 'string' && v.startsWith('$') ? variables.get(v) : v;
  };
  return value;
}

/** Whether a result is the wanted one: the same object or number, or a list or date with the same content. */
function same(result, wanted) {
  if (Array.isArray(wanted)) return Array.isArray(result) && result.length === wanted.length && wanted.every((item, i) => same(result[i], item));
  if (wanted instanceof Date) return result instanceof Date && result.getTime() === wanted.getTime();
  return result === wanted;
}

function carryOut(step, variables) {
  const value = valueMaker(variables);
  const [owner, member] = step.op.split('.');
  const args = (step.args ?? []).map(value);
  if (step.op === 'downcast') return margen[args[0]].downcast(variables.get(step.on));
  if (member === 'new') return new margen[owner](...args);
  const object = step.on ? variables.get(step.on) : margen[owner];
  if (!(member in object)) throw new Error(`there is no ${step.op}`);
  if ('set' in step) {
    object[member] = value(step.set);
    return undefined;
  }
  return typeof object[member] === 'function' ? object[member](...args) : object[member];
}

function runStep(step, variables) {
  if (step.op === 'log') {
    const lines = logged;
    logged = [];
    if (!Bun.deepEquals(lines, step.is)) throw new Error(`the callbacks wrote ${JSON.stringify(lines)}, expected ${JSON.stringify(step.is)}`);
    return;
  }
  if (step.throws) {
    try {
      carryOut(step, variables);
    } catch (error) {
      // A RangeError or TypeError is JavaScript's own, as on the web, and has no code.
      const own = error.constructor === RangeError || error.constructor === TypeError;
      if (!own && !(error instanceof margen.DOMException)) throw error;
      for (const [key, wanted] of Object.entries(own ? { name: step.throws.name } : step.throws)) {
        if (error[key] !== wanted) throw new Error(`the error's ${key} is ${error[key]}, expected ${wanted}`);
      }
      return;
    }
    throw new Error('it did not fail');
  }
  const result = carryOut(step, variables);
  if ('is' in step) {
    if (!same(result, valueMaker(variables)(step.is))) throw new Error(`got ${JSON.stringify(result)}, expected ${JSON.stringify(step.is)}`);
  }
  if (step.as) {
    if (result === null || result === undefined) throw new Error(`got ${result}, expected an object`);
    variables.set(step.as, result);
  }
}

function runCase(test) {
  const { html, baseURL, width, height, engines } = suite.window;
  const window = new margen.Window({ html, baseURL, width, height, engines: engines.map((name) => new margen[name]()) });
  const variables = new Map([['$window', window], ['$document', window.document]]);
  logged = [];
  try {
    test.steps.forEach((step, index) => {
      try {
        runStep(step, variables);
      } catch (error) {
        throw new Error(`step ${index + 1} ${step.op}: ${error.message}`);
      }
    });
  } finally {
    variables.clear();
  }
}

/** Collects garbage until `done()`, or until it is clear that nothing more goes. */
async function collectUntil(done) {
  for (let attempt = 0; attempt < 50 && !done(); attempt++) {
    Bun.gc(true);
    await new Promise((resolve) => setTimeout(resolve, 1));
  }
}

const lines = [];
let failed = 0;
for (const test of suite.cases) {
  try {
    runCase(test);
    lines.push(`ok ${test.id}`);
  } catch (error) {
    failed += 1;
    lines.push(`not ok ${test.id} ${error.message}`);
    console.error(`FAILED ${test.id}: ${error.message}`);
  }
}

// The collector looks at the stack too, and may take an old address there for a reference. So what is left is counted once,
// for all cases together: only what the case file says is left behind, and at most the page of one more case.
const live = () => counters.margen_testing_live_objects();
const known = suite.cases.filter((test) => test.leavesBehind).length;
await collectUntil(() => live() <= known);
const ONE_PAGE = 12;
if (live() > known * ONE_PAGE + ONE_PAGE || counters.margen_testing_live_strings() !== 0) {
  failed += 1;
  console.error(`FAILED: ${live()} engine objects and ${counters.margen_testing_live_strings()} strings leaked`);
}

const report = process.env.MARGEN_WEB_CONFORMANCE_REPORT || path.join(here, '..', 'build', 'web-conformance.txt');
fs.mkdirSync(path.dirname(report), { recursive: true });
fs.writeFileSync(report, lines.map((line) => `${line}\n`).join(''));
console.log(`bun: ${lines.filter((line) => line.startsWith('ok')).length} cases of the web suite passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
