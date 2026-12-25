'use strict';

/**
 * Animations: the `Animations` engine for `new Window({ engines: [new Style(), new Animations()] })`, and the interfaces of
 * the Web Animations API. With it CSS animations and transitions run, `element.animate()` works, and
 * `window.advance(milliseconds)` moves the clock they run on.
 */

const {
  Animation,
  AnimationEffect,
  AnimationEvent,
  AnimationPlaybackEvent,
  AnimationTimeline,
  Animations,
  CSSAnimation,
  CSSTransition,
  DocumentTimeline,
  KeyframeEffect,
  ScrollTimeline,
  TransitionEvent,
  ViewTimeline,
} = require('./index');

module.exports = {
  Animation,
  AnimationEffect,
  AnimationEvent,
  AnimationPlaybackEvent,
  AnimationTimeline,
  Animations,
  CSSAnimation,
  CSSTransition,
  DocumentTimeline,
  KeyframeEffect,
  ScrollTimeline,
  TransitionEvent,
  ViewTimeline,
};
