/**
 * Runs the shared animation cases (bindings/conformance/animations.json) through the JavaScript package under Bun, against
 * the engine, and tests what is JavaScript's own: the shapes of keyframes, `ready` and `finished`. The test double has no
 * animations; bindings/conformance/run-engine.sh runs this with MARGEN_LIBRARY naming libmargen.
 */

import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import margen from '../lib/index.js';

const { cases } = JSON.parse(readFileSync(new URL('../../conformance/animations.json', import.meta.url), 'utf8'));
const engines = { Style: margen.Style, Layout: margen.Layout, Animations: margen.Animations };
const EVENTS = ['animationstart', 'animationiteration', 'animationend', 'animationcancel', 'transitionrun', 'transitionstart', 'transitionend', 'transitioncancel'];

function near(got, want, what) {
  if (typeof want === 'number' && typeof got === 'number') assert.ok(Math.abs(got - want) < 1e-9, `${what} is ${got}, not ${want}`);
  else assert.equal(got, want, what);
}

function find(document, selector) {
  const element = document.querySelector(selector);
  assert.ok(element, `no element matches ${selector}`);
  return element;
}

/** The web's shape of a keyframe: its properties are members of the object. */
const keyframe = ({ properties, ...own }) => ({
  ...own,
  ...Object.fromEntries(Object.entries(properties).map(([name, value]) => [name.startsWith('--') ? name : name.replace(/-(.)/g, (_, c) => c.toUpperCase()), value])),
});
const animate = (element, { keyframes = [], duration, options }) => element.animate(keyframes.map(keyframe), duration ?? options);

function run(c) {
  const window = new margen.Window({ html: c.html, engines: (c.engines ?? ['Style', 'Animations']).map((name) => new engines[name]()) });
  const { document } = window;
  let animation;
  let events = [];
  for (const type of EVENTS) document.addEventListener(type, (event) => events.push(`${event.type} ${event.target.id}`));
  const steps = {
    advance: (milliseconds) => window.advance(milliseconds),
    attribute: ({ selector, name, value }) => find(document, selector).setAttribute(name, value),
    scroll: ({ selector, top }) => { find(document, selector).scrollTop = top; },
    style: ({ selector, pseudo, property, is }) => assert.equal(window.getComputedStyle(find(document, selector), pseudo).getPropertyValue(property), is, property),
    width: ({ selector, is }) => near(find(document, selector).getBoundingClientRect().width, is, 'width'),
    animate: (step) => { animation = animate(find(document, step.selector), step); },
    animationOf: (selector) => { [animation] = find(document, selector).getAnimations(); },
    animation: (want) => { for (const [name, value] of Object.entries(want)) near(animation[name], value, name); },
    timing: (want) => {
      const timing = animation.effect.getComputedTiming();
      for (const [name, value] of Object.entries(want)) near(timing[name], value, name);
    },
    keyframes: (want) => {
      const got = animation.effect.getKeyframes().map(({ offset, computedOffset, easing, composite, ...properties }) => [offset, computedOffset, easing, Object.keys(properties).length]);
      assert.deepEqual(got, want);
    },
    events: (want) => { assert.deepEqual(events, want); events = []; },
    count: (want) => assert.equal(document.getAnimations().length, want),
    currentTime: (value) => { animation.currentTime = value; },
    updateTiming: (timing) => animation.effect.updateTiming(timing),
    call: (name) => animation[name](),
    fails: ({ what, selector, name, says, ...step }) => {
      const calls = { advance: () => window.advance(0), getAnimations: () => find(document, selector).getAnimations(), animate: () => animate(find(document, selector), step) };
      assert.throws(calls[what], (error) => {
        assert.equal(error.name, name);
        for (const part of says) assert.ok(error.message.includes(part), error.message);
        return true;
      });
    },
  };
  for (const step of c.steps) for (const [name, value] of Object.entries(step)) steps[name](value);
  window.close();
}

const open = (html = '<p id=p>text</p>') => {
  const window = new margen.Window({ html, engines: [new margen.Style(), new margen.Animations()] });
  return { window, p: window.document.querySelector('#p'), opacity: () => window.getComputedStyle(window.document.querySelector('#p')).opacity };
};

/** What the C API has no form for. */
const own = {
  'keyframes are arrays of objects or an object of arrays'() {
    const { window, p } = open();
    const left = () => window.getComputedStyle(p).marginLeft;
    const byProperty = p.animate({ marginLeft: ['0px', '10px', '40px'], opacity: 0, easing: 'linear', offset: [0, 0.5] }, 100);
    assert.deepEqual(byProperty.effect.getKeyframes().map((k) => [k.offset, k.marginLeft, k.opacity]), [[0, '0px', undefined], [0.5, '10px', undefined], [null, '40px', '0']]);
    window.advance(75);
    assert.equal(left(), '25px');
    byProperty.cancel();
    p.animate([{ 'margin-left': '7px' }, { marginLeft: '9px' }], { duration: 100, fill: 'forwards' });
    window.advance(100);
    assert.equal(left(), '9px');
    assert.equal(p.animate(null, 5).effect.getKeyframes().length, 0);
    assert.throws(() => p.animate(5), TypeError);
  },
  'ready and finished settle when advance says so'() {
    const { window, p } = open();
    const animation = p.animate({ opacity: [0, 1] }, 100);
    const settled = [];
    const { ready, finished } = animation;
    assert.equal(animation.ready, ready);
    ready.then((value) => settled.push(['ready', value === animation]));
    finished.then((value) => settled.push(['finished', value === animation]));
    return Promise.resolve()
      .then(() => { assert.deepEqual(settled, []); window.advance(10); })
      .then(() => {}).then(() => { assert.deepEqual(settled, [['ready', true]]); window.advance(90); })
      .then(() => {}).then(() => assert.deepEqual(settled, [['ready', true], ['finished', true]]));
  },
  async 'finish() and a change of the timing settle finished at once'() {
    const { p } = open();
    const first = p.animate({ opacity: [0, 1] }, 100);
    const { finished } = first;
    first.finish();
    assert.equal(await finished, first);
    const second = p.animate({ opacity: [0, 1] }, 100);
    second.currentTime = 50;
    const over = second.finished;
    second.effect.updateTiming({ duration: 20 });
    assert.equal(await over, second);
  },
  async 'cancel() rejects with an AbortError'() {
    const { window, p } = open();
    const animation = p.animate({ opacity: [0, 1] }, 100);
    const { finished } = animation;
    animation.cancel();
    await assert.rejects(finished, (error) => error instanceof margen.AbortError && error.name === 'AbortError');
    assert.notEqual(animation.finished, finished);
    animation.play();
    window.advance(100);
    assert.equal(await animation.finished, animation);
  },
  'constructors take the document first'() {
    const { window, p, opacity } = open();
    const { document } = window;
    const effect = new margen.KeyframeEffect(document, p, { opacity: [0, 1] }, { duration: 100 });
    const animation = new margen.Animation(document, effect);
    animation.play();
    window.advance(50);
    assert.equal(opacity(), '0.5');
    assert.equal(animation.timeline, document.timeline);
    assert.equal(new margen.Animation(document, effect, null).timeline, null);
    assert.equal(new margen.KeyframeEffect(effect).getKeyframes().length, 2);
    assert.equal(new margen.DocumentTimeline(document, { originTime: 20 }).currentTime, 30);
  },
  'an animation and its effect keep their class'() {
    const { window } = open('<style>@keyframes a { to { opacity: 0 } } #p { animation: a 1s }</style><p id=p>text</p>');
    const [animation] = window.document.getAnimations();
    assert.ok(animation instanceof margen.CSSAnimation);
    assert.ok(animation.effect instanceof margen.KeyframeEffect);
    assert.equal(animation.animationName, 'a');
    assert.equal(window.document.getAnimations()[0], animation);
  },
};

let failed = 0;
async function check(name, test) {
  try {
    await test();
  } catch (error) {
    failed++;
    console.error(`bun animations: ${name}: ${error.stack}`);
  }
}
for (const c of cases) await check(c.id, () => run(c));
for (const [name, test] of Object.entries(own)) await check(name, test);
console.log(`bun animations: ${cases.length} cases, ${Object.keys(own).length} tests, ${failed} failed`);
process.exit(failed || cases.length === 0 ? 1 : 0);
