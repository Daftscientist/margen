'use strict';

/**
 * `animation.ready` and `animation.finished`. The engine has no promises (docs/BINDINGS.md, section 14), so these are made
 * here, from the state of the animation. That state changes in two places only: in a call the program makes on the
 * animation or its effect, and in `window.advance()`. After each of them the promises are brought up to date, so a program
 * that awaits one has to move the clock somewhere else, as a page needs its frames.
 */

const rt = require('./runtime');
const { Animation, AnimationEffect } = require('./web');
const { AbortError } = require('../errors');
const { Promises } = require('./promises');

const ABORTED = 20;   // the number of an AbortError in the C API

const canceled = () => new AbortError(ABORTED, 'AbortError', 'the animation was canceled');

/** The promises of each animation whose `ready` or `finished` was read. */
const known = new WeakMap();

/** The windows that are open, each with the animations that a program may be waiting for, which stay alive for that. */
const windows = new Set();

/** The entry of the open window that shows the animation's element, or of the window made last. */
function entryOf(animation) {
  const document = animation.effect?.target?.ownerDocument;
  const entries = [...windows].filter(({ window }) => window.deref() && !window.deref().closed);
  return entries.find(({ window }) => window.deref().document === document) ?? entries.at(-1);
}

function promisesOf(animation) {
  let promises = known.get(animation);
  if (!promises) {
    promises = new Promises(animation, canceled);
    known.set(animation, promises);
    if (promises.waiting) entryOf(animation)?.animations.add(animation);
  }
  return promises;
}

function update(animation, options) {
  const promises = known.get(animation);
  if (!promises) return;
  promises.update(options);
  if (promises.waiting) entryOf(animation)?.animations.add(animation);
}

/** Called for a new window. */
function attach(window) {
  for (const entry of windows) if (!entry.window.deref() || entry.window.deref().closed) windows.delete(entry);
  windows.add({ window: new WeakRef(window), animations: new Set() });
}

/** Called after the window's clock was moved: settles what the new time settles. */
function advanced(window) {
  const entry = [...windows].find((candidate) => candidate.window.deref() === window);
  for (const animation of entry?.animations ?? []) {
    update(animation);
    if (!known.get(animation).waiting) entry.animations.delete(animation);
  }
}

const promise = (name) => Object.defineProperty(Animation.prototype, name, {
  get() {
    rt.self(this);
    const promises = promisesOf(this);
    promises.update();
    return promises[name].promise;
  },
  enumerable: true,
  configurable: true,
});
promise('ready');
promise('finished');

/** Makes a member of the generated class bring the promises up to date after it. */
function followed(prototype, name, animationOf) {
  const member = Object.getOwnPropertyDescriptor(prototype, name);
  const follow = (call) => function following(...args) {
    try {
      return call.apply(this, args);
    } finally {
      animationOf(this);
    }
  };
  if (member.set) member.set = follow(member.set);
  else member.value = follow(member.value);
  Object.defineProperty(prototype, name, member);
}

for (const name of ['cancel', 'finish', 'play', 'pause', 'reverse', 'updatePlaybackRate', 'effect', 'timeline', 'startTime', 'currentTime', 'playbackRate']) {
  followed(Animation.prototype, name, (animation) => update(animation, { now: name === 'finish' }));
  const asynchronous = `${name}Async`;
  if (asynchronous in Animation.prototype) {
    const { value } = Object.getOwnPropertyDescriptor(Animation.prototype, name);
    Object.defineProperty(Animation.prototype, asynchronous, {
      value(...args) { return rt.runAsync(() => value.apply(this, args)); },
      writable: true,
      configurable: true,
    });
  }
}
// A change of an effect's timing can finish its animation.
followed(AnimationEffect.prototype, 'updateTiming', () => {
  for (const { animations } of windows) animations.forEach((animation) => update(animation));
});

module.exports = { advanced, attach };
