/** The keyframes of `element.animate()` and `new KeyframeEffect()`, in the shapes of lib.dom.d.ts. */

import type { CompositeOperationOrAuto } from './web';

/** One keyframe: CSS properties in camel case (`marginLeft`), or custom ones (`'--size'`), with their values. */
export interface Keyframe {
  offset?: number | null;
  easing?: string;
  composite?: CompositeOperationOrAuto;
  [property: string]: string | number | null | undefined;
}

/** All keyframes together, with a list of values for each property: `{ opacity: [0, 1] }`. */
export interface PropertyIndexedKeyframes {
  offset?: number | (number | null)[];
  easing?: string | string[];
  composite?: CompositeOperationOrAuto | CompositeOperationOrAuto[];
  [property: string]: string | string[] | number | null | (number | null)[] | undefined;
}

/** What `effect.getKeyframes()` returns. `computedOffset` is the offset that a keyframe without one of its own got. */
export interface ComputedKeyframe {
  offset: number | null;
  computedOffset: number;
  easing: string;
  composite: CompositeOperationOrAuto;
  [property: string]: string | number | null | undefined;
}
