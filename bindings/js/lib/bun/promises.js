'use strict';

/**
 * The promises of one animation, `ready` and `finished`, made from its state. Nothing here calls the engine but for
 * reading `animation.pending` and `animation.playState`, so that the layer that runs web-platform-tests under Bun
 * (scripts/verify/wpt-bun) has the same promises as this package.
 */

/** A promise with what settles it. */
class Settling {
  constructor() {
    this.settled = false;
    this.promise = new Promise((resolve, reject) => Object.assign(this, { give: resolve, refuse: reject }));
    // As the specification says: an animation that is canceled and that nobody waits for is not an unhandled error.
    this.promise.catch(() => {});
  }

  resolve(value) {
    this.settled = true;
    this.give(value);
  }

  reject(error) {
    this.settled = true;
    this.refuse(error);
  }
}

class Promises {
  /** `canceled` makes the error that the promises of a canceled animation are rejected with. */
  constructor(animation, canceled) {
    this.animation = animation;
    this.canceled = canceled;
    this.ready = new Settling();
    this.finished = new Settling();
    this.idle = animation.playState === 'idle';
    this.checking = false;
    if (!animation.pending) this.ready.resolve(animation);
    if (animation.playState === 'finished') this.finished.resolve(animation);
  }

  /**
   * Brings the promises up to date with the animation. One that has come to its end resolves `finished` in a microtask, and
   * only if it is still there then: a program may set the time to the end and back. `finish()` resolves it `now`.
   * (https://drafts.csswg.org/web-animations-1/#update-an-animations-finished-state)
   */
  update({ now = false } = {}) {
    const { animation } = this;
    const { pending, playState } = animation;
    const idle = playState === 'idle';
    if (idle && !this.idle) {
      if (!this.ready.settled) {
        this.ready.reject(this.canceled());
        this.ready = new Settling();
      }
      if (!this.finished.settled) this.finished.reject(this.canceled());
      this.finished = new Settling();
    }
    this.idle = idle;
    if (pending && this.ready.settled) this.ready = new Settling();
    if (!pending && !this.ready.settled) this.ready.resolve(animation);

    if (playState !== 'finished') {
      if (this.finished.settled) this.finished = new Settling();
    } else if (!this.finished.settled) {
      if (now) this.finished.resolve(animation);
      else this.finishSoon();
    }
  }

  finishSoon() {
    if (this.checking) return;
    this.checking = true;
    queueMicrotask(() => {
      this.checking = false;
      if (!this.finished.settled && this.animation.playState === 'finished') this.finished.resolve(this.animation);
    });
  }

  get waiting() {
    return !this.ready.settled || !this.finished.settled;
  }
}

module.exports = { Promises };
