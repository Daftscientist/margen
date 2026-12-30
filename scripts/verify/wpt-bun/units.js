// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
'use strict';

/**
 * Times, offsets and ranges of animations as a script of the web has them. Where the time of an animation is a percentage of a
 * scroll-driven timeline, a browser's script gets an object, `CSSUnitValue { value: 25, unit: 'percent' }`, and the interface of
 * Margen's packages gives its text, `'25%'`. This turns one into the other, both ways, and changes nothing else: every value comes
 * from the engine and every text goes to it.
 *
 * It is for the pages about animations only. The CSS Typed OM has pages of its own (css/css-typed-om), which must not pass because
 * of a class written here.
 */

const USED_BY = /^(scroll-animations|web-animations|css\/css-animations|css\/css-transitions)\//;

/** The units that are not their own name in `CSS.<name>()` and in the text of a value. */
const TEXT_OF_UNIT = { percent: '%', number: '' };
const UNITS = ['number', 'percent', 'px', 'cm', 'mm', 'in', 'pt', 'pc', 'Q', 'em', 'rem', 'ex', 'ch', 'vw', 'vh', 'vmin', 'vmax', 's', 'ms', 'deg'];

class CSSNumericValue {}

class CSSUnitValue extends CSSNumericValue {
  constructor(value, unit) {
    super();
    if (!UNITS.includes(unit)) throw new TypeError(`'${unit}' is not a unit`);
    this.value = Number(value);
    this.unit = unit;
  }
  toString() { return `${this.value}${TEXT_OF_UNIT[this.unit] ?? this.unit}`; }
}

const isObject = (value) => typeof value === 'object' && value !== null;

/** `'25%'` and `'10px'` as an object. Anything else (a number, null, a calculation) stays what it is. */
function unitValueOf(text) {
  const [, value, unit] = (typeof text === 'string' && text.match(/^(-?[\d.]+(?:e[+-]?\d+)?)(%|px)$/)) || [];
  return unit === undefined ? text : new CSSUnitValue(value, unit === '%' ? 'percent' : unit);
}

/** The edge of a range, `'entry 25%'`, as the web's TimelineRangeOffset; `'normal'` stays text. */
function rangeOf(text) {
  if (typeof text !== 'string' || text === 'normal') return text;
  const [, rangeName, offset] = text.match(/^(?:([a-z-]+) )?(.*)$/);
  return { rangeName: rangeName ?? 'omitted', offset: unitValueOf(offset) };
}

/** The text of what a script gives as the edge of a range. */
function rangeText(range) {
  if (!isObject(range) || range instanceof CSSNumericValue) return range;
  const { rangeName, offset } = range;
  return [rangeName, offset].filter((part) => part !== undefined).join(' ') || 'normal';
}

function install({ window, prototypeOf }) {
  const define = (target, name, value) => Object.defineProperty(target, name, { value, writable: true, enumerable: true, configurable: true });
  define(window, 'CSSNumericValue', CSSNumericValue);
  define(window, 'CSSUnitValue', CSSUnitValue);
  for (const unit of UNITS) define(window.CSS, unit, (value) => new CSSUnitValue(value, unit));

  /** Passes what the attributes `names` of an interface give through `read`, and what they are given through `write`. */
  function convert(idl, names, read, write = (value) => value) {
    const prototype = prototypeOf(idl);
    for (const name of names) {
      const { get, set, ...rest } = Object.getOwnPropertyDescriptor(prototype, name);
      const converted = { ...rest, get: { [`get ${name}`]() { return read(get.call(this)); } }[`get ${name}`] };
      if (set) converted.set = { [`set ${name}`](value) { set.call(this, write(value)); } }[`set ${name}`];
      Object.defineProperty(prototype, name, converted);
    }
  }
  convert('Animation', ['startTime', 'currentTime'], unitValueOf);
  convert('Animation', ['rangeStart', 'rangeEnd'], rangeOf, rangeText);
  convert('AnimationTimeline', ['currentTime', 'duration'], unitValueOf);
  convert('AnimationPlaybackEvent', ['currentTime', 'timelineTime'], unitValueOf);
  convert('ViewTimeline', ['startOffset', 'endOffset'], (pixels) => (pixels === null ? null : new CSSUnitValue(pixels, 'px')));

  const wrap = (idl, name, around) => {
    const prototype = prototypeOf(idl);
    const { value: engine, ...rest } = Object.getOwnPropertyDescriptor(prototype, name);
    const value = around(engine);
    Object.defineProperties(value, { name: { value: name, configurable: true }, length: { value: engine.length, configurable: true } });
    Object.defineProperty(prototype, name, { ...rest, value });
  };
  wrap('AnimationEffect', 'getComputedTiming', (engine) => function () {
    const timing = engine.call(this);
    for (const name of ['duration', 'endTime', 'activeDuration', 'localTime']) timing[name] = unitValueOf(timing[name]);
    return timing;
  });
  wrap('KeyframeEffect', 'getKeyframes', (engine) => function () {
    return engine.call(this).map((keyframe) => (typeof keyframe.offset === 'string' ? { ...keyframe, offset: rangeOf(keyframe.offset) } : keyframe));
  });
  wrap('Element', 'animate', (engine) => function (...args) {
    const options = args[1];
    if (isObject(options) && (isObject(options.rangeStart) || isObject(options.rangeEnd))) {
      args[1] = Object.create(options, { rangeStart: { value: rangeText(options.rangeStart) }, rangeEnd: { value: rangeText(options.rangeEnd) } });
    }
    return engine.apply(this, args);
  });
}

module.exports = { USED_BY, install };
