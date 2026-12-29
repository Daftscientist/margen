// The whole web API through JavaScript under Bun: what only the real engine has (the test double implements a small part
// of the DOM). Run: MARGEN_LIBRARY=.../libmargen.so bun test/web.test.mjs
// Without the real library only the checks of the module itself run. bindings/conformance/run-engine.sh runs it in CI.

import assert from 'node:assert/strict';
import fs from 'node:fs';
import { createRequire } from 'node:module';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const require = createRequire(import.meta.url);
const here = path.dirname(fileURLToPath(import.meta.url));
const margen = require('../lib');
const web = require('../lib/bun/web');
const { SIGNATURES } = require('../lib/bun/abi');
const library = require('../lib/bun/library');
const { Window, Style } = margen;
const { dlopen } = require('bun:ffi');

margen.load();
const { symbols: counters } = dlopen(process.env.MARGEN_LIBRARY, {
  margen_testing_enable: { args: [], returns: 'void' },
  margen_testing_live_objects: { args: [], returns: 'i32' },
  margen_testing_live_strings: { args: [], returns: 'i32' },
  margen_testing_wrong_thread_calls: { args: [], returns: 'i32' },
  margen_testing_handed_over_calls: { args: [], returns: 'i32' },
});
counters.margen_testing_enable();

let engine = true;
try {
  dlopen(process.env.MARGEN_LIBRARY, { margen_document_query_selector: { args: [], returns: 'void' } });
} catch {
  engine = false;
}

const PAGE = `<!doctype html>
<style>.card { width: 50%; color: red } @media (min-width: 1px) { p { color: blue } }</style>
<article class="card big" id="ada" data-status="offline"><h2>Ada</h2><a href="/users/ada">Profile</a></article>
<form><input name="q" value="one"><select><option>a<option selected>b</select></form><p>text</p>`;

function page() {
  const window = new Window({ html: PAGE, baseURL: 'https://example.com/', width: 800, height: 600, engines: [new Style()] });
  return { window, document: window.document, card: window.document.querySelector('.card') };
}

let passed = 0;
async function check(name, body) {
  try {
    await body();
  } catch (error) {
    console.error(`FAILED ${name}`);
    throw error;
  }
  passed += 1;
  console.log(`ok ${name}`);
}

const names = (list) => [...list].map((node) => node.nodeName);
const webError = (name) => (error) => error instanceof margen.DOMException && error.name === name;

// ---- The module itself: no library is needed ----

await check('every C function has a member that calls it', () => {
  const source = fs.readFileSync(fileURLToPath(new URL('../lib/bun/web.js', import.meta.url)), 'utf8');
  for (const name of Object.keys(SIGNATURES)) {
    // The function that gives back a returned dictionary is called by the class for it, which knows the dictionary's name.
    if (name.endsWith('_result_clear')) assert.match(source, new RegExp(`new ResultDictionary\\(.*"${name.slice(0, -'_clear'.length)}"`), name);
    else if (!/_(retain|release|release_later|downcast|default|new)$/.test(name)) assert.ok(source.includes(`_c.${name}`), name);
  }
});

await check('every class is in the types', () => {
  const types = fs.readFileSync(fileURLToPath(new URL('../lib/web.d.ts', import.meta.url)), 'utf8');
  const classes = Object.entries(web).filter(([, value]) => typeof value === 'function');
  assert.ok(classes.length > 130);
  for (const [name] of classes) assert.match(types, new RegExp(`(class|const) ${name}\\b`));
});

await check('a string that is passed again and again keeps the same memory', () => {
  const text = library.encodeText('a repeated name');
  const address = library.addressOfPair(text);   // how Windows passes it
  const { keep, words } = text;
  assert.deepEqual([...words], [BigInt(text.address), BigInt(text.length)]);
  for (let i = 0; i < 100; i += 1) {
    assert.equal(library.encodeText('a repeated name'), text);
    assert.equal(library.addressOfPair(text), address);
  }
  assert.equal(text.words, words, 'the two words are made once');
  assert.equal(text.keep, keep, 'and nothing else is added to what the string holds');
});

// ---- With the engine ----

const engineCheck = async (name, body) => {
  if (engine) await check(name, body);
};

await engineCheck('the example of the documentation', () => {
  const { window, card } = page();
  assert.equal(card.querySelector('a').href, 'https://example.com/users/ada');
  card.classList.add('active');
  assert.ok(card.classList.contains('active'));
  card.dataset.status = 'online';
  assert.equal(card.getAttribute('data-status'), 'online');
  assert.ok('status' in card.dataset);
  delete card.dataset.status;
  assert.equal(card.hasAttribute('data-status'), false);
  assert.equal(window.getComputedStyle(card).color, 'rgb(255, 0, 0)');
  assert.equal(window.getComputedStyle(card, '::before').content, 'none');
  assert.equal(window.hasEngine(Style), true);
  assert.equal(window.hasEngine(margen.Layout), false);
  assert.deepEqual([window.innerWidth, window.innerHeight, window.devicePixelRatio], [800, 600, 1]);
  window.close();
  assert.equal(window.closed, true);
  assert.throws(() => window.document, webError('InvalidStateError'));
  assert.equal(card.id, 'ada', 'an element outlives its window');
});

await engineCheck('objects are of their most specific class', () => {
  const { document, card } = page();
  const kinds = {
    a: margen.HTMLAnchorElement, input: margen.HTMLInputElement, article: margen.HTMLElement, form: margen.HTMLFormElement,
    h2: margen.HTMLHeadingElement,
  };
  for (const [selector, Class] of Object.entries(kinds)) {
    assert.equal(document.querySelector(selector).constructor, Class);
    assert.equal(document.querySelector(selector).constructor, Class, 'again, from what was learned');
  }
  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'a');
  assert.equal(svg.constructor, margen.SVGAElement, 'an SVG a is no HTMLAnchorElement');
  assert.ok(document instanceof margen.HTMLDocument);
  assert.equal(card.firstChild.firstChild.constructor, margen.Text);
  assert.equal(document.createComment('x').constructor, margen.Comment);
  assert.equal(document.createDocumentFragment().constructor, margen.DocumentFragment);
  assert.equal(card.getAttributeNode('id').constructor, margen.Attr);
  assert.ok(card.style instanceof margen.CSSStyleProperties);
});

await engineCheck('a call that returns a node waits for the engine once', () => {
  const { document, card } = page();
  document.createElement('div');   // the first of a class asks which class it is
  const kept = [];
  const handOvers = (call) => {
    const before = counters.margen_testing_handed_over_calls();
    kept.push(call());
    return counters.margen_testing_handed_over_calls() - before;
  };
  assert.equal(handOvers(() => card.tagName), 1);
  assert.equal(handOvers(() => document.createElement('div')), 1);
  assert.equal(handOvers(() => document.createTextNode('x')), 1);
  assert.equal(handOvers(() => document.querySelector('.card')), 1);
  assert.equal(handOvers(() => card.querySelector('nothing')), 1);
});

await engineCheck('arguments, null and errors of the calls that return a node', () => {
  const { document, card } = page();
  assert.equal(card.cloneNode(true).childNodes.length, 2);
  assert.equal(card.cloneNode(false).childNodes.length, 0);
  assert.equal(card.cloneNode().childNodes.length, 0);
  assert.equal(card.childNodes.item(1).nodeName, 'A');
  assert.equal(card.childNodes.item(-1), null);
  assert.equal(card.childNodes.item(2 ** 32), card.firstChild, 'an unsigned long wraps around');
  assert.equal(document.querySelector('nothing'), null);
  assert.throws(() => document.querySelector('!'), (error) => webError('SyntaxError')(error) && error.message.length > 0);
  assert.throws(() => document.createElement('a b'), webError('InvalidCharacterError'));
  assert.equal(document.createElement('x-'.repeat(60) + 'x').localName.length, 121, 'a name longer than the buffer');
  assert.equal(document.createElement('x-'.repeat(60) + 'x').constructor, margen.HTMLElement);
  assert.equal(counters.margen_testing_live_strings(), 0);
});

await engineCheck('strings of every length and script', () => {
  const { card } = page();
  for (const text of ['', 'a', 'é', '\u{1F600}', '\0', 'a\0b', 'x'.repeat(4096), 'x'.repeat(4097), 'é'.repeat(2048), 'é'.repeat(2049), 'x'.repeat(100000)]) {
    card.id = text;
    assert.equal(card.id, text);
    assert.equal(card.getAttribute('id'), text);
  }
  assert.equal(card.getAttribute('missing'), null);
  assert.equal(counters.margen_testing_live_strings(), 0);
});

await engineCheck('one node is one object', () => {
  const { document, card } = page();
  assert.equal(document.querySelector('#ada'), card);
  assert.equal(card.ownerDocument, document);
  assert.equal(card.querySelector('h2').parentNode, card);
});

await engineCheck('lists', () => {
  const { document, card } = page();
  const { children } = card;
  assert.deepEqual(names(children), ['H2', 'A']);
  assert.equal(children.length, 2);
  assert.equal(children[0].nodeName, 'H2');
  assert.equal(children[2], undefined);
  assert.equal(children.item(2), null);
  assert.ok(children instanceof margen.HTMLCollection);
  assert.deepEqual([...card.attributes].map((a) => a.name), ['class', 'id', 'data-status']);
  const seen = [];
  card.childNodes.forEach((node, index) => seen.push([index, node.nodeName]));
  assert.deepEqual(seen, [[0, 'H2'], [1, 'A']]);
  assert.deepEqual([...card.classList.entries()], [[0, 'card'], [1, 'big']]);
  assert.deepEqual([...document.querySelectorAll('article a').keys()], [0]);
});

await engineCheck('the CSS object model', () => {
  const { window, document, card } = page();
  const sheet = document.styleSheets[0];
  const [rule, media] = sheet.cssRules;
  assert.ok(rule instanceof margen.CSSStyleRule);
  assert.ok(media instanceof margen.CSSMediaRule);
  assert.equal(rule.selectorText, '.card');
  rule.style.color = 'green';
  rule.style.backgroundColor = 'white';
  rule.style['border-top-width'] = '2px';
  assert.equal(rule.style.borderTopWidth, '2px');
  assert.equal(window.getComputedStyle(card).color, 'rgb(0, 128, 0)');
  assert.equal(window.getComputedStyle(card).width, '50%');
  card.style.cssFloat = 'left';
  assert.equal(card.getAttribute('style'), 'float: left;');
  card.style.cssFloat = null;
  assert.equal(card.style.length, 0);
  assert.equal(sheet.insertRule('i { top: 0 }'), 0);
  assert.equal(sheet.cssRules.length, 3);
  assert.throws(() => sheet.insertRule('{'), webError('SyntaxError'));
  assert.equal(margen.CSS.supports(document, 'color', 'red'), true);
  assert.equal(margen.CSS.supports(document, '(color: red)'), true);
  assert.equal(margen.CSS.escape('a b'), 'a\\ b');
});

await engineCheck('overloads and optional arguments', () => {
  const { document } = page();
  const field = document.querySelector('input');
  const written = document.createElement('input');   // a control whose text is only in the markup, and that was never shown
  written.setAttribute('value', 'one');
  written.setRangeText('X', 0, 1);
  assert.equal(written.value, 'Xne');
  field.value = 'one';
  field.setSelectionRange(0, 0);
  field.setRangeText('two');
  assert.equal(field.value, 'twoone');
  field.setRangeText('X', 0, 3);
  assert.equal(field.value, 'Xone');
  const select = document.querySelector('select');
  select.remove(0);
  assert.equal(select.length, 1);
  select.add(document.createElement('option'), 0);
  select.add(document.createElement('option'));
  assert.equal(select.length, 3);
  select.options.add(document.createElement('option'), select.options[0]);
  assert.equal(select.length, 4);
  select.remove();
  assert.equal(document.querySelector('select'), null);
  assert.throws(() => field.setRangeText(), TypeError);
});

await engineCheck('scrolling takes options or two numbers', () => {
  // A window does not scroll yet, so a call that is right ends in NotSupportedError, and one that is not in TypeError.
  const { card } = page();
  for (const name of ['scroll', 'scrollTo', 'scrollBy']) {
    for (const args of [[], [{ top: 5 }], [{ behavior: 'smooth', left: 1 }], [0, 5]]) {
      assert.throws(() => card[name](...args), webError('NotSupportedError'), `${name}(${JSON.stringify(args)})`);
    }
    assert.throws(() => card[name](5), TypeError);
  }
});

await engineCheck('geometry needs the Layout engine', () => {
  const { card } = page();
  assert.throws(() => card.getBoundingClientRect(), /MARGEN_ENGINE_LAYOUT/);
  assert.throws(() => card.offsetTop, webError('NotSupportedError'));
});

await engineCheck('matrices: numbers that may be left out', () => {
  const { document } = page();
  const matrix = new margen.DOMMatrix(document, [1, 0, 0, 1, 10, 20]);
  assert.equal(matrix.is2D, true);
  const parts = ({ a, b, c, d, e, f }) => [a, b, c, d, e, f].map((x) => Math.round(x * 1e9) / 1e9 + 0);
  assert.deepEqual(parts(matrix), [1, 0, 0, 1, 10, 20]);
  assert.deepEqual(parts(matrix.scale(2)), [2, 0, 0, 2, 10, 20], 'scaleY is scaleX when it is left out');
  assert.deepEqual(parts(matrix.scale(2, 3)), [2, 0, 0, 3, 10, 20]);
  assert.deepEqual(parts(matrix.scale(2, null)), [2, 0, 0, 0, 10, 20], 'null is 0');
  assert.deepEqual(parts(matrix.scale(2, 3, 1, 1, 1)), [2, 0, 0, 3, 9, 18]);
  assert.deepEqual(parts(matrix.rotate(90)), [0, 1, -1, 0, 10, 20]);
  assert.deepEqual(parts(matrix.rotate(0, 0, 90)), [0, 1, -1, 0, 10, 20]);
  assert.equal(new margen.DOMMatrix(document, 'translate(5px, 6px)').e, 5);
});

await engineCheck('unions and enumerations', () => {
  const { document, card } = page();
  assert.equal(card.hidden, false);
  card.hidden = 'until-found';
  assert.equal(card.hidden, 'until-found');
  card.hidden = true;
  assert.equal(card.hidden, true);
  card.append('text', document.createElement('b'));
  assert.equal(card.lastChild.nodeName, 'B');
  card.append(5);
  assert.equal(card.lastChild.data, '5', 'anything else becomes text, as in a browser');
  const root = document.createElement('div').attachShadow({ mode: 'open' });
  assert.equal(root.mode, 'open');
  assert.throws(() => card.attachShadow({ mode: 'ajar' }), /use one of/);
  assert.throws(() => card.attachShadow({}), /needs 'mode'/);
  assert.equal(document.readyState, 'complete');
  const sheet = new margen.CSSStyleSheet(document, { media: 'print', disabled: true });
  assert.deepEqual([sheet.media.mediaText, sheet.disabled], ['print', true]);
});

await engineCheck('a union as a result', () => {
  const { document } = page();
  const form = document.createElement('form');
  form.innerHTML = '<input name=q><input type=radio name=r value=1><input type=radio name=r value=2 checked>';
  assert.equal(form.elements.namedItem('q'), form.firstChild);
  const choices = form.elements.namedItem('r');
  assert.ok(choices instanceof margen.RadioNodeList);
  assert.deepEqual([choices.length, choices.value], [2, '2']);
  assert.equal(form.elements.namedItem('nothing'), null);
});

await engineCheck('lists of strings', () => {
  const { document } = page();
  const sheet = new margen.CSSStyleSheet(document);
  sheet.insertRule('@layer base, theme.dark;');
  assert.deepEqual(sheet.cssRules[0].nameList, ['base', 'theme.dark']);
});

await engineCheck('a filter answers, and its error reaches the caller', () => {
  const { document, card } = page();
  const { NodeFilter } = margen;
  const skipHeadings = (node) => (node.nodeName === 'H2' ? NodeFilter.FILTER_SKIP : NodeFilter.FILTER_ACCEPT);
  assert.equal(document.createTreeWalker(card, NodeFilter.SHOW_ELEMENT, skipHeadings).nextNode().nodeName, 'A');
  assert.equal(document.createTreeWalker(card, NodeFilter.SHOW_ELEMENT, { acceptNode: skipHeadings }).nextNode().nodeName, 'A');
  const walker = document.createTreeWalker(card, NodeFilter.SHOW_ELEMENT, () => { throw new RangeError('in the filter'); });
  assert.throws(() => walker.nextNode(), /in the filter/);
  assert.equal(walker.currentNode, card, 'the walker did not move');
  assert.equal(card.nodeName, 'ARTICLE', 'the error is thrown once');
});

await engineCheck('mutation records', () => {
  const { document, card } = page();
  const observer = new margen.MutationObserver(document, () => {});
  observer.observe(card, { childList: true, attributes: true, attributeOldValue: true });
  card.id = 'new';
  card.append('tail');
  const [attribute, children] = observer.takeRecords();
  assert.deepEqual([attribute.type, attribute.attributeName, attribute.oldValue], ['attributes', 'id', 'ada']);
  assert.equal(children.addedNodes[0].data, 'tail');
  assert.equal(children.target, card);
  observer.disconnect();
});

await engineCheck('an assignment to a forwarding attribute reaches its target', () => {
  const { document, card } = page();
  card.style = 'color: red';
  assert.deepEqual([card.style.cssText, card.getAttribute('style')], ['color: red;', 'color: red;']);
  card.classList = 'a b';
  assert.deepEqual([card.className, [...card.classList]], ['a b', ['a', 'b']]);
  const media = document.styleSheets[0].cssRules[1];
  media.media = 'print';
  assert.equal(media.media.mediaText, 'print');
});

await engineCheck('listeners are told apart by identity', () => {
  const { card } = page();
  const calls = [];
  const [first, second] = ['first', 'second'].map((name) => ({ handleEvent() { calls.push(name); } }));
  card.addEventListener('ping', first);
  card.addEventListener('ping', second);
  card.dispatchEvent(new margen.Event('ping'));
  card.removeEventListener('ping', first);
  card.dispatchEvent(new margen.Event('ping'));
  assert.deepEqual(calls, ['first', 'second', 'second']);
});

await engineCheck('events', () => {
  const { document } = page();
  const order = [];
  const listener = (event) => order.push([event.type, event.target.nodeName, event.eventPhase]);
  const { body } = document;
  body.addEventListener('ping', listener);
  const link = document.querySelector('a');
  link.dispatchEvent(new margen.Event('ping', { bubbles: true }));
  body.removeEventListener('ping', listener);
  link.dispatchEvent(new margen.Event('ping', { bubbles: true }));
  assert.deepEqual(order, [['ping', 'A', margen.Event.BUBBLING_PHASE]]);
  const object = { calls: 0, handleEvent() { this.calls += 1; } };
  link.addEventListener('ping', object);
  link.addEventListener('ping', object);
  link.dispatchEvent(new margen.Event('ping'));
  assert.equal(object.calls, 1, 'the same listener is added once');
  const phases = [];
  body.addEventListener('pang', (event) => phases.push(event.eventPhase), 'any text');
  link.dispatchEvent(new margen.Event('pang'));
  assert.deepEqual(phases, [margen.Event.CAPTURING_PHASE], 'options that are not an object are a boolean: capture');
  let self;
  link.addEventListener('pong', function pong() { self = this; });
  link.dispatchEvent(new margen.Event('pong'));
  assert.equal(self, link);
  assert.equal(typeof new margen.Event('x').timeStamp, 'number');
});

await engineCheck('constructors take the document that the web gets from the page', () => {
  const { document } = page();
  const text = new margen.Text(document, 'hello');
  assert.equal(text.data, 'hello');
  assert.equal(text.ownerDocument, document);
  assert.throws(() => new margen.Text('hello'), TypeError);
  assert.equal(new margen.Range(document).startContainer, document);
  assert.throws(() => new margen.HTMLElement(), TypeError);
  assert.throws(() => margen.Node.prototype.nodeName, TypeError);
});

await engineCheck('null and other values', () => {
  const { card } = page();
  card.textContent = null;
  assert.equal(card.textContent, '');
  card.innerHTML = null;
  assert.equal(card.innerHTML, '');
  card.id = null;
  assert.equal(card.id, 'null', 'as in a browser');
  card.tabIndex = '3';
  assert.equal(card.tabIndex, 3);
});

await engineCheck('numbers: 32-bit, 16-bit, floating point and long texts', () => {
  const { document, card } = page();
  assert.equal(card.compareDocumentPosition(document), margen.Node.DOCUMENT_POSITION_CONTAINS | margen.Node.DOCUMENT_POSITION_PRECEDING);
  const long = 'é'.repeat(300000);
  card.textContent = long;
  assert.equal(card.textContent, long);
  assert.equal(card.tabIndex, -1);
  const meter = document.createElement('meter');
  meter.max = 10;
  meter.value = 2.5;
  assert.equal(meter.value, 2.5);
});

const settle = async () => {
  for (let i = 0; i < 100; i++) {
    Bun.gc(true);
    await new Promise((resolve) => setTimeout(resolve, 1));
  }
};

await engineCheck('nothing is left after much use', async () => {
  const visit = (element) => {
    element.parentNode; element.attributes; element.classList;
    for (const child of element.children) visit(child);
  };
  await (async () => {
    const { document } = page();
    for (let i = 0; i < 200; i++) visit(document.documentElement);
  })();
  await settle();
  // Every check above made pages; two of their documents stay for the reason in docs/STUBS.md, "querySelectorAll keeps the
  // page alive", and the collector may still find a few addresses on the stack.
  assert.ok(counters.margen_testing_live_objects() < 40, `${counters.margen_testing_live_objects()} objects left`);
  assert.equal(counters.margen_testing_live_strings(), 0, 'strings leaked');
  assert.equal(counters.margen_testing_wrong_thread_calls(), 0, 'calls were made from the wrong thread');
});

// Last: a worker that ends leaves its document behind, which the count above would see.
await engineCheck('workers drop nodes with listeners at the same time, and each frees its own', async () => {
  // The engine frees a listener with its node, on the JavaScript thread whose call released the node. It must be the thread
  // that made the listener: bun:ffi cannot take a call from another one, and the process crashes.
  const NODES = 300;
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'margen-workers-'));
  const workers = [];
  try {
    const script = path.join(directory, 'worker.cjs');
    fs.writeFileSync(script, `
      const margen = require(${JSON.stringify(path.join(here, '..', 'lib'))});
      let freed = 0;
      const listeners = new FinalizationRegistry(() => { freed += 1; });
      const listen = (node) => {
        const listener = () => {};
        listeners.register(listener);
        node.addEventListener('ping', listener);
      };
      const use = (document) => {
        for (let n = 0; n < 10; n += 1) {
          const parent = document.createElement('p');
          parent.append(document.createElement('b'));
          listen(parent.firstChild);
          for (let i = 0; i < 70; i += 1) parent.firstChild;   // enough references for the wrapper to give some back
        }
      };
      self.onmessage = async ({ data: nodes }) => {
        const { document } = new margen.Window({ html: '<p>' });
        freed = 0;
        for (let made = 0; made < nodes; made += 10) {
          use(document);
          Bun.gc(true);
          await new Promise((resolve) => setTimeout(resolve, 0));
        }
        for (let i = 0; i < 200 && freed < nodes; i += 1) {
          Bun.gc(true);
          await new Promise((resolve) => setTimeout(resolve, 1));
        }
        postMessage(freed);
      };
    `);
    const ask = (worker, nodes) => new Promise((resolve, reject) => {
      worker.onmessage = (message) => resolve(message.data);
      worker.onerror = (error) => reject(new Error(error.message));
      worker.postMessage(nodes);
    });
    // One after the other first, so that each has made the functions it calls: Bun may crash when several threads make
    // functions of bun:ffi at the same time (docs/KNOWN-ISSUES.md, KI-50).
    for (let index = 0; index < 6; index += 1) {
      workers.push(new Worker(script));
      await ask(workers[index], 20);
    }
    const freed = await Promise.all(workers.map((worker) => ask(worker, NODES)));
    // The collector may still find a few addresses on the stack.
    for (const count of freed) assert.ok(count > NODES * 0.9, `${count} of ${NODES} listeners were freed`);
  } finally {
    for (const worker of workers) worker.terminate();
    fs.rmSync(directory, { recursive: true, force: true });
  }
});

await engineCheck('a date is a Date', () => {
  const field = page().document.createElement('input');
  field.type = 'date';
  field.value = '2026-12-29';
  assert.deepEqual(field.valueAsDate, new Date(Date.UTC(2026, 11, 29)));
  field.valueAsDate = new Date(Date.UTC(2027, 0, 2, 23));
  assert.equal(field.value, '2027-01-02');
  field.valueAsDate = null;
  assert.deepEqual([field.value, field.valueAsDate], ['', null]);
  assert.throws(() => { field.valueAsDate = '2027-01-02'; }, TypeError);
});

await engineCheck('the entries of a form', () => {
  const { document } = page();
  const data = new margen.FormData(document, document.querySelector('form'));
  data.append('tag', 'a');
  data.append('tag', 'b');
  const entries = [['q', 'one'], ['tag', 'a'], ['tag', 'b']];
  assert.deepEqual([...data], entries);
  assert.deepEqual([...data.entries()], entries);
  assert.deepEqual([...data.keys()], ['q', 'tag', 'tag']);
  const seen = [];
  data.forEach((value, name, all) => seen.push([name, value, all === data]));
  assert.deepEqual(seen, entries.map((entry) => [...entry, true]));
  assert.deepEqual([data.getAll('tag'), data.get('nothing')], [['a', 'b'], null]);
});

await engineCheck('the window keeps a media query that someone listens to', () => {
  const { window } = page();
  const heard = [];
  (() => {
    const wide = window.matchMedia('(min-width: 700px)');
    assert.equal(wide.matches, true);
    wide.addEventListener('change', (event) => heard.push([event instanceof margen.MediaQueryListEvent, event.matches, event.media]));
  })();
  Bun.gc(true);
  window.resizeTo(500, 600);
  window.resizeTo(400, 600);
  assert.deepEqual(heard, [[true, false, '(min-width: 700px)']]);
  assert.deepEqual([window.innerWidth, window.innerHeight], [400, 600]);
  window.close();
});

await engineCheck('the callback of an observer gets the records and the observer', () => {
  const { window, document, card } = page();
  const calls = [];
  const observer = new margen.MutationObserver(document, (records, own) => calls.push([records.map((record) => record.type), own === observer]));
  observer.observe(card, { childList: true, attributes: true });
  card.appendChild(document.createElement('i'));
  card.id = 'bea';
  assert.deepEqual(calls, [], 'nothing runs by itself');
  assert.equal(window.runTasks(), true);
  assert.deepEqual(calls, [[['childList', 'attributes'], true]]);
  assert.equal(window.runTasks(), false);
  window.close();
});

console.log(`bun web API: ${passed} checks passed${engine ? '' : ' (the engine is not in this library: its checks were skipped)'}`);
