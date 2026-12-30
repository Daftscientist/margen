/** The keyframes of `element.animate()` and `new KeyframeEffect()`, in the shapes of lib.dom.d.ts. */

import type { CompositeOperationOrAuto } from './web';

/** One keyframe: CSS properties in camel case (`marginLeft`), or custom ones (`'--size'`), with their values. */
export interface Keyframe {
  /** From 0 to 1, or a place in a range of a scroll-driven timeline: `'entry 25%'`. */
  offset?: number | string | null;
  easing?: string;
  composite?: CompositeOperationOrAuto;
  [property: string]: string | number | null | undefined;
}

/** All keyframes together, with a list of values for each property: `{ opacity: [0, 1] }`. */
export interface PropertyIndexedKeyframes {
  offset?: number | string | (number | string | null)[];
  easing?: string | string[];
  composite?: CompositeOperationOrAuto | CompositeOperationOrAuto[];
  [property: string]: string | string[] | number | null | (number | string | null)[] | undefined;
}

/** What `effect.getKeyframes()` returns. `computedOffset` is the offset that a keyframe without one of its own got. */
export interface ComputedKeyframe {
  offset: number | string | null;
  computedOffset: number;
  easing: string;
  composite: CompositeOperationOrAuto;
  [property: string]: string | number | null | undefined;
}
