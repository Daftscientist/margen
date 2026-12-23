/**
 * Runs the shared geometry cases (bindings/conformance/geometry.json) through the JavaScript package under Bun, against
 * the engine. The test double has no layout; bindings/conformance/run-engine.sh runs this with MARGEN_LIBRARY naming
 * libmargen.
 */

import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import margen from '../lib/index.js';

const { cases } = JSON.parse(readFileSync(new URL('../../conformance/geometry.json', import.meta.url), 'utf8'));
const engines = { Style: margen.Style, Layout: margen.Layout };

function find(document, selector) {
  const element = document.querySelector(selector);
  assert.ok(element, `no element matches ${selector}`);
  return margen.HTMLElement.downcast(element);
}

const numbers = (rect) => [rect.x, rect.y, rect.width, rect.height];

function check(document, elements) {
  for (const { offsetParent, ...want } of elements) {
    const e = find(document, want.selector);
    assert.deepEqual(
      {
        selector: want.selector,
        boundingClientRect: numbers(e.getBoundingClientRect()),
        clientRects: [...e.getClientRects()].map(numbers),
        offset: [e.offsetLeft, e.offsetTop, e.offsetWidth, e.offsetHeight],
        client: [e.clientLeft, e.clientTop, e.clientWidth, e.clientHeight],
        scroll: [e.scrollLeft, e.scrollTop, e.scrollWidth, e.scrollHeight],
      },
      want,
    );
    const parent = e.offsetParent;
    if (offsetParent === null) assert.equal(parent, null, `offsetParent of ${want.selector}`);
    else assert.ok(parent.equals(find(document, offsetParent)), `offsetParent of ${want.selector}`);
  }
}

function run(c) {
  const window = new margen.Window({
    html: c.html,
    width: c.width,
    height: c.height,
    engines: (c.engines ?? ['Style', 'Layout']).map((name) => new engines[name]()),
  });
  const { document } = window;
  check(document, c.elements);
  if (c.change) {
    find(document, c.change.selector).setAttribute(c.change.attribute, c.change.value);
    check(document, c.after);
  }
  if (c.error) {
    assert.throws(
      () => find(document, c.error.selector).getBoundingClientRect(),
      (error) => {
        assert.equal(error.name, c.error.name);
        for (const part of c.error.says) assert.ok(error.message.includes(part), error.message);
        return true;
      },
    );
  }
}

let failed = 0;
for (const c of cases) {
  try {
    run(c);
  } catch (error) {
    failed++;
    console.error(`bun geometry: ${c.id}: ${error.message}`);
  }
}
console.log(`bun geometry: ${cases.length} cases, ${failed} failed`);
process.exit(failed || cases.length === 0 ? 1 : 0);
