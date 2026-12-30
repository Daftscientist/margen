'use strict';

/**
 * Keyframes as the web writes them, `[{ opacity: 0 }, { opacity: 1 }]` or `{ opacity: [0, 1] }`, from and to the list that
 * the C interface has. The steps are those of "process a keyframes argument" in the Web Animations specification
 * (https://drafts.csswg.org/web-animations-1/#processing-a-keyframes-argument), up to the parsing of easings and values,
 * which is the engine's.
 */

const { cssProperties, notAnimatable } = require('../css_properties');

/** `margin-left` as a member of a keyframe: `marginLeft`. Two names are taken by the keyframe's own members. */
function memberOf(property) {
  if (property.startsWith('--')) return property;
  if (property === 'float') return 'cssFloat';
  if (property === 'offset') return 'cssOffset';
  return property.replace(/-([a-z])/g, (_, letter) => letter.toUpperCase());
}

/** The CSS property of each member that can be animated. `webkitTransform` is accepted for `WebkitTransform`, as in a style. */
const propertyOf = new Map();
for (const property of cssProperties) {
  if (notAnimatable.has(property)) continue;
  const member = memberOf(property);
  propertyOf.set(member, property);
  if (property.startsWith('-webkit-')) propertyOf.set(`w${member.slice(1)}`, property);
}

/** The members of `keyframe` that are CSS properties an animation can change, in the order that the web reads them in. */
function animated(keyframe) {
  return Object.keys(keyframe).filter((member) => propertyOf.has(member) || member.startsWith('--')).sort(byCodePoint);
}

function byCodePoint(a, b) {
  const [left, right] = [[...a], [...b]];
  for (let i = 0; i < Math.min(left.length, right.length); i++) {
    if (left[i] !== right[i]) return left[i].codePointAt(0) - right[i].codePointAt(0);
  }
  return left.length - right.length;
}

const isObject = (value) => (typeof value === 'object' && value !== null) || typeof value === 'function';

/**
 * The offset of a keyframe: a number, a place in a range of a scroll-driven timeline (`'entry 25%'`), or null for one that is spaced
 * between its neighbours.
 */
function offsetOf(value) {
  if (value === null || value === undefined) return null;
  if (typeof value === 'string') return value;
  if (isObject(value) && value.rangeName !== undefined) return `${value.rangeName} ${value.offset ?? ''}`;   // the web's TimelineRangeOffset
  const offset = Number(value);
  if (!Number.isFinite(offset)) throw new TypeError(`'${value}' is not the offset of a keyframe: use a number from 0 to 1`);
  return offset;
}

/** A member that takes a value or a list of them, as a list. */
function listOf(value, convert) {
  if (isObject(value) && typeof value[Symbol.iterator] === 'function') return Array.from(value, convert);
  return [convert(value)];
}

const text = (value) => `${value}`;

/** One keyframe of the list form. */
function fromObject(keyframe) {
  if (keyframe === null || keyframe === undefined) return { properties: [] };
  if (!isObject(keyframe)) throw new TypeError('a keyframe must be an object');
  // Read in this order, which a getter can see.
  const { composite, easing, offset } = keyframe;
  const made = { offset: offsetOf(offset), properties: [] };
  if (composite !== undefined) made.composite = text(composite);
  if (easing !== undefined) made.easing = text(easing);
  for (const member of animated(keyframe)) {
    made.properties.push({ name: propertyOf.get(member) ?? member, value: text(keyframe[member]) });
  }
  return made;
}

/** The keyframes of the form that has a list of values for each property. */
function fromLists(lists, checkEasing) {
  const { composite, easing, offset } = lists;
  const composites = composite === undefined ? [] : listOf(composite, text);
  const easings = easing === undefined ? [] : listOf(easing, text);
  const offsets = offset === undefined ? [] : listOf(offset, offsetOf);

  // The values of a property are spaced evenly. What falls on the same place is one keyframe.
  const places = new Map();
  for (const member of animated(lists)) {
    const values = listOf(lists[member], text);
    values.forEach((value, i) => {
      const place = values.length === 1 ? 1 : i / (values.length - 1);
      if (!places.has(place)) places.set(place, { offset: null, properties: [] });
      places.get(place).properties.push({ name: propertyOf.get(member) ?? member, value });
    });
  }
  const made = [...places.entries()].sort(([a], [b]) => a - b).map(([, keyframe]) => keyframe);

  made.forEach((keyframe, i) => {
    if (i < offsets.length) keyframe.offset = offsets[i];
    if (easings.length > 0) keyframe.easing = easings[i % easings.length];
    if (composites.length > 0) keyframe.composite = composites[i % composites.length];
  });
  // An easing or an operation without a keyframe must still be a valid one.
  easings.slice(made.length).forEach(checkEasing);
  for (const operation of composites.slice(made.length)) {
    if (!['replace', 'add', 'accumulate', 'auto'].includes(operation)) throw new TypeError(`'${operation}' is not a CompositeOperationOrAuto`);
  }
  return made;
}

/**
 * The list of `Keyframe` dictionaries of the C interface for a `keyframes` argument. `checkEasing` throws the web's
 * TypeError for a text that is not an easing.
 */
function keyframesOf(keyframes, checkEasing) {
  if (keyframes === null || keyframes === undefined) return [];
  if (!isObject(keyframes)) throw new TypeError('keyframes must be an object');
  const iterate = keyframes[Symbol.iterator];
  if (iterate === undefined || iterate === null) return fromLists(keyframes, checkEasing);
  if (typeof iterate !== 'function') throw new TypeError('keyframes are not iterable');
  return Array.from(keyframes, fromObject);
}

/** A keyframe of `effect.getKeyframes()`: the properties are members of it. */
function keyframeOf({ offset, computedOffset, easing, composite, properties }) {
  const keyframe = { offset, computedOffset, easing, composite };
  for (const { name, value } of properties) keyframe[memberOf(name)] = value;
  return keyframe;
}

module.exports = { keyframeOf, keyframesOf };
