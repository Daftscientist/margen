'use strict';

/**
 * The dictionaries that a member returns (`effect.getTiming()`), as plain objects. In C one is a struct that owns the
 * strings and lists in it until its `_clear` function is called (docs/BINDINGS.md, section 5): everything is copied out of
 * it first. The struct's members and their kinds are in the generated abi.js, and the conversions in web.js.
 */

const { STRUCTS } = require('./abi');
const { layoutOf } = require('./layout');
const library = require('./library');

const decoder = new TextDecoder('utf-8', { fatal: false });

const addressAt = (view, offset) => Number(view.getBigUint64(offset, true));

/** The text of a string that someone else owns, or null. */
function copyText(view, offset) {
  const address = addressAt(view, offset);
  return address ? decoder.decode(library.copyOf(address, addressAt(view, offset + 8))) : null;
}

/** The member of a C struct at `offset`: a number, a text, an address, a list as `[items, length]` or a union's own view. */
function read(view, offset, kind) {
  switch (kind) {
    case 'bool': return view.getUint8(offset) !== 0;
    case 'i32': return view.getInt32(offset, true);
    case 'u32': return view.getUint32(offset, true);
    case 'f64': return view.getFloat64(offset, true);
    case 'optional_u32': return view.getUint8(offset) !== 0 ? view.getUint32(offset + 4, true) : null;
    case 'optional_f64': return view.getUint8(offset) !== 0 ? view.getFloat64(offset + 8, true) : null;
    case 'string': return copyText(view, offset);
    case 'ptr': return addressAt(view, offset);
    case 'array': return [addressAt(view, offset), addressAt(view, offset + 8)];
    default:
      if (!(kind in STRUCTS)) throw new TypeError(`cannot read a ${kind}`);
      return new DataView(view.buffer, view.byteOffset + offset, layoutOf(kind).size);
  }
}

/** The numbers in a list that something else owns. */
function copyNumbers([items, length]) {
  return length ? Array.from(new Float64Array(library.copyOf(items, length * 8).buffer)) : [];
}

/** The JavaScript value of a union inside a returned dictionary, which stays the owner of a string in it. */
function copyUnion(union, view) {
  const tag = view.getInt32(0, true);
  if (tag < 0) return null;
  switch (union.members[tag].kind) {
    case 'boolean': return view.getUint8(8) !== 0;
    case 'number': return view.getFloat64(8, true);
    case 'string': return copyText(view, 8);
    default: throw new TypeError(`${union.name} is not expected in a dictionary`);
  }
}

/** One dictionary: `fields` maps each name to its C member, its conversion and whether the engine may leave it out. */
class ResultDictionary {
  constructor(functions, c, fields) {
    this.functions = functions;
    this.c = c;
    this.fields = Object.entries(fields);
  }

  /** The dictionary in the struct that `view` shows, which stays as it is. */
  copy(view) {
    const { struct: kinds } = STRUCTS[this.c];
    const { offsets } = layoutOf(this.c);
    const result = {};
    for (const [name, { member, convert, optional }] of this.fields) {
      const value = read(view, offsets[member], kinds[member]);
      if (optional && value === null) continue;
      result[name] = convert(value);
    }
    return result;
  }

  /** The same, and then the struct is given back to the library. */
  take(view) {
    try {
      return this.copy(view);
    } finally {
      this.functions[`${this.c}_clear`](library.addressOfView(view));
    }
  }

  /** The same, or null for a struct whose string `mark`, which every such dictionary has, is null. */
  takeNullable(view, mark) {
    return addressAt(view, layoutOf(this.c).offsets[mark]) ? this.take(view) : null;
  }

  /** The dictionaries in a list that something else owns. */
  copyList([items, length]) {
    const { size } = layoutOf(this.c);
    const { buffer } = library.copyOf(items, size * length);
    return Array.from({ length }, (_, i) => this.copy(new DataView(buffer, i * size, size)));
  }

  /** The dictionaries in an owned list, which `free` gives back. */
  takeList(list, free) {
    try {
      return this.copyList(list);
    } finally {
      free({ address: list[0], length: list[1] });
    }
  }
}

module.exports = { ResultDictionary, copyNumbers, copyUnion };
