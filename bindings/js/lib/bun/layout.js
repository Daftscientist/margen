'use strict';

/**
 * The memory layout of the C structs that dictionaries and unions are (docs/BINDINGS.md, sections 5 and 7), worked out
 * the way a C compiler does for the 64-bit platforms Margen supports: each member at the next multiple of its own
 * alignment, the struct padded to its largest alignment. The generated `abi.js` lists every member of the C struct
 * with its kind, in the order of the header; nothing here knows a particular dictionary, so a member added to the header
 * only has to be regenerated into that list. `bindings/layout/check.py` compares these numbers with the C compiler's.
 *
 * Kinds: `size` (a `size_t`), `bool`, `i16`, `u16`, `u32`, `i32` (an enumeration too), `f64`, `ptr` (a handle or a function) and
 * `ref` (memory of the caller's), `str` (`margen_str`), `string` (`margen_string`), `slice` (any `margen_*_slice`), `array` (any `margen_*_array`),
 * `optional_u32`, `optional_bool` and `optional_f64`. The name of another struct is that struct, held by value.
 */

const { STRUCTS } = require('./abi');

/** [size, alignment] of each kind. */
const KINDS = {
  size: [8, 8], bool: [1, 1], i16: [2, 2], u16: [2, 2], u32: [4, 4], i32: [4, 4], f64: [8, 8], ptr: [8, 8], ref: [8, 8],
  str: [16, 8], string: [16, 8], slice: [16, 8], array: [16, 8], optional_u32: [8, 4], optional_bool: [2, 1], optional_f64: [16, 8],
  load_limits: [56, 8],   // uint64_t[MARGEN_WINDOW_LOAD_LIMIT_COUNT]
};

function kindOf(kind) {
  if (kind in STRUCTS) {
    const { size, align } = layoutOf(kind);
    return [size, align];
  }
  const found = KINDS[kind];
  if (!found) throw new TypeError(`unknown struct member kind '${kind}'`);
  return found;
}

function alignUp(value, alignment) {
  return Math.ceil(value / alignment) * alignment;
}

/** `members` maps each member to its kind: returns `{ size, align, offsets, hasFloat }`, with the offset of each member. */
function structLayout(members) {
  const offsets = {};
  let end = 0;
  let align = 1;
  for (const [member, kind] of Object.entries(members)) {
    const [size, alignment] = kindOf(kind);
    const offset = alignUp(end, alignment);
    offsets[member] = offset;
    end = offset + size;
    align = Math.max(align, alignment);
  }
  return { size: alignUp(end, align), align, offsets, hasFloat: Object.values(members).includes('f64') };
}

/**
 * A tagged union: a C enum `tag`, then `value`, a C union as large as the largest of `members`. Returns the same as
 * `structLayout`, with the offsets of `tag` and `value`.
 */
function unionLayout(members) {
  const kinds = Object.values(members);
  const size = Math.max(...kinds.map((kind) => kindOf(kind)[0]));
  const align = Math.max(4, ...kinds.map((kind) => kindOf(kind)[1]));
  const value = alignUp(4, align);
  return { size: alignUp(value + size, align), align, offsets: { tag: 0, value }, hasFloat: kinds.includes('f64') };
}

const layouts = new Map();

/** The layout of the C struct called `name`, from `STRUCTS` (abi.js): `{ struct: members }` or `{ union: members }`. */
function layoutOf(name) {
  let layout = layouts.get(name);
  if (!layout) {
    const { struct, union } = STRUCTS[name];
    layout = union ? unionLayout(union) : structLayout(struct);
    layouts.set(name, layout);
  }
  return layout;
}

/**
 * `margen_window_init` (margen/window.h), which is written by hand rather than generated: every member, in the order of
 * the header. `bindings/layout/check.py` compares it with the header, like the generated structs.
 */
const WINDOW_INIT = structLayout({
  struct_size: 'size',
  html: 'str',
  content_type: 'str',
  base_url: 'str',
  width: 'u32',
  height: 'u32',
  device_pixel_ratio: 'f64',
  media_type: 'str',
  color_scheme: 'str',
  engines: 'ptr',
  engine_count: 'size',
  load_hook: 'ptr',
  load_cors: 'bool',
  load_csp: 'bool',
  load_limits: 'load_limits',
});

module.exports = { layoutOf, WINDOW_INIT };
