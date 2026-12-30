// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
'use strict';

/**
 * What a browser's JavaScript bindings and event loop add to the engine's animations:
 *
 *  - `animation.ready` and `animation.finished`. A promise belongs to a language, so the C interface has none; they follow
 *    the state of the animation, with the package's own rules (bindings/js/lib/bun/promises.js).
 *  - The microtasks of a frame. A browser runs them after each listener of an event that no script dispatched, so the
 *    events that `advance()` dispatches do that here. An animation that came to its end resolves `finished` before its
 *    `finish` event, as in a browser.
 */

const { drainMicrotasks } = require('bun:jsc');
const { Promises } = require('../../../bindings/js/lib/bun/promises.js');

/** The members after which an animation may be in another state. */
const CHANGING = ['cancel', 'finish', 'play', 'pause', 'reverse', 'updatePlaybackRate', 'effect', 'timeline', 'startTime',
  'currentTime', 'playbackRate'];

/**
 * Installs it. `advance(ms)` moves the clock of the page's window, `prototypeOf(idl)` is the prototype of an interface and
 * `reportError` what an uncaught exception goes to.
 */
function install({ advance, prototypeOf, DOMException, reportError }) {
  const known = new WeakMap();   // animation -> its Promises, once a script read one
  let waiting = [];              // the Promises with one that is not settled (no Set: a page may break Set.prototype)
  const canceled = () => new DOMException('The operation was aborted.', 'AbortError');

  function update(promises, options) {
    promises.update(options);
    if (!promises.waiting) waiting = waiting.filter((one) => one !== promises);
    else if (!waiting.includes(promises)) waiting.push(promises);
  }
  function updateAll() {
    for (const promises of [...waiting]) update(promises);
  }

  const AnimationProto = prototypeOf('Animation');
  for (const name of ['ready', 'finished']) {
    Object.defineProperty(AnimationProto, name, {
      get() {
        let promises = known.get(this);
        if (!promises) known.set(this, promises = new Promises(this, canceled));
        update(promises);
        return promises[name].promise;
      },
      enumerable: true, configurable: true,
    });
  }

  /** Has the member `name` of `proto` call `after` when it is done, also when it threw. */
  function follow(proto, name, after) {
    const member = Object.getOwnPropertyDescriptor(proto, name);
    const following = (engine) => Object.defineProperties(function (...args) {
      try { return engine.apply(this, args); } finally { after(this); }
    }, { name: { value: engine.name, configurable: true }, length: { value: engine.length, configurable: true } });
    if (member.set) member.set = following(member.set); else member.value = following(member.value);
    Object.defineProperty(proto, name, member);
  }
  for (const name of CHANGING) {
    follow(AnimationProto, name, (animation) => {
      if (known.has(animation)) update(known.get(animation), { now: name === 'finish' });
    });
  }
  follow(prototypeOf('AnimationEffect'), 'updateTiming', updateAll);   // a new duration can put an animation at its end

  let engineCalls = false, inListener = false;

  /** A listener the engine calls. `run` calls the script. */
  function aroundListener(run) {
    if (!engineCalls || inListener) return run();
    updateAll();
    drainMicrotasks();
    inListener = true;
    try {
      run();
    } catch (e) {
      reportError(e);
    } finally {
      inListener = false;
    }
    drainMicrotasks();
    return undefined;
  }

  /** Makes a call in which the engine calls listeners from its own tasks, not from what the script just did. */
  function whileEngineCalls(call) {
    engineCalls = true;
    try { return call(); } finally {
      engineCalls = false;
      updateAll();
    }
  }

  const moveClock = (milliseconds) => whileEngineCalls(() => advance(milliseconds));

  return {
    aroundListener,
    moveClock,
    whileEngineCalls,
    /** Whether a script waits for an animation to become ready, which happens in the frame it was started in. */
    get startsAnimations() { return [...waiting].some((promises) => !promises.ready.settled); },
  };
}

module.exports = { install, drainMicrotasks };
