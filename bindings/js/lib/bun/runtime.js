'use strict';

/**
 * The runtime layer under the generated `web.js` for Bun: loading the library, converting values, wrapping handles,
 * throwing errors and calling back. Nothing here is specific to one interface. It implements, for JavaScript, the rules of
 * docs/BINDINGS.md: every handle owns its references and releases each once (section 2); a failing call throws (section
 * 9); a callback is a function the engine calls back (section 8); a call is handed to the engine's thread, and the
 * callback it causes runs on the calling JavaScript thread (section 18). Native memory and the calls themselves are in
 * library.js.
 *
 * Values are converted as WebIDL says a browser does: anything becomes text or a number, a missing argument is a TypeError.
 */

const { errorFor } = require('../errors');
const { cssProperties } = require('../css_properties');
const { STRUCTS } = require('./abi');
const { layoutOf } = require('./layout');
const library = require('./library');

const { Memory, NULL, memory } = library;

/** The ABI version these bindings were written for. The library's `margen_abi_version()` must equal it. */
const ABI_VERSION = 1;

/** The key of a wrapper's address, and of the references it owns. */
const kReference = Symbol('margen.reference');

let core = null;
let result = null;

/**
 * Loads the library and checks its ABI version. Called for you on first use. `file` names the shared library; without it
 * `MARGEN_LIBRARY` is used, then the library of the platform package npm installed with `margen`, then `libmargen`
 * through the system's usual search. Calling `load` again does nothing.
 *
 * Every JavaScript thread, the main one or a worker, loads the package for itself and uses documents of its own; a
 * document cannot be passed from one to another. The engine runs on a thread of its own, which each call is handed to
 * (docs/BINDINGS.md, section 18).
 */
function load(file) {
  if (core) return;
  const opened = library.openLibrary(file);
  if (opened.abiVersion() !== ABI_VERSION) {
    throw new Error(`the Margen library has ABI version ${opened.abiVersion()}, these bindings need ${ABI_VERSION}`);
  }
  if (!opened.init()) {
    throw new Error('the Margen engine could not start: another thread of the process is its document thread (docs/BINDINGS.md, section 18)');
  }
  core = opened;
  result = new library.Result();
  library.compileHelpers();
}

/** Runs the releases that `margen_release_later` queued. Any thread may call it. */
function drainReleaseQueue() {
  load();
  core.drainReleaseQueue();
}

// ---------------------------------------------------------------------------------------------------------------------
// Errors
// ---------------------------------------------------------------------------------------------------------------------

/**
 * What a callback threw whose answer the engine waits for (a NodeFilter): the web throws it out of the call that ran the
 * callback, and so does `check`.
 */
let thrown = null;

/** Throws the error of a call that failed. Must be called right after it: the message is the last error of this thread. */
function check(status) {
  if (thrown) {
    library.takeDescription(0);
    const { error } = thrown;
    thrown = null;
    throw error;
  }
  if (status !== 0) throw lastError(status);
}

function lastError(status) {
  const read = (address) => (address ? library.takeText(address, core.strlen(address)) : '');
  return errorFor(status, read(core.lastErrorName()), read(core.lastErrorMessage()));
}

/** Throws the web's TypeError for a call with too few arguments. */
function need(given, count) {
  if (given.length < count) {
    throw new TypeError(`${count} argument${count === 1 ? '' : 's'} required, but only ${given.length} present`);
  }
}

function illegalConstructor(Class) {
  return new TypeError(`${Class.name} cannot be created directly; get one from the API that returns it`);
}

// ---------------------------------------------------------------------------------------------------------------------
// Plain values and strings
// ---------------------------------------------------------------------------------------------------------------------

/** A string parameter: any value becomes text, as in a browser; a Symbol is a TypeError. */
function str(value) {
  return library.encodeText(typeof value === 'string' ? value : `${value}`);
}

function nullableStr(value) {
  return value === null || value === undefined ? NULL : str(value);
}

/** An argument that may be left out: only `undefined` leaves it out, as in a browser. */
function optionalStr(value) {
  return value === undefined ? NULL : str(value);
}

/** The attributes that take null as the empty string (`element.innerHTML = null`). */
function strOrEmpty(value) {
  return value === null ? library.empty : str(value);
}

/** A string result that is never null. */
function text(value) {
  return value ?? '';
}

/** `margen_optional_u32` in one word: the flag in the lowest byte, the number in the upper half. */
function optionalU32(value) {
  return value === null || value === undefined ? 0 : 1n | (BigInt(value >>> 0) << 32n);
}

/** `margen_optional_f64`, in memory of its own: a flag, then the number. Only `undefined` leaves it out; null is 0, as on the web. */
function optionalF64(value) {
  const optional = library.memory(16);
  if (value !== undefined) {
    optional.view.setUint8(0, 1);
    optional.view.setFloat64(8, Number(value), true);
  }
  return optional;
}

function optionalBool(value) {
  return value === undefined ? 0 : value ? 0x101 : 1;
}

/** An IDL enumeration: a string in JavaScript, the string's position in C. */
class Enumeration {
  constructor(name, values) {
    this.name = name;
    this.values = values;
  }

  has(value) {
    return this.values.includes(`${value}`);
  }

  arg(value) {
    const position = this.values.indexOf(`${value}`);
    if (position < 0) throw new TypeError(`'${value}' is not a ${this.name}: use one of ${this.values.join(', ')}`);
    return position;
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Lists
// ---------------------------------------------------------------------------------------------------------------------

function listOf(values) {
  if (values === null || values === undefined || typeof values !== 'object' || typeof values[Symbol.iterator] !== 'function') {
    throw new TypeError('expected an iterable object');
  }
  return [...values];
}

/** A slice of 64-bit words: addresses, numbers, or the two words of each string. */
function words(values, length, keep) {
  return length === 0 ? library.empty : new Memory(values, length, keep);
}

function strings(values) {
  const items = listOf(values).map(str);
  const pairs = new BigUint64Array(items.length * 2);
  items.forEach((item, i) => {
    pairs[2 * i] = BigInt(item.address);
    pairs[2 * i + 1] = BigInt(item.length);
  });
  return words(pairs, items.length, items);
}

function handles(values, Class) {
  const items = listOf(values);
  return words(BigUint64Array.from(items, (item) => BigInt(handle(item, Class))), items.length, items);
}

function numbers(values) {
  const items = Float64Array.from(listOf(values), Number);
  return words(items, items.length);
}

/** The slice that `convert` makes of a list, or the null one of `null`: an empty list has an address. */
function nullableList(values, convert) {
  return values === null || values === undefined ? NULL : convert();
}

/** A returned list that may be null. */
function takeNullableList(array, take) {
  return array[0] === 0 ? null : take(array);
}

/** The web's `Date`, from the number it holds. */
function dateOf(milliseconds) {
  return milliseconds === null ? null : new Date(milliseconds);
}

/** The other way. As on the web, a date that is not one is null, and something else is a TypeError. */
function millisecondsOf(date) {
  if (date === null || date === undefined) return null;
  if (!(date instanceof Date)) throw new TypeError('expected a Date or null');
  return Number.isNaN(date.getTime()) ? null : date.getTime();
}

// ---------------------------------------------------------------------------------------------------------------------
// Handles
// ---------------------------------------------------------------------------------------------------------------------

/**
 * The references a wrapper owns: one, and one more for every later time the engine returned the same object. They are
 * dropped when the wrapper is collected.
 *
 * The last one is given back by a call of its own, from this thread. It can end the object and every node below it, with
 * their listeners, and the engine frees a listener on the thread whose call ended it: that must be this one (see
 * `callbacks`). So nothing here goes into the library's release queue (`margen_release_later`), which all threads share
 * and any of them may run.
 */
class Reference {
  constructor(address, info) {
    this.address = address;
    this.info = info;
    this.count = 1;
  }

  /** Gives back all references but one. The object stays, so nothing is freed and this is one hand-over. */
  releaseExtra() {
    const extra = this.count - 1;
    if (extra === 0) return;
    this.count = 1;
    const { functions, c } = this.info;
    if (library.releaseExtra(`${c}_release`, this.address, extra)) return;
    for (let i = 0; i < extra; i++) functions[`${c}_release`](this.address);
  }

  /** Gives back every reference. */
  release() {
    this.releaseExtra();
    this.count = 0;
    this.info.functions[`${this.info.c}_release`](this.address);
  }
}

/** The most references a wrapper collects before it gives back all but one. */
const MOST_REFERENCES = 64;

const collected = new FinalizationRegistry((reference) => {
  const { live } = reference.info.root;
  if (live.get(reference.address)?.deref() === undefined) live.delete(reference.address);
  try {
    reference.release();
  } catch {
    // A finalizer must not throw; the object stays alive, which the leak counters of the tests would show.
  }
});

/** What `define` was told about each class. */
const infos = new WeakMap();
const infoByC = new Map();

/**
 * Base class of every interface: owns references to one object of the engine.
 *
 * Subclasses are generated, one per interface, and inherit as the IDL does: an `Element` is a `Node` is an `EventTarget`,
 * and since every handle of one object holds the same address (docs/BINDINGS.md, section 12) an `Element` can be passed
 * anywhere a `Node` is expected.
 *
 * One object of the engine has one wrapper at a time, so `a === b` compares nodes as in a page. The engine's object is
 * released when the wrapper is garbage collected.
 */
class Handle {
  constructor() {
    throw illegalConstructor(new.target);
  }

  /** `object` if it implements this interface, else null. Objects already come as their most specific class, so
   * `object instanceof HTMLInputElement` says the same. */
  static downcast(object) {
    if (!(object instanceof Handle)) throw new TypeError('expected an object of the engine');
    return object instanceof this ? object : null;
  }

  /** Whether `other` is the same object of the engine; `===` says the same. */
  equals(other) {
    return this === other;
  }
}

/** The address in `this`, for a method called on a wrapper; a TypeError for one taken off it, as in a browser. */
function self(wrapper) {
  const reference = wrapper[kReference];
  if (reference === undefined) throw new TypeError('Illegal invocation');
  return reference.address;
}

/** The address in an argument, checked to be of the interface the C function needs. */
function handle(value, Class) {
  if (!(value instanceof Class)) throw new TypeError(`expected a ${Class.name}, not ${described(value)}`);
  return value[kReference].address;
}

function optionalHandle(value, Class) {
  return value === null || value === undefined ? 0 : handle(value, Class);
}

function described(value) {
  return value === null || typeof value !== 'object' ? String(value) : (value.constructor?.name ?? 'an object');
}

/**
 * The wrapper of an object the engine returned as a `Class`, taking over one reference. No address is null.
 *
 * The wrapper is of the most specific class (`querySelector('a')` gives an `HTMLAnchorElement`), and the same one as last
 * time while the program still holds it.
 */
function wrap(address, Class) {
  if (!address) return null;
  const info = infos.get(Class);
  const { live } = info.root;
  const description = library.takeDescription(address);
  const known = live.get(address)?.deref();
  if (known !== undefined) {
    const reference = known[kReference];
    reference.count += 1;
    if (reference.count >= MOST_REFERENCES) reference.releaseExtra();
    return known;
  }
  return adopt(address, info, (classFrom(description) ?? mostSpecific(address, info)).Class.prototype);
}

/** What a constructor returns: the new object, of the class that was called with `new` (which may derive from ours). */
function construct(address, Class, newTarget) {
  return adopt(address, infos.get(Class), newTarget.prototype);
}

function adopt(address, info, prototype) {
  const reference = new Reference(address, info);
  const object = Object.create(prototype);
  Object.defineProperty(object, kReference, { value: reference });
  const wrapper = info.named ? new Proxy(object, namedProperties) : object;
  info.root.live.set(address, new WeakRef(wrapper));
  collected.register(wrapper, reference);
  return wrapper;
}

/** The wrapper for a handle the engine lends (a callback's argument): takes a reference of its own if it is a new one. */
function borrow(address, Class) {
  if (!address) return null;
  const { functions, c, root } = infos.get(Class);
  const known = root.live.get(address)?.deref();
  if (known !== undefined) return known;
  return wrap(functions[`${c}_retain`](address), Class);
}

function borrowAll([items, length], Class) {
  return library.pointersAt(items, length).map((address) => borrow(address, Class));
}

/** The objects in an owned array of handles. Each wrapper takes over its reference; the array itself is freed. */
function takeHandles([items, length], Class, free) {
  const addresses = library.pointersAt(items, length);
  free({ address: items, length: 0 });
  return addresses.map((address) => wrap(address, Class));
}

/**
 * The classes that a node's type says without a cast (`Node.TEXT_NODE` is 3). Elements, documents and fragments have more
 * specific classes, which are looked for.
 */
const NODE_CLASSES = {
  1: 'margen_element', 2: 'margen_attr', 3: 'margen_text', 4: 'margen_cdata_section', 7: 'margen_processing_instruction',
  8: 'margen_comment', 9: 'margen_document', 10: 'margen_document_type', 11: 'margen_document_fragment',
};

/**
 * The namespaces whose elements have classes of their own: the class above them all, and the class of the elements with a
 * local name, learned from the first of them (`a` is HTMLAnchorElement in the first and SVGAElement in the second).
 */
const ELEMENT_FAMILIES = [{ c: 'margen_html_element', classes: new Map() }, { c: 'margen_svg_element', classes: new Map() }];

/** Whether the library has a function. Only the C test double lacks some. */
const available = new Map();
function has(functions, name) {
  if (!available.has(name)) {
    let found = true;
    try {
      functions[name];
    } catch {
      found = false;
    }
    available.set(name, found);
  }
  return available.get(name);
}

/** Is the object an instance of the interface? No, if the library does not know the interface. */
function isA(address, info) {
  const name = `${info.c}_downcast`;
  return has(info.functions, name) && Boolean(info.functions[name](address));
}

/** The class of a node that the call which returned it described, or undefined if that does not tell. */
function classFrom(description) {
  if (!description) return undefined;
  // Which interface an HTML or SVG element has depends on its local name alone (HTML, "Elements in the DOM").
  if (description.family > 0) return ELEMENT_FAMILIES[description.family - 1].classes.get(description.name);
  const { type } = description;
  return type === 9 || type === 11 ? undefined : infoByC.get(NODE_CLASSES[type]);
}

/** The first of the classes whose cast the object passes. */
function firstOf(address, classes) {
  const names = classes.casts?.length === classes.length ? classes.casts : (classes.casts = classes.map(({ c }) => `${c}_downcast`));
  const position = library.firstCast(address, names);
  return position === undefined ? classes.find((child) => isA(address, child)) : classes[position];
}

/** The most specific class of an object known to be of the class of `info`, by the library's checked casts. */
function mostSpecific(address, info) {
  let found = info;
  while (found.children.length > 0) {
    if (found.c === 'margen_element' || ELEMENT_FAMILIES.some(({ c }) => c === found.c)) return elementClass(address, found);
    if (found.c === 'margen_node' && has(found.functions, 'margen_node_node_type')) {
      const type = found.functions.margen_node_node_type(address);
      found = infoByC.get(NODE_CLASSES[type]);
      if (type !== 1 && type !== 9 && type !== 11) return found;
      continue;
    }
    const next = firstOf(address, found.children);
    if (!next) break;
    found = next;
  }
  return found;
}

function elementClass(address, info) {
  if (!has(info.functions, 'margen_element_local_name')) return info;
  const name = info.functions.margen_element_local_name(address);
  for (const { classes } of ELEMENT_FAMILIES) {
    const known = classes.get(name);
    // The cast is still checked: an HTML `a` and an SVG `a` have the same name.
    if (known && isA(address, known)) return known;
  }
  for (const { c, classes } of ELEMENT_FAMILIES) {
    let found = infoByC.get(c);
    if (found !== info && !isA(address, found)) continue;
    // Down to the class that has no class below it which the object is of too.
    for (let below = found; below; below = found.children.length > 0 ? firstOf(address, found.children) : undefined) found = below;
    classes.set(name, found);
    return found;
  }
  return info;
}

// ---------------------------------------------------------------------------------------------------------------------
// Classes
// ---------------------------------------------------------------------------------------------------------------------

/**
 * Finishes a generated class: `c` is the start of its C functions' names, `downcast` says that it has a checked cast from
 * its root, `constants` are its constants, `list` says that it is a list, with `length` and `item`, `named` that its named items
 * are properties (`dataset.status`), `pairs` that `keys()` and `values()` give its entries, and `cssProperties` that every
 * CSS property is an attribute.
 */
function define(Class, functions, { c, downcast = false, constants = {}, list = false, named = false, pairs = false, cssProperties: css = false }) {
  for (const [name, value] of Object.entries(constants)) {
    Object.defineProperty(Class, name, { value, enumerable: true });
    Object.defineProperty(Class.prototype, name, { value, enumerable: true });
  }
  if (!c) return;
  const parent = infos.get(Object.getPrototypeOf(Class));
  const info = { Class, c, functions, named, children: [], root: null, live: parent ? null : new Map() };
  info.root = parent ? parent.root : info;
  infos.set(Class, info);
  infoByC.set(c, info);
  if (parent && downcast) {
    // The class with the most classes below it first: an `Element` is likelier than an `Attr`.
    for (let above = parent; above; above = infos.get(Object.getPrototypeOf(above.Class))) above.family = (above.family ?? 1) + 1;
    parent.children.push(info);
    info.siblings = parent.children;
  }
  if (css) defineCssProperties(Class.prototype);
  if (list) defineList(Class);
  if (pairs) definePairs(Class);
  for (const [name, member] of Object.entries(Object.getOwnPropertyDescriptors(Class.prototype))) {
    if (typeof member.value !== 'function' || name === 'constructor') continue;
    const asynchronous = { [`${name}Async`](...args) { return runAsync(() => member.value.apply(this, args)); } }[`${name}Async`];
    Object.defineProperty(Class.prototype, `${name}Async`, { value: asynchronous, writable: true, configurable: true });
  }
}

/** `style.backgroundColor`, `style['background-color']` and `style.webkitUserSelect` for every CSS property. */
function defineCssProperties(prototype) {
  const attribute = (name, property) => {
    if (name in prototype) return;
    Object.defineProperty(prototype, name, {
      get() { return this.getPropertyValue(property); },
      // As in CSSOM: setting an attribute is setProperty, and the empty string or null removes the declaration.
      set(value) { this.setProperty(property, value === null ? '' : value); },
      enumerable: true,
      configurable: true,
    });
  };
  attribute('cssFloat', 'float');
  for (const property of cssProperties) {
    const camel = property.replace(/^-/, '').replace(/-([a-z])/g, (_, letter) => letter.toUpperCase());
    attribute(camel, property);
    attribute(property, property);
    if (property.startsWith('-webkit-')) attribute(`W${camel.slice(1)}`, property);
  }
}

/** The position a property name stands for (`'0'`), or -1. */
function indexOf(name) {
  return typeof name === 'string' && /^(0|[1-9]\d*)$/.test(name) ? Number(name) : -1;
}

/**
 * `list[0]`, `for (const node of list)` and, where the web has them, `forEach`, `keys`, `values` and `entries`.
 *
 * The indexes are looked up in the prototype chain: between the class and its parent sits an object that only sees the
 * names nothing before it has, so the list's own members cost nothing more. It has no way to know the list an `in` asks
 * about, so `0 in list` is false; compare with `length`.
 */
function defineList(Class) {
  const { prototype } = Class;
  // The lists of SVG call it `getItem`.
  const itemOf = 'item' in prototype ? (list, index) => list.item(index) : (list, index) => list.getItem(index);
  const above = Object.getPrototypeOf(prototype);
  Object.setPrototypeOf(prototype, new Proxy(Object.create(above), {
    get(target, name, list) {
      const index = indexOf(name);
      if (index < 0) return Reflect.get(target, name, list);
      const item = index < list.length ? itemOf(list, index) : null;
      return item ?? undefined;
    },
  }));
  const add = (name, value) => Object.defineProperty(prototype, name, { value, writable: true, configurable: true });
  function* values() {
    // A live list is read by position until its end, as a browser does.
    for (let i = 0; i < this.length; i++) yield itemOf(this, i);
  }
  add(Symbol.iterator, values);
  if (Class.name === 'NodeList' || Class.name === 'DOMTokenList') {
    add('values', values);
    add('keys', function* keys() { for (let i = 0; i < this.length; i++) yield i; });
    add('entries', function* entries() { for (let i = 0; i < this.length; i++) yield [i, this.item(i)]; });
    add('forEach', function forEach(callback, thisArg) {
      for (let i = 0; i < this.length; i++) callback.call(thisArg, this.item(i), i, this);
    });
  }
}

/** `for (const [name, value] of formData)`, `entries` and `forEach`. */
function definePairs({ prototype }) {
  const add = (name, value) => Object.defineProperty(prototype, name, { value, writable: true, configurable: true });
  function* entries() {
    const values = this.values();
    for (const [i, name] of this.keys().entries()) yield [name, values[i]];
  }
  add('entries', entries);
  add(Symbol.iterator, entries);
  add('forEach', function forEach(callback, thisArg) {
    for (const [name, value] of this) callback.call(thisArg, value, name, this);
  });
}

/**
 * `element.dataset.status`: the named properties of a `DOMStringMap`. Its own methods win over a `data-` attribute of the
 * same name. As the engine's C API answers it, a name that is not there reads as the empty string, so what this returns
 * for one is `undefined` only when the name cannot be a `data-` attribute; and the names cannot be listed.
 */
const namedProperties = {
  get(target, name, map) {
    if (typeof name === 'symbol' || name in target) return Reflect.get(target, name, map);
    const value = map.namedItem(name);
    return value === '' ? undefined : value;
  },
  set(target, name, value, map) {
    if (typeof name === 'symbol' || name in target) return Reflect.set(target, name, value, map);
    map.setNamedItem(name, value);
    return true;
  },
  deleteProperty(target, name) {
    if (typeof name === 'symbol') return Reflect.deleteProperty(target, name);
    target.deleteNamedProperty(name);
    return true;
  },
  has(target, name) {
    return name in target || (typeof name === 'string' && target.namedItem(name) !== '');
  },
};

// ---------------------------------------------------------------------------------------------------------------------
// Dictionaries and unions
// ---------------------------------------------------------------------------------------------------------------------

/** Writes a converted value into a member of a C struct. */
function store(view, offset, kind, value) {
  if (kind in STRUCTS || kind === 'optional_f64') {   // a struct held by value
    value.bytes.forEach((byte, i) => view.setUint8(offset + i, byte));
    return undefined;
  }
  switch (kind) {
    case 'bool': return view.setUint8(offset, value ? 1 : 0);
    case 'i16': return view.setInt16(offset, value, true);
    case 'u16': return view.setUint16(offset, value, true);
    case 'u32': return view.setUint32(offset, value, true);
    case 'i32': return view.setInt32(offset, value, true);
    case 'f64': return view.setFloat64(offset, value, true);
    case 'ptr': return view.setBigUint64(offset, BigInt(value), true);
    case 'ref': return view.setBigUint64(offset, BigInt(value.address), true);
    case 'str':
    case 'slice':
      view.setBigUint64(offset, BigInt(value.address), true);
      return view.setBigUint64(offset + 8, BigInt(value.length), true);
    default: throw new TypeError(`cannot store a ${kind}`);
  }
}

/**
 * An IDL dictionary: a plain object in JavaScript, a struct in C. `fields` maps each name to its C member, its conversion
 * and whether it is required. The library writes the defaults; a `has_` member says that a value without a default is set.
 */
class Dictionary {
  constructor(functions, name, c, fields) {
    this.name = name;
    this.c = c;
    this.functions = functions;
    this.fields = Object.entries(fields);
    this.required = this.fields.filter(([, field]) => field.required).map(([key]) => key);
  }

  arg(value) {
    if (value === null || value === undefined) {
      if (this.required.length === 0) return NULL;   // every default
      throw new TypeError(`${this.name} needs '${this.required[0]}'`);
    }
    if (typeof value !== 'object' && typeof value !== 'function') throw new TypeError(`expected an object with the members of ${this.name}`);
    const { struct: kinds } = STRUCTS[this.c];
    const { size, offsets } = layoutOf(this.c);
    const made = memory(size);
    made.keep = [value];
    this.functions[`${this.c}_default`](made.address);
    const { view } = made;
    for (const [key, { member, convert, required }] of this.fields) {
      const given = value[key];
      if (given === undefined) {
        if (required) throw new TypeError(`${this.name} needs '${key}'`);
        continue;
      }
      const converted = convert(given);
      made.keep.push(converted, given);
      store(view, offsets[member], kinds[member], converted);
      if (`has_${member}` in offsets) view.setUint8(offsets[`has_${member}`], 1);
    }
    return made;
  }

  /** A slice of the dictionary, one struct after the other. */
  slice(values) {
    const items = listOf(values).map((value) => this.arg(value));
    const { size } = layoutOf(this.c);
    const all = new Uint8Array(size * items.length);
    items.forEach((item, i) => all.set(item.bytes, i * size));
    return words(all, items.length, items);
  }
}

/**
 * An IDL union: the type of the JavaScript value chooses the member, by WebIDL's rules. `members` holds, in the order of the
 * C tags, the `kind` of value, the C `member`, the `class` of an interface and the conversion.
 */
class Union {
  constructor(name, c, members) {
    this.name = name;
    this.c = c;
    this.members = members;
  }

  choose(value) {
    const { members } = this;
    const find = (kind) => members.findIndex((member) => member.kind === kind);
    if (value === null || value === undefined) {
      if (find('dictionary') >= 0) return find('dictionary');
    } else if (typeof value === 'object' || typeof value === 'function') {
      const known = members.findIndex((member) => member.kind === 'interface' && value instanceof member.class());
      if (known >= 0) return known;
      if (find('sequence') >= 0 && typeof value[Symbol.iterator] === 'function') return find('sequence');
      if (find('dictionary') >= 0) return find('dictionary');
    } else if (find(typeof value) >= 0) {
      return find(typeof value);
    }
    for (const kind of ['string', 'number', 'boolean']) {
      if (find(kind) >= 0) return find(kind);
    }
    throw new TypeError(`expected ${this.name}, not ${described(value)}`);
  }

  arg(value) {
    const tag = this.choose(value);
    const { member, convert } = this.members[tag];
    const { union: kinds } = STRUCTS[this.c];
    const { size, offsets } = layoutOf(this.c);
    const made = memory(size);
    const converted = convert(value);
    made.keep = [value, converted];
    made.view.setInt32(offsets.tag, tag, true);
    store(made.view, offsets.value, kinds[member], converted);
    return made;
  }

  /** The address of the struct, or NULL for null and an argument that was left out. */
  optional(value) {
    return value === undefined || value === null ? NULL : this.arg(value);
  }

  /** A slice of the union, one struct after the other. */
  slice(values) {
    const items = values.map((value) => this.arg(value));
    const { size } = layoutOf(this.c);
    const all = new Uint8Array(size * items.length);
    items.forEach((item, i) => all.set(item.bytes, i * size));
    return words(all, items.length, items);
  }

  /** The JavaScript value of a result. */
  take(view) {
    const tag = view.getInt32(0, true);
    if (tag < 0) return null;
    const { kind, class: Class } = this.members[tag];
    switch (kind) {
      case 'boolean': return view.getUint8(8) !== 0;
      case 'number': return view.getFloat64(8, true);
      case 'interface': return wrap(Number(view.getBigUint64(8, true)), Class());
      default: return library.takeText(Number(view.getBigUint64(8, true)), Number(view.getBigUint64(16, true)));
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Callbacks
// ---------------------------------------------------------------------------------------------------------------------

const defaultCallbackErrorHandler = (error) => console.error('Uncaught exception in a Margen callback:', error);
let reportCallbackError = defaultCallbackErrorHandler;

/**
 * Chooses where exceptions thrown by listeners and observers go: as on the web, one is reported and the other listeners
 * still run. The default is `console.error`; call without an argument to go back to it.
 */
function setCallbackErrorHandler(handler = defaultCallbackErrorHandler) {
  if (typeof handler !== 'function') throw new TypeError('handler must be a function');
  reportCallbackError = handler;
}

/**
 * The functions the engine holds, by the number it was given as user data, each with what to do when the engine lets go
 * of it. The library runs callbacks, and the freeing of them, on the JavaScript thread whose call caused them; `bun:ffi`
 * could not take a call from another thread.
 */
const callbacks = new Map();
let nextCallback = 1;
let freeUserData = null;

function register(callback, freed) {
  const id = nextCallback++;
  callbacks.set(id, { callback, freed });
  if (!freeUserData) {
    freeUserData = new library.ffi.JSCallback((data) => {
      const entry = callbacks.get(Number(data));
      callbacks.delete(Number(data));
      entry?.freed?.();
    }, { args: ['ptr'], returns: 'void' });
  }
  return id;
}

/** A C function pointer that calls `body(id, ...values)`, with each argument read by its kind. */
function trampoline(kinds, returns, body) {
  const byAddress = process.platform === 'win32';
  const types = kinds.flatMap((kind) => (kind === 'slice' && !byAddress ? ['ptr', 'u64'] : ['ptr']));
  return new library.ffi.JSCallback((data, ...raw) => {
    let next = 0;
    const values = kinds.map((kind) => {
      const first = Number(raw[next++]);
      if (kind !== 'slice') return first;
      return byAddress ? library.pointersAt(first, 2) : [first, Number(raw[next++])];
    });
    return body(Number(data), values);
  }, { args: ['ptr', ...types], returns: { void: 'void', u16: 'u16' }[returns] });
}

/** Runs a listener or an observer. An exception must not unwind into the engine. */
function report(call) {
  try {
    call();
  } catch (error) {
    reportCallbackError(error);
  }
}

/** An IDL callback function (`MutationCallback`): a function in JavaScript, a function pointer with user data in C. */
class Callback {
  constructor(name, kinds, convert) {
    this.name = name;
    this.kinds = kinds;
    this.convert = convert;
  }

  arg(callback) {
    if (typeof callback !== 'function') throw new TypeError(`expected a function (${this.name})`);
    this.invoke ??= trampoline(this.kinds, 'void', (id, values) => report(() => callbacks.get(id)?.callback(...this.convert(...values))));
    const id = register(callback);
    const made = memory(24);   // { invoke, user_data, free_user_data }, as every callback struct
    [this.invoke.ptr, id, freeUserData.ptr].forEach((word, i) => made.view.setBigUint64(i * 8, BigInt(word), true));
    return made;
  }
}

/**
 * An IDL callback interface (`EventListener`, `NodeFilter`): a function, or an object with the interface's method
 * (`handleEvent`); an object of its own in the engine.
 *
 * The web compares listeners by identity: `removeEventListener` takes off the function that was added. So while the engine
 * holds the object made for a function, the same function gets the same object.
 */
class CallbackInterface {
  constructor(functions, name, c, method, returns, kinds, convert) {
    Object.assign(this, { functions, name, c, method, returns, kinds, convert });
    this.held = new Map();   // the program's function or object: the engine's object
  }

  /** Runs `call` with the address of the engine's object for `value` (0 for null). */
  during(value, call) {
    if (value === null || value === undefined) return call(0);
    if (typeof value !== 'function' && typeof value !== 'object') throw new TypeError(`expected a function (${this.name}) or null`);
    const known = this.held.get(value);
    if (known) return call(known);
    load();
    const id = register(this.caller(value), () => this.held.delete(value));
    this.invoke ??= trampoline(this.kinds, this.returns, this.returns === 'void' ? this.tell : this.ask);
    const address = this.functions[`${this.c}_new`](this.invoke.ptr, id, freeUserData.ptr);
    this.held.set(value, address);
    try {
      return call(address);
    } finally {
      // If the engine kept the object it has a reference of its own; if not, this frees it, and `held` forgets it.
      this.functions[`${this.c}_release`](address);
    }
  }

  /** As on the web, an object's method is looked up when it is called, not when the object is added. */
  caller(value) {
    if (typeof value === 'function') return function call(...args) { return value.apply(args[0]?.currentTarget ?? undefined, args); };
    return (...args) => {
      if (typeof value[this.method] !== 'function') throw new TypeError(`the ${this.name} has no ${this.method} method`);
      return value[this.method](...args);
    };
  }

  tell = (id, values) => report(() => callbacks.get(id)?.callback(...this.convert(...values)));

  /** A filter: the engine waits for its answer. After one threw, the traversal ends, and `check` throws the error. */
  ask = (id, values) => {
    const FILTER_REJECT = 2;
    if (thrown) return FILTER_REJECT;
    try {
      return callbacks.get(id).callback(...this.convert(...values)) & 0xffff;
    } catch (error) {
      thrown = { error };
      return FILTER_REJECT;
    }
  };
}

// ---------------------------------------------------------------------------------------------------------------------
// Later calls
// ---------------------------------------------------------------------------------------------------------------------

/**
 * Calls waiting for their turn (see `runAsync`).
 * @type {Array<{call: () => any, resolve: (value: any) => void, reject: (reason: any) => void}>}
 */
let waitingCalls = [];

/** Runs the calls that were waiting when this turn of the event loop began, in the order they were made. */
function runWaitingCalls() {
  const turn = waitingCalls;
  waitingCalls = [];
  for (const { call, resolve, reject } of turn) {
    try {
      resolve(call());
    } catch (error) {
      reject(error);
    }
  }
}

/**
 * Runs `call` in a later turn of the event loop and returns a promise for its result (a rejection carries what it
 * threw), so that promises, timers and I/O that are waiting get their turn before it. Every operation has an `...Async`
 * variant that is this around the call, and `runAsync(() => { ...many calls... })` runs several in one turn.
 *
 * Calls started this way run one at a time, in the order they were started, and the calls that were waiting for a turn
 * run together in it. The call itself still occupies the JavaScript thread while the engine works: it is handed to the
 * engine's thread and waited for, a few microseconds, so what the promise buys today is the event loop's turn-taking and
 * the ordering, not parallel work (docs/STUBS.md, "Threads and concurrency").
 */
function runAsync(call) {
  if (typeof call !== 'function') throw new TypeError('call must be a function');
  load();
  return new Promise((resolve, reject) => {
    if (waitingCalls.length === 0) setImmediate(runWaitingCalls);
    waitingCalls.push({ call, resolve, reject });
  });
}

// ---------------------------------------------------------------------------------------------------------------------
// The window and events
// ---------------------------------------------------------------------------------------------------------------------

let newestWindow = null;

/** Remembers the window made last, for events that are not in any document. */
function noteWindow(window) {
  newestWindow = new WeakRef(window);
}

/**
 * The document whose time origin `event.timeStamp` is measured from. In a page that is the page's own; here it is the
 * document of the event's target, or, for an event that was not dispatched, the document of the window made last.
 */
function documentOfEvent(event) {
  const { target } = event;
  const document = target?.ownerDocument ?? (target && 'createElement' in target ? target : null) ?? newestWindow?.deref()?.document;
  if (!document) throw errorFor(11, 'InvalidStateError', 'the event has no document to measure its time from');
  return document[kReference].address;
}

module.exports = {
  ABI_VERSION,
  Callback,
  CallbackInterface,
  Dictionary,
  Enumeration,
  Handle,
  Reference,
  Union,
  adopt,
  borrow,
  borrowAll,
  check,
  construct,
  dateOf,
  define,
  documentOfEvent,
  drainReleaseQueue,
  handle,
  handles,
  illegalConstructor,
  library: (signatures) => library.functions(signatures, load),
  load,
  millisecondsOf,
  need,
  noteWindow,
  nullableList,
  nullableStr,
  get freeUserData() { return freeUserData; },
  numbers,
  optionalBool,
  optionalF64,
  optionalHandle,
  optionalStr,
  optionalU32,
  get out() { return result; },
  register,
  report,
  runAsync,
  self,
  setCallbackErrorHandler,
  store,
  str,
  strOrEmpty,
  strings,
  takeHandles,
  takeNullableList,
  trampoline,
  takeStrings: library.takeTexts,
  text,
  wrap,
};
