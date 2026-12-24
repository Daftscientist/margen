/**
 * The Load engine through the JavaScript package under Bun, against the engine: the shared page of
 * bindings/conformance/loading, whose parts a hook reads from that directory, and what a hook may do: return a promise, use
 * the window, fail, never answer. The test double loads nothing; bindings/conformance/run-engine.sh runs this with
 * MARGEN_LIBRARY naming libmargen.
 */

import assert from 'node:assert/strict';
import { existsSync, readFileSync } from 'node:fs';
import margen from '../lib/index.js';
import loader from '../lib/loader.js';

const { Load, Controls, Recording, Cache, LoadError } = loader;
const site = new URL('../../conformance/loading/', import.meta.url);
const read = (name) => readFileSync(new URL(name, site));
const expected = JSON.parse(read('expected.json'));
const sheet = '<!doctype html><link rel=stylesheet href=a.css><p>x</p>';
const css = (text) => new Response(text, { headers: { 'content-type': 'text/css' } });
const pause = (milliseconds) => new Promise((resolve) => setTimeout(resolve, milliseconds));

function makeWindow(html, load) {
  return new margen.Window({
    html,
    baseURL: expected.base_url,
    width: expected.width,
    engines: [new margen.Style(), new margen.Layout(), load instanceof Load ? load : new Load(load)],
  });
}

const find = (window, selector) => window.document.querySelector(selector);
const width = (window) => find(window, 'p').getBoundingClientRect().width;

function checkPage(window) {
  for (const [selector, want] of Object.entries(expected.boundingClientRect)) {
    const r = find(window, selector).getBoundingClientRect();
    assert.deepEqual([r.x, r.y, r.width, r.height], want, selector);
  }
  for (const [selector, want] of Object.entries(expected.natural)) {
    const image = find(window, selector);
    assert.deepEqual([image.naturalWidth, image.naturalHeight], want, selector);
  }
}

/** Runs `body` and returns what hooks threw meanwhile. */
async function reported(body) {
  const seen = [];
  margen.setCallbackErrorHandler((error) => seen.push(error));
  try {
    await body();
  } finally {
    margen.setCallbackErrorHandler();
  }
  return seen;
}

const tests = {
  async 'the shared page and its replay'() {
    const html = read('index.html').toString();
    const asked = [];
    const record = new Recording();
    const controls = new Controls((request) => {
      const name = request.url.slice(expected.base_url.length);
      asked.push(name);
      if (!existsSync(new URL(name, site))) return new Response(null, { status: 404 });
      return new Response(read(name), { headers: { 'content-type': expected.types[name.split('.').pop()] } });
    }, { record });
    const window = makeWindow(html, new Load(controls));
    assert.equal(window.document.readyState, 'interactive');
    assert.deepEqual(asked, []);
    const events = [];
    window.addEventListener('load', (event) => events.push(event.type));
    for (const type of ['load', 'error']) window.document.addEventListener(type, (event) => events.push(`${type} ${event.target.tagName}`), true);
    await window.loaded();
    assert.equal(window.document.readyState, 'complete');
    assert.deepEqual(asked.sort(), expected.requests);
    for (const [type, tags] of Object.entries(expected.events)) {
      const got = events.filter((event) => event.startsWith(`${type} `) && /LINK|IMG/.test(event)).map((event) => event.split(' ')[1]);
      assert.deepEqual(got.sort(), [...tags].sort(), `${type} events`);
    }
    assert.equal(events.at(-1), 'load');
    checkPage(window);
    assert.deepEqual([...new Set(controls.log.map((entry) => entry.status))].sort(), [200, 404]);

    const again = makeWindow(html, new Load(Recording.load(record.save()).replay()));
    await again.loaded();
    checkPage(again);
    assert.equal(asked.length, expected.requests.length);
  },

  async 'promises are waited for together, and the event loop goes on'() {
    let waiting = 0;
    let most = 0;
    let ticks = 0;
    const timer = setInterval(() => ticks++, 1);
    const window = makeWindow('<!doctype html><link rel=stylesheet href=a.css><link rel=stylesheet href=b.css><p>x</p>', async (request) => {
      most = Math.max(most, ++waiting);
      await pause(20);
      waiting--;
      return css(request.url.endsWith('b.css') ? 'p { width: 90px }' : '');
    });
    await window.loaded();
    clearInterval(timer);
    assert.equal(width(window), 90);
    assert.equal(most, 2);
    assert.ok(ticks > 2);
  },

  async 'a hook may use the window'() {
    const window = makeWindow(sheet, () => {
      find(window, 'p').className = 'asked';
      return css('.asked { width: 70px }');
    });
    await window.loaded();
    assert.equal(width(window), 70);
  },

  async 'a hook that fails ends that load'() {
    const hooks = [
      [() => { throw new RangeError('no'); }, RangeError],
      [async () => { throw new RangeError('no'); }, RangeError],
      [() => 'p {}', TypeError],
      [() => { throw new LoadError('not today', 'refused'); }, null],
      [() => Response.error(), null],
    ];
    for (const [hook, wanted] of hooks) {
      const window = makeWindow(sheet, hook);
      let errors = 0;
      find(window, 'link').addEventListener('error', () => errors++);
      const seen = await reported(() => window.loaded());
      assert.equal(errors, 1);
      assert.deepEqual(seen.map((error) => error.constructor), wanted ? [wanted] : []);
      assert.equal(window.document.readyState, 'complete');
    }
  },

  async 'a promise that never settles is timed out, and a late answer is ignored'() {
    let answer;
    const window = makeWindow(sheet, new Load(() => new Promise((resolve) => { answer = resolve; }), { limits: { requestTimeout: 50 } }));
    await window.loaded();
    assert.equal(window.document.readyState, 'complete');
    window.close();
    assert.deepEqual(await reported(async () => {
      answer(css('p { width: 1px }'));
      await pause(5);
    }), []);
  },

  async 'closing a window ends the wait'() {
    const window = makeWindow(sheet, () => pause(10).then(() => css('')));
    const loading = window.loaded();
    window.close();
    await assert.rejects(loading, { name: 'InvalidStateError' });
    await pause(20);
  },

  async 'controls refuse, limit, cache and add headers'() {
    const asked = [];
    const cache = new Cache();
    const hook = (request) => {
      asked.push(request);
      return css('p { width: 50px }');
    };
    const init = { deny: [{ host: '*.ads.example' }], cache, headers: { 'X-Added': 'yes' }, limits: { requests: 5 } };
    const html = '<!doctype html><link rel=stylesheet href=a.css><link rel=stylesheet href=//x.ads.example/b.css><p>x</p>';
    const controls = new Controls(hook, init);
    await makeWindow(html, new Load(controls)).loaded();
    assert.equal(asked.length, 1);
    assert.equal(asked[0].kind, 'style');
    assert.equal(asked[0].headers.get('x-added'), 'yes');
    assert.deepEqual(controls.log.map((entry) => entry.errorKind).sort(), [null, 'refused'].sort());
    assert.throws(() => Recording.load(new Uint8Array([1, 2, 3])));
    assert.throws(() => new Controls(hook, { deny: [{ kind: 'script' }] }), TypeError);
    assert.throws(() => new Load(hook, { limits: { request: 1 } }), TypeError);
  },

  async 'without a Load engine there is nothing to load'() {
    const window = new margen.Window({ html: sheet });
    await window.loaded();
    assert.equal(window.hasEngine(Load), false);
    assert.throws(() => new Load('https://example.com/'), TypeError);
  },
};

let failed = 0;
for (const [name, test] of Object.entries(tests)) {
  try {
    await test();
  } catch (error) {
    failed++;
    console.error(`bun loading: ${name}: ${error.stack}`);
  }
}
console.log(`bun loading: ${Object.keys(tests).length} tests, ${failed} failed`);
process.exit(failed ? 1 : 0);
