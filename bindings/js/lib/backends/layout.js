'use strict';

/**
 * The memory layout of the C structs that dictionaries and unions are (docs/BINDINGS.md, sections 5 and 7), worked out
 * the way a C compiler does for the 64-bit platforms Margen supports: each member at the next multiple of its own
 * alignment, the struct padded to its largest alignment. The generated `dom_ffi.js` lists every member of the C struct
 * with its kind, in the order of the header; nothing here knows a particular dictionary, so a member added to the header
 * only has to be regenerated into that list. `bindings/layout/check.py` compares these numbers with the C compiler's.
 *
 * Kinds: `size` (a `size_t`), `bool`, `u32`, `i32` (a C enum), `ptr` (any pointer), `str` (`margen_str`),
 * `str_slice` (`margen_str_slice`) and `f64`.
 */

/** [size, alignment] of each kind. */
const KINDS = {
  size: [8, 8], bool: [1, 1], u32: [4, 4], i32: [4, 4], ptr: [8, 8], str: [16, 8], str_slice: [16, 8], f64: [8, 8],
};

function kindOf(kind) {
  const found = KINDS[kind];
  if (!found) throw new TypeError(`unknown struct member kind '${kind}'`);
  return found;
}

function alignUp(value, alignment) {
  return Math.ceil(value / alignment) * alignment;
}

/** `members` is a list of `{ member, kind }`: returns `{ size, align, offsets }`, with the offset of each member by name. */
function structLayout(members) {
  const offsets = {};
  let end = 0;
  let align = 1;
  for (const { member, kind } of members) {
    const [size, alignment] = kindOf(kind);
    const offset = alignUp(end, alignment);
    offsets[member] = offset;
    end = offset + size;
    align = Math.max(align, alignment);
  }
  return { size: alignUp(end, align), align, offsets };
}

/**
 * A tagged union: a C enum `tag`, then `value`, a C union of the kinds in `valueKinds` (every member of it, not only the
 * ones the binding can set: the union is as large as the largest). Returns `{ size, align, offsets }` with the offsets
 * of `tag` and `value`.
 */
function unionLayout(valueKinds) {
  const size = Math.max(...valueKinds.map((kind) => kindOf(kind)[0]));
  const align = Math.max(...valueKinds.map((kind) => kindOf(kind)[1]));
  const layout = structLayout([{ member: 'tag', kind: 'i32' }]);
  const valueOffset = alignUp(layout.size, align);
  const total = Math.max(layout.align, align);
  return { size: alignUp(valueOffset + alignUp(size, align), total), align: total, offsets: { tag: 0, value: valueOffset } };
}

/**
 * `margen_window_init` (margen/window.h), which is written by hand rather than generated: every member, in the order of
 * the header. `bindings/layout/check.py` compares it with the header, like the generated structs.
 */
const WINDOW_INIT = structLayout([
  { member: 'struct_size', kind: 'size' },
  { member: 'html', kind: 'str' },
  { member: 'content_type', kind: 'str' },
  { member: 'base_url', kind: 'str' },
  { member: 'width', kind: 'u32' },
  { member: 'height', kind: 'u32' },
  { member: 'device_pixel_ratio', kind: 'f64' },
  { member: 'media_type', kind: 'str' },
  { member: 'color_scheme', kind: 'str' },
  { member: 'engines', kind: 'ptr' },
  { member: 'engine_count', kind: 'size' },
]);

module.exports = { KINDS, structLayout, unionLayout, WINDOW_INIT };
