// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
'use strict';

/**
 * Margen's whole web API in Bun, for running web-platform-tests pages: the classes (`Node`, `Element`, `Document`,
 * `Event`, `CSSStyleSheet` and the other interfaces libmargen compiles) built at load time from `api.json`, each
 * member calling the real engine through `bun:ffi` and the thunks of `thunks.c` (both written by gen.py).
 *
 * Why not the `margen` npm package: its Bun backend binds the sample of the API its conformance suite uses (about 20
 * members, docs/STUBS.md "Bindings on the real engine"), and a test page needs all of it. This layer follows the same
 * rules (docs/BINDINGS.md): one wrapper per engine object, so `===` is identity; strings converted at the boundary;
 * failing calls throw a `DOMException` of the right name, or a `TypeError` or `RangeError`. It is a test tool and is
 * never shipped.
 *
 * Every call into the C interface can be recorded (`setTracer`): the function, its arguments as the C function
 * received them (after JavaScript's conversions), the result and the status. The binding replayers in bindings/*\/
 * tests/replay replay these traces through each language's own API.
 */

const ffi = require('bun:ffi');
const fs = require('fs');
// Keyframes in the shapes a script writes them are lists of dictionaries in the C interface. The package's own conversion.
const { keyframeOf, keyframesOf } = require('../../../bindings/js/lib/bun/keyframes.js');

const HANDLE = Symbol('margen.handle');
const CINTERFACE = Symbol('margen.interface');
const NO_INIT = Symbol('margen.wrap');
const UINT64_MAX = 2 ** 64 - 1;

const STATUS_TYPE_ERROR = 200;
const STATUS_RANGE_ERROR = 201;

const encoder = new TextEncoder();
// ignoreBOM: a string the engine returns keeps a leading U+FEFF, which a TextDecoder would otherwise strip as a byte-order mark.
const decoder = new TextDecoder('utf-8', { ignoreBOM: true });
const EMPTY = new Uint8Array(8);

/** Writes and reads 64-bit words of a buffer without BigInt for the values that fit a double exactly. */
class Words {
  constructor(count) {
    this.bytes = new Uint8Array(count * 8);
    this.view = new DataView(this.bytes.buffer);
  }
  setInt(i, n) {
    if (n < 0) {
      this.view.setBigInt64(i * 8, BigInt(Math.trunc(n)), true);
      return;
    }
    this.view.setUint32(i * 8, n >>> 0, true);
    this.view.setUint32(i * 8 + 4, Math.floor(n / 4294967296) >>> 0, true);
  }
  setF64(i, d) { this.view.setFloat64(i * 8, d, true); }
  getU(i) { return this.view.getUint32(i * 8 + 4, true) * 4294967296 + this.view.getUint32(i * 8, true); }
  getI(i) { return Number(this.view.getBigInt64(i * 8, true)); }
  getF64(i) { return this.view.getFloat64(i * 8, true); }
  isMax(i) { return this.view.getUint32(i * 8, true) === 0xffffffff && this.view.getUint32(i * 8 + 4, true) === 0xffffffff; }
}

/**
 * Loads libmargen and the thunks and returns the API: `{ classes, globals, createWindow, setTracer, ... }`.
 * `thunksPath` is the compiled thunks.c (linked to libmargen), `apiPath` the api.json gen.py wrote.
 */
function load(thunksPath, apiPath) {
  const api = JSON.parse(fs.readFileSync(apiPath, 'utf8'));
  const symbolSpec = {
    mwt_start: { args: [], returns: 'u64_fast' },
    mwt_pool_take: { args: ['ptr'], returns: 'void' },
    mwt_aux_take: { args: ['ptr'], returns: 'void' },
    mwt_read_words: { args: ['u64', 'u64', 'ptr'], returns: 'void' },
    mwt_last_error: { args: ['ptr'], returns: 'void' },
    mwt_window_new: { args: ['ptr', 'ptr'], returns: 'i32' },
    mwt_window_release: { args: ['u64'], returns: 'void' },
    mwt_window_poll_loaded: { args: ['u64', 'ptr'], returns: 'i32' },
    mwt_load_answer: { args: ['ptr'], returns: 'void' },
    mwt_window_get_computed_style: { args: ['ptr', 'ptr'], returns: 'i32' },
    mwt_window_match_media: { args: ['ptr', 'ptr'], returns: 'i32' },
    mwt_window_advance: { args: ['ptr', 'ptr'], returns: 'i32' },
    mwt_window_run_tasks: { args: ['ptr', 'ptr'], returns: 'i32' },
    mwt_window_inner_width: { args: ['u64'], returns: 'u64_fast' },
    mwt_window_inner_height: { args: ['u64'], returns: 'u64_fast' },
    mwt_window_device_pixel_ratio: { args: ['u64'], returns: 'f64' },
  };
  for (const name of Object.keys(api.functions)) symbolSpec['mwt_' + name.slice('margen_'.length)] = { args: ['ptr', 'ptr'], returns: 'i32' };
  const lib = ffi.dlopen(thunksPath, symbolSpec);
  const S = lib.symbols;
  if (!Number(S.mwt_start())) throw new Error('another thread already has the engine');

  // The words of a call's arguments. Converting an argument can make another call (a getter or `toString` of the page, the
  // check of an easing), which must not write over the words of the call that is waiting: each depth has its own.
  const argumentWords = [];
  let callDepth = 0;
  const OUT = new Words(16);
  let tracer = null;          // function(step) or null
  let callWatcher = null;     // called before each web API call, until it returns true (see watchCalls)
  // Trace order: every step gets the number of its start, `id` (for a call into C, the moment of the call, after its
  // arguments are converted). A step taken inside a callback names that callback
  // step (`in`); a callback names the engine call it was called from (`during`). Steps are written when they end, so a
  // replayer sorts them by id and rebuilds the nesting from `in` and `during`.
  let seq = 0;
  let activeCall = null;      // id of the engine call in progress
  let activeCallback = null;  // id of the callback in progress
  let pendingException = null; // an exception thrown by a callback that the engine called (NodeFilter)

  // -------------------------------------------------------------------------------------------------------------------
  // Identity: one wrapper per engine object, kept for the life of the page (every wrapper owns one reference)
  // -------------------------------------------------------------------------------------------------------------------

  const ifaces = new Map();       // C name -> interface record
  const children = new Map();     // C name -> [child C names]
  const classes = new Map();      // C name -> class
  const wrappers = new Map();     // pointer -> wrapper
  const traceIds = new Map();     // pointer -> trace object id
  let nextTraceId = 1;
  for (const iface of api.interfaces) {
    ifaces.set(iface.c, iface);
    if (iface.parent) {
      if (!children.has(iface.parent)) children.set(iface.parent, []);
      children.get(iface.parent).push(iface.c);
    }
  }
  const rootOf = (c) => { let i = ifaces.get(c); while (i && i.parent) i = ifaces.get(i.parent); return i ? i.c : c; };

  /** Runs `make(IN)` with words for the arguments that no call made meanwhile touches. */
  function withArgumentWords(make) {
    const words = argumentWords[callDepth] ||= new Words(512);
    callDepth++;
    try { return make(words); } finally { callDepth--; }
  }

  function rawCall(name, words) {
    const status = S['mwt_' + name.slice('margen_'.length)](words.bytes, OUT.bytes);
    return status;
  }

  /** The most derived interface of an object whose handle is of interface `c`, found with the checked downcasts. */
  function mostDerived(pointer, c) {
    const w = new Words(1);
    for (;;) {
      let found = null;
      for (const child of children.get(c) || []) {
        const cast = ifaces.get(child).downcast;
        if (!cast) continue;
        w.setInt(0, pointer);
        rawCall(cast, w);
        if (OUT.getU(0) !== 0) { found = child; break; }
      }
      if (!found) return c;
      c = found;
    }
  }

  function release(pointer, c) {
    const w = new Words(1);
    w.setInt(0, pointer);
    rawCall(rootOf(c) + '_release', w);
  }

  /** The wrapper of a handle the engine returned (a new reference), made on first sight. */
  function wrap(pointer, c) {
    if (!pointer) return null;
    const existing = wrappers.get(pointer);
    if (existing) {
      release(pointer, c);
      return existing;
    }
    const derived = mostDerived(pointer, c);
    const cls = classes.get(derived) || classes.get(c);
    let object = Object.create(cls.prototype);
    object[HANDLE] = pointer;
    object[CINTERFACE] = derived;
    object = decorate(object, derived);
    wrappers.set(pointer, object);
    return object;
  }

  function traceId(pointer) {
    if (!pointer) return null;
    let id = traceIds.get(pointer);
    if (!id) { id = nextTraceId++; traceIds.set(pointer, id); }
    return id;
  }

  /** Releases every wrapper's reference: the end of a page. */
  function releaseAll() {
    for (const [pointer, object] of wrappers) release(pointer, object[CINTERFACE]);
    wrappers.clear();
  }

  // -------------------------------------------------------------------------------------------------------------------
  // Conversions from JavaScript values to the words a thunk reads (WebIDL's conversions, as a browser does them)
  // -------------------------------------------------------------------------------------------------------------------

  const NUMBER_KINDS = new Set(['bool', 'i8', 'u8', 'i16', 'u16', 'i32', 'u32', 'i64', 'u64', 'f32', 'f64']);
  const TYPED = { bool: Uint8Array, i8: Int8Array, u8: Uint8Array, i16: Int16Array, u16: Uint16Array, i32: Int32Array,
    u32: Uint32Array, i64: BigInt64Array, u64: BigUint64Array, f32: Float32Array, f64: Float64Array };

  function noteCoercion(value, to) {
    if (!tracer) return;
    const from = value === null ? 'null' : Array.isArray(value) ? 'array' : typeof value;
    tracer({ t: 'js-only', id: ++seq, in: activeCallback, op: 'coerce', from, to });
  }
  function jsStep(op) { if (tracer) tracer({ t: 'js-only', id: ++seq, in: activeCallback, op }); }

  function toDOMString(value) {
    if (typeof value === 'string') return value;
    noteCoercion(value, 'string');
    return `${value}`;   // throws a TypeError for a Symbol, as WebIDL's ToString does
  }

  function toNumber(kind, value) {
    if (kind === 'bool') {
      if (typeof value !== 'boolean') noteCoercion(value, 'boolean');
      return value ? 1 : 0;
    }
    if (typeof value !== 'number') noteCoercion(value, 'number');
    const n = Number(typeof value === 'symbol' ? (() => { throw new TypeError('Cannot convert a Symbol value to a number'); })() : value);
    switch (kind) {
      case 'f64': case 'f32': return n;
      case 'u32': return Number.isFinite(n) ? (Math.trunc(n) >>> 0) : 0;
      case 'i32': return Number.isFinite(n) ? (Math.trunc(n) | 0) : 0;
      case 'u16': return Number.isFinite(n) ? (Math.trunc(n) & 0xffff) : 0;
      case 'i16': return Number.isFinite(n) ? ((Math.trunc(n) << 16) >> 16) : 0;
      case 'u8': return Number.isFinite(n) ? (Math.trunc(n) & 0xff) : 0;
      case 'i8': return Number.isFinite(n) ? ((Math.trunc(n) << 24) >> 24) : 0;
      default: return Number.isFinite(n) ? Math.trunc(n) : 0;
    }
  }

  /** A number as JSON keeps it: NaN and the infinities as strings, -0 as the string "-0". */
  function traceNumber(n) {
    if (Number.isNaN(n)) return 'NaN';
    if (n === Infinity) return 'Infinity';
    if (n === -Infinity) return '-Infinity';
    if (n === 0 && 1 / n < 0) return '-0';
    return n;
  }

  function writeNumber(words, i, kind, n) {
    if (kind === 'f64' || kind === 'f32') words.setF64(i, n); else words.setInt(i, n);
  }

  function isWrapper(v) { return v !== null && typeof v === 'object' && v[HANDLE] !== undefined; }
  function isA(v, c) {
    // An object whose prototype is a wrapper is none itself.
    if (!isWrapper(v) || (wrappers.get(v[HANDLE]) !== v && !Object.hasOwn(v, HANDLE))) return false;
    for (let i = ifaces.get(v[CINTERFACE]); i; i = ifaces.get(i.parent)) if (i.c === c) return true;
    return false;
  }

  /** Callback interfaces: a JavaScript function or object becomes one listener or filter handle, kept per object. */
  const callbackHandles = { margen_event_listener: new WeakMap(), margen_node_filter: new WeakMap() };
  const callbackTargets = new Map();   // user data id -> JavaScript function or object
  let nextCallbackId = 1;

  function callbackHandle(c, value) {
    const cache = callbackHandles[c];
    let pointer = cache.get(value);
    if (pointer) return pointer;
    const id = nextCallbackId++;
    callbackTargets.set(id, value);
    const w = new Words(3);
    w.setInt(0, c === 'margen_event_listener' ? listenerTrampoline.ptr : filterTrampoline.ptr);
    w.setInt(1, id);
    w.setInt(2, 0);
    rawCall(c + '_new', w);
    pointer = OUT.getU(0);
    cache.set(value, pointer);
    if (tracer) tracer({ t: 'engine', id: ++seq, in: activeCallback, fn: c + '_new', args: [{ callback: id }], result: { h: traceId(pointer) }, status: 0 });
    return pointer;
  }

  /**
   * Writes `value` as `kind` at word `i` of `words`; returns the value as the trace records it (what the C function
   * receives). `keep` holds the buffers the call points into until it returns.
   */
  function put(words, i, kind, value, idl, keep) {
    const colon = kind.indexOf(':');
    const k = colon < 0 ? kind : kind.slice(0, colon);
    const arg = colon < 0 ? '' : kind.slice(colon + 1);
    const nullable = idl && (idl.nullable || idl.optional);
    if (NUMBER_KINDS.has(k)) {
      if (value === undefined && idl && idl.default != null) value = parseDefault(idl.default);
      const n = toNumber(k, value);
      writeNumber(words, i, k, n);
      return k === 'bool' ? !!n : traceNumber(n);
    }
    switch (k) {
      case 'handle': {
        if (value === null || value === undefined) {
          if (!nullable) throw new TypeError(`${idl ? idl.name : 'argument'} is not an object of type ${ifaces.get(arg) ? ifaces.get(arg).idl : arg}`);
          words.setInt(i, 0);
          return null;
        }
        if (callbackHandles[arg] && !isWrapper(value)) {
          if (typeof value !== 'function' && typeof value !== 'object') throw new TypeError('the listener must be an object or a function');
          const pointer = callbackHandle(arg, value);
          words.setInt(i, pointer);
          return { h: traceId(pointer) };
        }
        if (!isA(value, arg)) throw new TypeError(`${idl ? idl.name : 'argument'} is not an object of type ${ifaces.get(arg) ? ifaces.get(arg).idl : arg}`);
        words.setInt(i, value[HANDLE]);
        return { h: traceId(value[HANDLE]) };
      }
      case 'str': {
        if ((value === null || value === undefined) && idl && (idl.nullable || (value === undefined && idl.optional))) {
          words.setInt(i, 0); words.setInt(i + 1, 0);
          return null;
        }
        // What the C function receives, and so what the trace has: UTF-8, where a lone surrogate has become U+FFFD. The
        // replacement is made here, not by the encoder: Bun 1.1.38's TextEncoder drops one at the end of the text.
        const given = value === null && idl && idl.null_is_empty ? '' : toDOMString(value);
        const text = given.isWellFormed() ? given : given.toWellFormed();
        const bytes = text.length === 0 ? EMPTY : encoder.encode(text);
        keep.push(bytes);
        words.setInt(i, ffi.ptr(bytes));
        words.setInt(i + 1, text.length === 0 ? 0 : bytes.length);
        return text;
      }
      case 'enum': {
        const values = api.enums[arg];
        const text = toDOMString(value);
        const index = values.indexOf(text);
        if (index < 0) throw new TypeError(`The provided value '${text}' is not a valid enum value of type ${arg}.`);
        words.setInt(i, index);
        return text;
      }
      case 'opt': case 'opt-enum': {
        if (value === null || value === undefined) { words.setInt(i, 0); words.setInt(i + 1, 0); return null; }
        words.setInt(i, 1);
        if (k === 'opt-enum') return put(words, i + 1, 'enum:' + arg, value, null, keep);
        const n = toNumber(arg, value);
        writeNumber(words, i + 1, arg, n);
        return arg === 'bool' ? !!n : traceNumber(n);
      }
      case 'slice': return putSlice(words, i, arg, arg === 'dict:margen_keyframe' ? keyframesOf(value, checkEasing) : value, idl, keep);
      case 'union': return putUnion(words, i, arg, value, keep);
      case 'union-ptr': {
        if (value === null || value === undefined) { words.setInt(i, 0); return null; }
        words.setInt(i, 1);
        return putUnion(words, i + 1, arg, value, keep);
      }
      case 'dict': return putDict(words, i, arg, value, keep);
      case 'callback': {
        if (typeof value !== 'function') throw new TypeError('the callback must be a function');
        const id = nextCallbackId++;
        callbackTargets.set(id, value);
        words.setInt(i, mutationTrampoline.ptr);
        words.setInt(i + 1, id);
        return { callback: id };
      }
      default:
        throw new TypeError(`unsupported argument kind ${kind}`);
    }
  }

  function parseDefault(text) {
    if (text === 'true') return true;
    if (text === 'false') return false;
    if (/^-?[\d.]+$/.test(text)) return Number(text);
    if (text === 'null') return null;
    return undefined;
  }

  /** Throws the engine's TypeError for a text that is no easing: an effect without a target or keyframes is made with it. */
  function checkEasing(easing) {
    const KeyframeEffect = classes.get('margen_keyframe_effect');
    new KeyframeEffect(null, null, { easing });
  }

  function sequenceOf(value, idl) {
    if (value === null || value === undefined || typeof value === 'string' || typeof value[Symbol.iterator] !== 'function') {
      throw new TypeError(`${idl ? idl.name : 'argument'} is not iterable`);
    }
    return Array.from(value);
  }

  function putSlice(words, i, elem, value, idl, keep) {
    if ((value === null || value === undefined) && idl && (idl.nullable || idl.optional)) {
      words.setInt(i, 0); words.setInt(i + 1, 0);
      return null;
    }
    const items = Array.isArray(value) && idl && idl.variadic ? value : sequenceOf(value, idl);
    const colon = elem.indexOf(':');
    const ek = colon < 0 ? elem : elem.slice(0, colon);
    const traced = [];
    if (NUMBER_KINDS.has(ek)) {
      const T = TYPED[ek];
      const arr = new T(Math.max(1, items.length));
      items.forEach((v, j) => { const n = toNumber(ek, v); arr[j] = T === BigInt64Array || T === BigUint64Array ? BigInt(n) : n; traced.push(ek === 'bool' ? !!n : traceNumber(n)); });
      keep.push(arr);
      words.setInt(i, ffi.ptr(arr));
    } else {
      const per = ek === 'str' ? 2 : ek === 'union' ? api.union_words : 1;
      const block = new Words(Math.max(1, items.length * per));
      items.forEach((v, j) => traced.push(put(block, j * per, elem, v, null, keep)));
      keep.push(block.bytes);
      words.setInt(i, ffi.ptr(block.bytes));
    }
    words.setInt(i + 1, items.length);
    return traced;
  }

  /** Picks the member of a union a JavaScript value converts to, as WebIDL's union conversion does. */
  function pickMember(members, value) {
    const kinds = members.map((m) => m.kind);
    const index = (pred) => kinds.findIndex(pred);
    if (isWrapper(value)) {
      const j = index((k) => k.startsWith('handle:') && isA(value, k.slice(7)));
      if (j >= 0) return j;
    }
    if (value === null || value === undefined) {
      const j = index((k) => k.startsWith('dict:'));
      if (j >= 0) return j;
    }
    if (value !== null && (typeof value === 'object' || typeof value === 'function') && !isWrapper(value)) {
      if (typeof value[Symbol.iterator] === 'function') {
        const j = index((k) => k.startsWith('slice:'));
        if (j >= 0) return j;
      }
      const j = index((k) => k.startsWith('dict:'));
      if (j >= 0) return j;
    }
    if (typeof value === 'boolean') { const j = index((k) => k === 'bool'); if (j >= 0) return j; }
    if (typeof value === 'number') { const j = index((k) => NUMBER_KINDS.has(k) && k !== 'bool'); if (j >= 0) return j; }
    let j = index((k) => k === 'str');
    if (j >= 0) return j;
    j = index((k) => NUMBER_KINDS.has(k) && k !== 'bool');
    if (j >= 0) return j;
    j = index((k) => k === 'bool');
    if (j >= 0) return j;
    throw new TypeError('The value is not of any type the argument accepts');
  }

  function putUnion(words, i, name, value, keep) {
    const members = api.unions[name];
    const j = pickMember(members, value);
    words.setInt(i, j);
    const m = members[j];
    const traced = m.kind.startsWith('dict:')
      ? putDict(words, i + 1, m.kind.slice(5), value, keep)
      : put(words, i + 1, m.kind, value, { nullable: false, optional: false, name: m.name }, keep);
    return { member: m.name, value: traced };
  }

  /** The dictionary members of type `DOMString?`; the C headers do not tell them from a `DOMString`. */
  const NULLABLE_TEXT = new Set(['margen_shadow_root_init.reference_target']);
  const isNullableText = (name, f) => f.nullable || NULLABLE_TEXT.has(`${name}.${f.name}`);

  function putDict(words, i, name, value, keep) {
    if (value === null || value === undefined) { words.setInt(i, 0); return null; }
    if (typeof value !== 'object' && typeof value !== 'function') throw new TypeError(`${name} must be an object`);
    const fields = api.dicts[name];
    const stride = api.dict_stride;
    const block = new Words(Math.max(1, fields.length * stride));
    const traced = {};
    fields.forEach((f, j) => {
      const v = value[f.js];
      if (v === undefined) {
        if (f.required) throw new TypeError(`${name}: the member ${f.js} is required`);
        return;
      }
      if (v === null && f.kind.startsWith('handle:') && !f.nullable) throw new TypeError(`${name}.${f.js} is not an object of the right type`);
      block.setInt(j * stride, 1);
      if (f.kind.startsWith('dict:')) traced[f.js] = putDict(block, j * stride + 1, f.kind.slice(5), v, keep);
      else if (v === null && f.kind.startsWith('union-ptr:') && !f.nullable) {
        // The null pointer is a member that is absent. The null of a script is "null" to a union with a DOMString.
        block.setInt(j * stride + 1, 1);
        traced[f.js] = putUnion(block, j * stride + 2, f.kind.slice(10), 'null', keep);
      } else {
        // null is a value of its own only for a member that may be null; as a DOMString it is "null".
        const nullable = f.kind !== 'str' || isNullableText(name, f);
        traced[f.js] = put(block, j * stride + 1, f.kind, v, { nullable, optional: true, name: f.js }, keep);
      }
    });
    keep.push(block.bytes);
    words.setInt(i, ffi.ptr(block.bytes));
    return traced;
  }

  // -------------------------------------------------------------------------------------------------------------------
  // Results: the words and pools a thunk wrote, turned into JavaScript values
  // -------------------------------------------------------------------------------------------------------------------

  class Pools {
    constructor() {
      const poolLen = OUT.getU(14), auxLen = OUT.getU(15);
      this.bytes = poolLen ? new Uint8Array(poolLen) : null;
      if (poolLen) S.mwt_pool_take(this.bytes);
      this.aux = auxLen ? new Words(auxLen) : null;
      if (auxLen) S.mwt_aux_take(this.aux.bytes);
      this.at = 0;
      this.auxAt = 0;
    }
    string(len, isNull) {
      if (isNull) return null;
      const s = len ? decoder.decode(this.bytes.subarray(this.at, this.at + len)) : '';
      this.at += len;
      return s;
    }
    auxWord() { return this.aux.getU(this.auxAt++); }
    auxInt() { return this.aux.getI(this.auxAt++); }
    auxNumber() { return this.aux.getF64(this.auxAt++); }
    auxIsMax() { return this.aux.isMax(this.auxAt); }
  }

  /** Reads a value of `kind` from the pool of words (gen.py, aux_lines); returns [JavaScript value, traced value]. */
  function takeAux(kind, pools) {
    const colon = kind.indexOf(':');
    const k = colon < 0 ? kind : kind.slice(0, colon);
    const arg = colon < 0 ? '' : kind.slice(colon + 1);
    switch (k) {
      case 'handle': {
        const p = pools.auxWord();
        const id = traceId(p);
        return [wrap(p, arg), id === null ? null : { h: id }];
      }
      case 'string': {
        const isNull = pools.auxIsMax();
        const length = pools.auxWord();
        const s = pools.string(isNull ? 0 : length, isNull);
        return [s, s];
      }
      case 'f32': case 'f64': { const d = pools.auxNumber(); return [d, traceNumber(d)]; }
      case 'bool': { const b = pools.auxWord() !== 0; return [b, b]; }
      case 'enum': { const v = api.enums[arg][pools.auxInt()]; return [v, v]; }
      case 'opt': case 'opt-enum': {
        const has = pools.auxWord() !== 0;
        const value = takeAux(k === 'opt' ? arg : `enum:${arg}`, pools);
        return has ? value : [null, null];
      }
      case 'array': {
        const items = Array.from({ length: pools.auxWord() }, () => takeAux(arg, pools));
        return [items.map(([v]) => v), items.map(([, t]) => t)];
      }
      case 'record': {
        const value = {}, traced = {};
        for (const f of api.records[arg]) [value[f.js], traced[f.js]] = takeAux(f.kind, pools);
        if (arg in api.null_marks && value[api.null_marks[arg]] === null) return [null, null];
        return [arg === 'margen_computed_keyframe_result' ? keyframeOf(value) : value, traced];
      }
      case 'union-result': {
        const tag = pools.auxInt();
        if (tag < 0) return [null, null];
        const member = api.unions[arg][tag];
        const [value, traced] = takeAux(member.kind, pools);
        return [value, { member: member.name, value: traced }];
      }
      default:
        if (k.startsWith('u')) { const n = pools.auxWord(); return [n, n]; }
        if (NUMBER_KINDS.has(k)) { const n = pools.auxInt(); return [n, n]; }
        throw new TypeError(`unsupported result kind ${kind}`);
    }
  }

  /**
   * Reads the result of `kind` (without its `out-` prefix); returns [JavaScript value, traced value]. `nullableList`: a list
   * without an address is null, not empty.
   */
  function take(kind, pools, nullableList) {
    const colon = kind.indexOf(':');
    const k = colon < 0 ? kind : kind.slice(0, colon);
    const arg = colon < 0 ? '' : kind.slice(colon + 1);
    if (k === 'handle') {
      const p = OUT.getU(0);
      const id = traceId(p);
      return [wrap(p, arg), id === null ? null : { h: id }];
    }
    if (k === 'string') {
      const s = pools.string(OUT.isMax(0) ? 0 : OUT.getU(0), OUT.isMax(0));
      return [s, s];
    }
    if (k === 'f64' || k === 'f32') { const d = OUT.getF64(0); return [d, traceNumber(d)]; }
    if (k === 'bool') return [OUT.getU(0) !== 0, OUT.getU(0) !== 0];
    if (k === 'u64' || k === 'u32' || k === 'u16' || k === 'u8') return [OUT.getU(0), OUT.getU(0)];
    if (NUMBER_KINDS.has(k)) return [OUT.getI(0), OUT.getI(0)];
    if (k === 'enum') { const v = api.enums[arg][OUT.getI(0)]; return [v, v]; }
    if (k === 'opt' || k === 'opt-enum') {
      if (!OUT.getU(0)) return [null, null];
      const v = k === 'opt-enum' ? api.enums[arg][OUT.getI(1)] : (arg === 'f64' ? OUT.getF64(1) : OUT.getI(1));
      return [v, arg === 'f64' ? traceNumber(v) : v];
    }
    if (k === 'array') {
      if (nullableList && !OUT.getU(1)) return [null, null];
      const items = Array.from({ length: OUT.getU(0) }, () => takeAux(arg, pools));
      return [items.map(([v]) => v), items.map(([, t]) => t)];
    }
    if (k === 'record') return takeAux(kind, pools);
    if (k === 'union-result') {
      const tag = OUT.getI(0);
      if (tag < 0) return [null, null];
      const m = api.unions[arg][tag];
      let v;
      if (m.kind.startsWith('handle:')) {
        const p = OUT.getU(1);
        const id = traceId(p);
        return [wrap(p, m.kind.slice(7)), { member: m.name, value: { h: id } }];
      }
      if (m.kind === 'string') v = pools.string(OUT.isMax(1) ? 0 : OUT.getU(1), OUT.isMax(1));
      else if (m.kind === 'f64') v = traceNumber(OUT.getF64(1));
      else if (m.kind === 'bool') v = OUT.getU(1) !== 0;
      else v = OUT.getI(1);
      return [v, { member: m.name, value: v }];
    }
    throw new TypeError(`unsupported result kind ${kind}`);
  }

  function lastError() {
    S.mwt_last_error(OUT.bytes);
    const pools = new Pools();
    const name = pools.string(OUT.isMax(0) ? 0 : OUT.getU(0), OUT.isMax(0)) || 'Error';
    const message = pools.string(OUT.isMax(1) ? 0 : OUT.getU(1), OUT.isMax(1)) || '';
    return { name, message, code: OUT.getI(2) };
  }

  function exceptionFor(error) {
    if (error.code === STATUS_TYPE_ERROR || error.name === 'TypeError') return new TypeError(error.message);
    if (error.code === STATUS_RANGE_ERROR || error.name === 'RangeError') return new RangeError(error.message);
    return new DOMException(error.message, error.name);
  }

  /**
   * Calls a web API function: `self` is the wrapper the member is called on (or null), `args` the JavaScript
   * arguments in WebIDL order. Converts, calls, records the step, and returns the result or throws.
   */
  function call(name, self, args, document) {
    if (callWatcher && callWatcher()) callWatcher = null;
    const fn = api.functions[name];
    // The step is numbered when its arguments are converted, just before the C call: what the conversions did (a
    // listener made from a function, a JavaScript coercion) comes first in the trace, as it happened first.
    const step = tracer ? { t: 'engine', id: 0, in: activeCallback, fn: name } : null;
    const outer = activeCall;
    try {
      return withArgumentWords((IN) => callTraced(IN, fn, name, self, args, document, step));
    } finally {
      activeCall = outer;
    }
  }

  function callTraced(IN, fn, name, self, args, document, step) {
    const keep = [];
    let w = 0;
    const traced = [];
    const isMember = fn.kind === 'getter' || fn.kind === 'setter' || fn.kind === 'operation';
    if (isMember && !isA(self, fn.self)) throw new TypeError(`Illegal invocation: ${fn.iface}.${fn.member} called on the wrong object`);
    if (isMember) document = currentDocument;
    if (fn.document_first) IN.setInt(w++, document ? document[HANDLE] : 0);
    if (isMember) IN.setInt(w++, self[HANDLE]);
    const inputs = fn.inputs;
    for (let j = 0; j < inputs.length; j++) {
      const input = inputs[j];
      let value = args[j];
      if (input.idl.variadic) value = args.slice(j);
      else if (value === undefined && !input.idl.optional && j >= args.length && fn.kind !== 'setter') {
        const required = requiredCount(fn);
        throw new TypeError(`${fn.iface}.${fn.member}: ${required} argument${required > 1 ? 's' : ''} required, but only ${args.length} present.`);
      }
      // An attribute whose type is an enumeration ignores a value that is not one of them.
      if (fn.kind === 'setter' && input.kind.startsWith('enum:') && !api.enums[input.kind.slice(5)].includes(toDOMString(value))) return undefined;
      traced.push(put(IN, w, input.kind, value, input.idl, keep));
      w += wordsOf(input.kind);
    }
    const mayQueue = (observed.length || hearsSlots) && (fn.kind === 'operation' || fn.kind === 'setter') && mayQueueRecords(self, args);
    if (step) { step.id = ++seq; activeCall = step.id; }
    const status = rawCall(name, IN);
    keep.length = 0;
    const record = (extra) => {
      if (!step) return;
      step.self = self ? { h: traceId(self[HANDLE]) } : null;
      if (fn.document_first) step.document = document ? { h: traceId(document[HANDLE]) } : null;
      step.args = traced;
      tracer(Object.assign(step, extra));
    };
    if (pendingException) {
      const e = pendingException;
      pendingException = null;
      record({ status, result: null, note: 'a callback threw' });
      throw e;
    }
    if (status !== 0) {
      const error = lastError();
      record({ status, error: error.name });
      throw exceptionFor(error);
    }
    let value, tracedResult = null;
    if (fn.result) {
      const pools = new Pools();
      [value, tracedResult] = take(fn.result.startsWith('out-') ? fn.result.slice(4) : fn.result, pools, fn.nullable_list);
    }
    record({ result: tracedResult, status: 0 });
    if (name === 'margen_mutation_observer_observe') observed.push(args[0]);
    else if (fn.member === 'addEventListener' && traced[0] === 'slotchange') hearsSlots = true;
    if (mayQueue) queueRunTasks();
    return value;
  }

  function wordsOf(kind) {
    const k = kind.split(':')[0];
    if (k === 'str' || k === 'slice' || k === 'opt' || k === 'opt-enum' || k === 'callback') return 2;
    if (k === 'union') return api.union_words;
    if (k === 'union-ptr') return 1 + api.union_words;
    return 1;
  }

  // -------------------------------------------------------------------------------------------------------------------
  // Callbacks from the engine into JavaScript
  // -------------------------------------------------------------------------------------------------------------------

  let callbackDepth = 0;               // how many callbacks of the engine are running
  let reportException = (e) => { throw e; };
  let aroundListener = (event, currentTarget, run) => run();   // events.js keeps `window.event` here

  function retained(pointer, c) {
    // The engine lends the object for the call; the wrapper keeps its own reference.
    const w = new Words(1);
    w.setInt(0, pointer);
    rawCall(rootOf(c) + '_retain', w);
    return wrap(pointer, c);
  }

  /** Starts a callback step; its steps are those taken until leaveCallback. Returns the step, or null untraced. */
  function enterCallback(kind, callback, args) {
    callbackDepth++;
    if (!tracer) return null;
    const step = { t: 'callback', id: ++seq, in: activeCallback, during: activeCall, kind, callback, args };
    step.outer = activeCallback;
    activeCallback = step.id;
    return step;
  }
  function leaveCallback(step) {
    callbackDepth--;
    if (!step) return;
    activeCallback = step.outer;
    delete step.outer;
    tracer(step);
  }

  const listenerTrampoline = new ffi.JSCallback((userData, eventPointer) => {
    const target = callbackTargets.get(Number(userData));
    const event = retained(Number(eventPointer), 'margen_event');
    const cb = enterCallback('event-listener', Number(userData), [{ h: traceId(Number(eventPointer)) }]);
    try {
      const currentTarget = event.currentTarget;
      aroundListener(event, currentTarget, () => {
        if (typeof target === 'function') return target.call(currentTarget, event);
        const handle = target.handleEvent;
        if (typeof handle !== 'function') throw new TypeError('handleEvent is not a function');
        return handle.call(target, event);
      });
    } catch (e) {
      reportException(e);
    } finally {
      leaveCallback(cb);
    }
  }, { args: ['u64_fast', 'u64_fast'], returns: 'void' });

  const filterTrampoline = new ffi.JSCallback((userData, nodePointer) => {
    const target = callbackTargets.get(Number(userData));
    const node = retained(Number(nodePointer), 'margen_node');
    const cb = enterCallback('node-filter', Number(userData), [{ h: traceId(Number(nodePointer)) }]);
    try {
      if (pendingException) {
        // The filter threw before. The engine cannot be told, so it goes on; skipping every node leaves the walker
        // where it was, and the page's function is not called again.
        if (cb) cb.returned = 2;
        return 2;
      }
      const result = typeof target === 'function' ? target(node) : target.acceptNode(node);
      const n = toNumber('u16', result);
      if (cb) cb.returned = n;
      return n;
    } catch (e) {
      pendingException = e;
      if (cb) { cb.returned = 2; cb.threw = true; }   // FILTER_SKIP; the engine call that made it throws afterwards
      return 2;
    } finally {
      leaveCallback(cb);
    }
  }, { args: ['u64_fast', 'u64_fast'], returns: 'u16' });

  // The engine calls it to deliver mutation records, when it runs the window's tasks (runTasks).
  const mutationTrampoline = new ffi.JSCallback((userData, items, length, observerPointer) => {
    const target = callbackTargets.get(Number(userData));
    const n = Number(length);
    const words = new Words(Math.max(1, n));
    if (n) S.mwt_read_words(items, n, words.bytes);
    const records = [];
    const traced = [];
    for (let j = 0; j < n; j++) { const p = words.getU(j); traced.push({ h: traceId(p) }); records.push(retained(p, 'margen_mutation_record')); }
    const observer = retained(Number(observerPointer), 'margen_mutation_observer');
    const cb = enterCallback('mutation-callback', Number(userData), [traced, { h: traceId(Number(observerPointer)) }]);
    try { target.call(observer, records, observer); } catch (e) { reportException(e); } finally { leaveCallback(cb); }
  }, { args: ['u64_fast', 'u64_fast', 'u64_fast', 'u64_fast'], returns: 'void' });

  // -------------------------------------------------------------------------------------------------------------------
  // The classes
  // -------------------------------------------------------------------------------------------------------------------

  let currentDocument = null;   // the document constructors run in (the page's)
  let currentWindow = 0;        // the page's window
  const staticHolders = {};     // static members of WebIDL namespaces with no objects (`CSS.supports`, `CSS.escape`)
  const idlToC = new Map(api.interfaces.map((i) => [i.idl, i.c]));
  const byMember = new Map();   // "C interface|kind|member" -> [function names] (overloads)
  for (const [name, fn] of Object.entries(api.functions)) {
    if (!fn.member) continue;
    const owner = fn.self || idlToC.get(fn.iface) || ('margen_' + snakeOf(fn.iface));
    const key = `${owner}|${fn.kind}|${fn.member}`;
    if (!byMember.has(key)) byMember.set(key, []);
    byMember.get(key).push(name);
  }

  /** The number of arguments a call must give. */
  function requiredCount(fn) {
    const first = fn.inputs.findIndex((input) => input.idl.optional || input.idl.variadic);
    return first < 0 ? fn.inputs.length : first;
  }

  /** The `length` of an operation's function object: the arguments its shortest overload must be given. */
  function withLength(method, names) {
    return Object.defineProperty(method, 'length', { value: Math.min(...names.map((n) => requiredCount(api.functions[n]))), configurable: true });
  }

  /** Chooses among overloads by the number and types of the arguments given. */
  function chooseOverload(names, args) {
    if (names.length === 1) return names[0];
    let best = null, bestScore = -1;
    for (const name of names) {
      const inputs = api.functions[name].inputs;
      const required = inputs.filter((x) => !x.idl.optional && !x.idl.variadic).length;
      const variadic = inputs.some((x) => x.idl.variadic);
      if (args.length < required || (!variadic && args.length > inputs.length && required === inputs.length && args.length > required)) continue;
      let score = 1 + (args.length === inputs.length ? 1 : 0);
      inputs.forEach((input, j) => {
        if (j >= args.length) return;
        const v = args[j], k = input.kind;
        if (k.startsWith('handle:') && isA(v, k.slice(7))) score += 3;
        else if (k === 'str' && typeof v === 'string') score += 2;
        else if ((k === 'f64' || k === 'u32' || k === 'i32') && typeof v === 'number') score += 2;
        else if (k.startsWith('handle:') && !isWrapper(v) && v !== null) score -= 2;
      });
      if (score > bestScore) { best = name; bestScore = score; }
    }
    return best || names[0];
  }

  const ordered = [];
  const seen = new Set();
  const visit = (c) => {
    if (seen.has(c)) return;
    seen.add(c);
    const iface = ifaces.get(c);
    if (iface.parent) visit(iface.parent);
    ordered.push(iface);
  };
  for (const iface of api.interfaces) visit(iface.c);

  for (const iface of ordered) {
    const Parent = iface.parent ? classes.get(iface.parent) : Object;
    const ctorNames = byMember.get(`${iface.c}|constructor|constructor`);
    const cls = makeClass(iface, Parent, ctorNames);
    classes.set(iface.c, cls);
  }

  function makeClass(iface, Parent, ctorNames) {
    const Base = Parent === Object ? class {} : Parent;
    const cls = ({ [iface.idl]: class extends Base {
      constructor(...args) {
        if (args[0] === NO_INIT) { super(NO_INIT); return; }
        if (!ctorNames) throw new TypeError('Illegal constructor');
        super(NO_INIT);
        const object = call(chooseOverload(ctorNames, args), null, args, currentDocument);
        if (new.target !== cls) Object.setPrototypeOf(object, new.target.prototype);   // a class of the page's that extends this one
        return object;
      }
    } })[iface.idl];
    for (const [name, value] of Object.entries(iface.constants || {})) {
      const n = Number(value);
      Object.defineProperty(cls, name, { value: n, enumerable: true });
      Object.defineProperty(cls.prototype, name, { value: n, enumerable: true });
    }
    return cls;
  }

  // `Object.prototype.toString.call(node)` is "[object Text]": WebIDL's class string.
  for (const cls of classes.values()) {
    Object.defineProperty(cls.prototype, Symbol.toStringTag, { value: cls.name, configurable: true });
  }

  // Members, on the prototype of the interface that declares them.
  for (const [key, names] of byMember) {
    const [owner, kind, member] = key.split('|');
    const cls = classes.get(owner);
    if (kind === 'static') {
      let holder = cls;
      if (!holder) {
        const idl = api.functions[names[0]].iface;
        holder = staticHolders[idl] || (staticHolders[idl] = {});
      }
      Object.defineProperty(holder, member, { value: withLength(function (...args) { return call(chooseOverload(names, args), null, args, currentDocument); }, names), writable: true, configurable: true });
      continue;
    }
    if (!cls || kind === 'constructor') continue;
    const proto = cls.prototype;
    if (kind === 'getter' || kind === 'setter') {
      const d = Object.getOwnPropertyDescriptor(proto, member) || { configurable: true, enumerable: true };
      if (kind === 'getter') d.get = function () { return call(names[0], this, []); };
      else d.set = function (value) { call(names[0], this, [value]); };
      Object.defineProperty(proto, member, d);
    } else if (kind === 'operation') {
      const method = { [member](...args) { return call(chooseOverload(names, args), this, args); } }[member];
      Object.defineProperty(proto, member, { value: withLength(method, names), writable: true, enumerable: true, configurable: true });
    }
  }
  // [PutForwards]: assigning an attribute whose value is a list or a style sets the text of that object. Any other
  // attribute without a setter stays read-only: assigning it throws in strict mode and does nothing otherwise.
  const FORWARDS = { margen_dom_token_list: 'value', margen_media_list: 'mediaText', margen_css_style_declaration: 'cssText',
    margen_css_style_properties: 'cssText' };
  for (const fn of Object.values(api.functions)) {
    if (fn.kind !== 'getter' || !classes.get(fn.self)) continue;
    const attribute = FORWARDS[(fn.result || '').replace(/^out-/, '').replace(/^handle:/, '')];
    const d = attribute && Object.getOwnPropertyDescriptor(classes.get(fn.self).prototype, fn.member);
    if (d && !d.set) {
      d.set = function (value) { this[fn.member][attribute] = value; };
      Object.defineProperty(classes.get(fn.self).prototype, fn.member, d);
    }
  }
  // [LegacyUnscopable]: names a handler attribute's text does not find on its element.
  const UNSCOPABLE = { Element: ['slot', 'before', 'after', 'replaceWith', 'remove', 'prepend', 'append', 'replaceChildren'],
    CharacterData: ['before', 'after', 'replaceWith', 'remove'], DocumentType: ['before', 'after', 'replaceWith', 'remove'],
    Document: ['prepend', 'append', 'replaceChildren', 'fullscreen'], DocumentFragment: ['prepend', 'append', 'replaceChildren'] };
  for (const cls of classes.values()) {
    if (!UNSCOPABLE[cls.name]) continue;
    const names = Object.assign(Object.create(null), Object.fromEntries(UNSCOPABLE[cls.name].map((name) => [name, true])));
    Object.defineProperty(cls.prototype, Symbol.unscopables, { value: names, configurable: true });
  }

  // -------------------------------------------------------------------------------------------------------------------
  // What JavaScript has and C does not: indexed and named properties, iteration, CSS properties by name
  // -------------------------------------------------------------------------------------------------------------------

  // These have `getItem` where the others have `item`.
  const SVG_LISTS = ['SVGLengthList', 'SVGNumberList', 'SVGPointList', 'SVGStringList', 'SVGTransformList'];
  const INDEXED = ['NodeList', 'HTMLCollection', 'DOMTokenList', 'NamedNodeMap', 'CSSRuleList', 'StyleSheetList',
    'MediaList', 'CSSStyleDeclaration', 'HTMLOptionsCollection', 'HTMLFormControlsCollection', 'RadioNodeList',
    'HTMLSelectElement', 'HTMLFormElement', ...SVG_LISTS];

  function idlChain(c) {
    const out = [];
    for (let i = ifaces.get(c); i; i = ifaces.get(i.parent)) out.push(i.idl);
    return out;
  }

  function hasIndexed(c) { return idlChain(c).some((n) => INDEXED.includes(n)); }

  const cssProperty = (name) => name === 'cssFloat' ? 'float' : name.replace(/^webkit/, '-webkit-').replace(/[A-Z]/g, (m) => '-' + m.toLowerCase());

  /** Whether a name is a CSS property the engine knows (`CSS.supports(name, 'initial')`), asked once per name. */
  const knownProperties = new Map();
  function isCssProperty(name) {
    let known = knownProperties.get(name);
    if (known === undefined) {
      try { known = !!staticHolders.CSS.supports(name, 'initial'); } catch (e) { known = false; }
      knownProperties.set(name, known);
    }
    return known;
  }
  /** The CSS property a property name of CSSStyleDeclaration stands for (`backgroundColor`, `background-color`). */
  function styleName(key) {
    if (typeof key !== 'string' || !/^-?[a-zA-Z][a-zA-Z0-9-]*$/.test(key)) return null;
    const name = key.includes('-') ? key : cssProperty(key);
    return isCssProperty(name) ? name : null;
  }

  /**
   * Takes methods off the prototype and returns them: what is syntax in JavaScript (`form.name`, `form[0]`) is a function
   * in the C interface, and a script must not see it as a member.
   */
  function hidden(c, members) {
    const { prototype } = classes.get(c);
    const taken = {};
    for (const member of members) { taken[member] = prototype[member]; delete prototype[member]; }
    return taken;
  }

  /**
   * `element.dataset`: its names are the camel-cased `data-` attributes (DOMStringMap's named properties). The C interface
   * has the map's three operations and not its list of names, which is read from the element's attributes.
   */
  function decorateDataset(object) {
    const names = (target) => datasetOwners.get(target[HANDLE]).getAttributeNames()
      .filter((name) => /^data-[^A-Z]*$/.test(name))
      .map((name) => name.slice(5).replace(/-([a-z])/g, (all, letter) => letter.toUpperCase()));
    const supports = (target, key) => typeof key === 'string' && names(target).includes(key);
    return new Proxy(object, {
      get(target, key) { return supports(target, key) ? datasetMap.namedItem.call(target, key) : Reflect.get(target, key, target); },
      set(target, key, value) {
        if (typeof key !== 'string') return Reflect.set(target, key, value);
        datasetMap.setNamedItem.call(target, key, value);
        return true;
      },
      has(target, key) { return supports(target, key) || key in target; },
      deleteProperty(target, key) {
        if (supports(target, key)) { datasetMap.deleteNamedProperty.call(target, key); return true; }
        return Reflect.deleteProperty(target, key);
      },
      ownKeys(target) { jsStep('enumerate'); return names(target).concat(Reflect.ownKeys(target)); },
      getOwnPropertyDescriptor(target, key) {
        return supports(target, key) ? { value: datasetMap.namedItem.call(target, key), writable: true, enumerable: true, configurable: true }
          : Reflect.getOwnPropertyDescriptor(target, key);
      },
    });
  }
  const datasetMap = hidden('margen_dom_string_map', ['namedItem', 'setNamedItem', 'deleteNamedProperty']);
  const datasetOwners = new Map();   // handle of a DOMStringMap -> its element
  for (const cls of classes.values()) {
    const d = Object.getOwnPropertyDescriptor(cls.prototype, 'dataset');
    if (!d) continue;
    const engine = d.get;
    d.get = function () {
      const map = engine.call(this);
      if (map) datasetOwners.set(map[HANDLE], this);
      return map;
    };
    Object.defineProperty(cls.prototype, 'dataset', d);
  }

  // `input.valueAsDate` is a Date; the C interface has the milliseconds since 1970.
  {
    const { prototype } = classes.get('margen_html_input_element');
    const engine = Object.getOwnPropertyDescriptor(prototype, 'valueAsDate');
    Object.defineProperty(prototype, 'valueAsDate', { ...engine,
      get() { const time = engine.get.call(this); return time === null ? null : new Date(time); },
      set(value) {
        if (value !== null && value !== undefined && !(value instanceof Date)) throw new TypeError('The valueAsDate attribute is not a Date.');
        engine.set.call(this, value ? value.getTime() : null);
      } });
  }

  // A list of elements that an attribute names (`element.ariaControlsElements`) is one frozen array for as long as it has
  // the same elements ([FrozenArray]).
  for (const fn of Object.values(api.functions)) {
    if (!fn.nullable_list) continue;
    const { prototype } = classes.get(fn.self);
    const engine = Object.getOwnPropertyDescriptor(prototype, fn.member);
    const given = new WeakMap();
    Object.defineProperty(prototype, fn.member, { ...engine, get() {
      const list = engine.get.call(this), last = given.get(this);
      if (list && last && list.length === last.length && list.every((item, i) => item === last[i])) return last;
      if (!list) { given.delete(this); return list; }
      given.set(this, Object.freeze(list));
      return list;
    } });
  }

  // `walker.filter` is the script's own object. The C interface has no such getter: a program keeps the filter it gave.
  const filterOf = new WeakMap();
  const documentPrototype = classes.get('margen_document').prototype;
  for (const [method, idl] of [['createTreeWalker', 'TreeWalker'], ['createNodeIterator', 'NodeIterator']]) {
    const engine = documentPrototype[method];
    documentPrototype[method] = { [method](root, whatToShow, filter) {
      const traversal = engine.apply(this, arguments);
      filterOf.set(traversal, filter === undefined ? null : filter);
      return traversal;
    } }[method];
    const { prototype } = [...classes.values()].find((cls) => cls.name === idl);
    if (!('filter' in prototype)) Object.defineProperty(prototype, 'filter', { get() { return filterOf.get(this); }, enumerable: true, configurable: true });
  }

  const XHTML = 'http://www.w3.org/1999/xhtml';
  /**
   * The named properties of a collection: `item(target, name)` is the object of a name or null, and `names(target)` all
   * of them in order (https://dom.spec.whatwg.org/#interface-htmlcollection, #interface-namednodemap). `overrides`: they win
   * over the interface's own members ([LegacyOverrideBuiltIns]).
   */
  const formMembers = hidden('margen_html_form_element', ['item', 'namedItem']);
  const documentMembers = hidden('margen_html_document', ['namedItem']);
  const nodeMembers = { contains: classes.get('margen_node').prototype.contains };   // a page may replace the member
  const NAMED = {
    HTMLCollection: {
      item: (target, name) => target.namedItem(name),
      names(target) {
        const names = new Set();
        for (let j = 0, n = target.length; j < n; j++) {
          const element = target.item(j);
          names.add(element.getAttribute('id'));
          if (element.namespaceURI === XHTML) names.add(element.getAttribute('name'));
        }
        names.delete(null);
        names.delete('');
        return [...names];
      },
    },
    NamedNodeMap: {
      item(target, name) { const attribute = target.getNamedItem(name); return attribute && attribute.name === name ? attribute : null; },
      names(target) {
        const names = new Set();
        for (let j = 0, n = target.length; j < n; j++) {
          const attribute = target.item(j), owner = attribute.ownerElement;
          // An HTML element's attributes are found by their lowercased name only.
          const lowercase = owner && owner.namespaceURI === XHTML && owner.ownerDocument.contentType === 'text/html';
          if (!lowercase || attribute.name === attribute.name.toLowerCase()) names.add(attribute.name);
        }
        return [...names];
      },
    },
    HTMLFormElement: {
      overrides: true,
      item: (target, name) => formMembers.namedItem.call(target, name),
      names: (target) => NAMED.HTMLCollection.names(target.elements),
    },
  };

  const isIndex = (key) => typeof key === 'string' && /^(0|[1-9]\d*)$/.test(key) && Number(key) < 4294967295;

  /**
   * `document.someName`: a form, an image, an object or a frame of that name
   * (https://html.spec.whatwg.org/multipage/dom.html#dom-document-nameditem). The document's own members win over such a name.
   * The standard and WebKit still have it the other way round ([LegacyOverrideBuiltIns]), and the test that is there
   * (nameditem-no-shadowing.tentative.html) asks for this. It also keeps the engine from being asked at every use of a member.
   * That is a matter of JavaScript only: a program in another language calls `namedItem()`.
   */
  function decorateDocument(object) {
    const NAMED_ELEMENTS = 'embed, form, iframe, img, object';
    const item = (target, key) => typeof key === 'string' && key !== '' ? documentMembers.namedItem.call(target, key) : null;
    const lookUp = (target, key) => key in target ? null : item(target, key);
    const names = (target) => {
      const found = new Set();
      for (const element of classes.get('margen_document').prototype.querySelectorAll.call(target, NAMED_ELEMENTS)) {
        for (const name of [element.getAttribute('id'), element.getAttribute('name')]) if (name && item(target, name) !== null) found.add(name);
      }
      return [...found];
    };
    return new Proxy(object, {
      get(target, key, receiver) { const v = lookUp(target, key); return v !== null ? v : Reflect.get(target, key, receiver); },
      has(target, key) { return key in target || item(target, key) !== null; },
      ownKeys(target) {
        jsStep('enumerate');
        const own = Reflect.ownKeys(target);
        return names(target).filter((name) => !own.includes(name)).concat(own);
      },
      getOwnPropertyDescriptor(target, key) {
        const own = Reflect.getOwnPropertyDescriptor(target, key);
        const v = own ? null : lookUp(target, key);
        return v !== null ? { value: v, writable: false, enumerable: false, configurable: true } : own;
      },
    });
  }

  function decorate(object, c) {
    const chain = idlChain(c);
    if (chain.includes('HTMLDocument')) return decorateDocument(object);
    if (chain.includes('DOMStringMap')) return decorateDataset(object);
    const isStyle = chain.includes('CSSStyleDeclaration');
    if (!hasIndexed(c) && !isStyle) return object;
    const named = NAMED[chain.find((idl) => NAMED[idl])];
    const isForm = chain.includes('HTMLFormElement');
    const itemOf = isForm ? formMembers.item : object.item ?? object.getItem;
    const isSvgList = chain.some((idl) => SVG_LISTS.includes(idl));
    const canSetItems = isSvgList || chain.includes('HTMLOptionsCollection') || chain.includes('HTMLSelectElement');
    /** The named property `key`, or null. What a script set on the object wins over it, and most often any member does. */
    const namedValue = (target, key) => named && typeof key === 'string' && !(named.overrides ? Object.hasOwn(target, key) : key in target)
      ? named.item(target, key) : null;
    const itemAt = (target, key) => itemOf.call(target, Number(key));
    return new Proxy(object, {
      get(target, key, receiver) {
        if (isIndex(key)) {
          jsStep('indexed-get');
          if (isSvgList && Number(key) >= target.length) return undefined;   // `getItem` throws there
          const v = itemAt(target, key);
          return v === null ? undefined : v;
        }
        if (typeof key === 'string') {
          if (isStyle && !(key in target)) { const name = styleName(key); if (name) return target.getPropertyValue(name); }
          const v = namedValue(target, key);
          if (v !== null) return v;
        }
        return Reflect.get(target, key, receiver === object ? target : receiver);
      },
      set(target, key, value) {
        if (isIndex(key)) {
          if (!canSetItems) return false;   // no indexed setter: throws in strict mode
          setItem(target, Number(key), value);
          return true;
        }
        if (isStyle && typeof key === 'string' && !(key in target)) {
          const name = styleName(key);
          if (name) { target.setProperty(name, value); return true; }
        }
        if (namedValue(target, key) !== null) return false;
        return Reflect.set(target, key, value);
      },
      has(target, key) {
        if (isIndex(key)) return Number(key) < target.length;
        if (isStyle && !(key in target) && styleName(key)) return true;
        return key in target || namedValue(target, key) !== null;
      },
      deleteProperty(target, key) {
        if (isIndex(key)) return Number(key) >= target.length;
        return namedValue(target, key) === null && Reflect.deleteProperty(target, key);
      },
      defineProperty(target, key, descriptor) {
        if (isIndex(key) || namedValue(target, key) !== null) return false;
        return Reflect.defineProperty(target, key, descriptor);
      },
      ownKeys(target) {
        jsStep('enumerate');
        const keys = [];
        const n = target.length;
        for (let j = 0; j < n; j++) keys.push(String(j));
        const own = Reflect.ownKeys(target);
        const names = named ? named.names(target).filter((name) => !keys.includes(name) && !own.includes(name)) : [];
        return keys.concat(names, own);
      },
      getOwnPropertyDescriptor(target, key) {
        if (isIndex(key)) {
          if (Number(key) >= target.length) return undefined;
          jsStep('descriptor');
          return { value: itemAt(target, key), writable: canSetItems, enumerable: true, configurable: true };
        }
        const v = namedValue(target, key);
        if (v !== null) return { value: v, writable: false, enumerable: false, configurable: true };
        return Reflect.getOwnPropertyDescriptor(target, key);
      },
    });
  }

  /** `select[i] = option` and `select.options[i] = option`; the methods that do it are not JavaScript's either. */
  const setItemOf = new Map();
  const svgLists = SVG_LISTS.map((idl) => idlToC.get(idl));
  for (const c of ['margen_html_options_collection', 'margen_html_select_element', ...svgLists]) {
    const { prototype } = classes.get(c);
    const names = Object.keys(api.functions).filter((name) => name === `${c}_set_item`);
    if (names.length) setItemOf.set(prototype, names[0]);
  }
  function setItem(target, index, value) {
    for (let proto = Object.getPrototypeOf(target); proto; proto = Object.getPrototypeOf(proto)) {
      if (setItemOf.has(proto)) { call(setItemOf.get(proto), target, [index, value]); return; }
    }
  }

  // WebIDL's stringifiers: `${element.classList}` is the attribute the interface names. (An interface whose stringifier
  // is an operation has it in the C interface: Range's toString.)
  const STRINGIFIERS = { DOMTokenList: 'value', MediaList: 'mediaText', HTMLAnchorElement: 'href', HTMLAreaElement: 'href' };
  for (const cls of classes.values()) {
    const attribute = STRINGIFIERS[cls.name];
    if (attribute) {
      Object.defineProperty(cls.prototype, 'toString', { value: Object.getOwnPropertyDescriptor(cls.prototype, attribute).get,
        writable: true, enumerable: true, configurable: true });
    }
  }
  for (const [name, holder] of Object.entries(staticHolders)) {
    Object.defineProperty(holder, Symbol.toStringTag, { value: name, configurable: true });
  }

  // WebIDL takes these functions from Array.prototype: they read `length` and the indexed properties.
  function addIteration(idl, isIterable) {
    const cls = [...classes.values()].find((k) => k.name === idl);
    if (!cls) return;
    const define = (name, value) => Object.defineProperty(cls.prototype, name, { value, writable: true, enumerable: typeof name === 'string', configurable: true });
    define(Symbol.iterator, Array.prototype.values);
    if (isIterable) for (const name of ['entries', 'forEach', 'keys', 'values']) define(name, Array.prototype[name]);
  }
  for (const idl of ['NodeList', 'DOMTokenList', 'RadioNodeList']) addIteration(idl, true);
  for (const idl of ['HTMLCollection', 'NamedNodeMap', 'CSSRuleList', 'StyleSheetList', 'MediaList', 'CSSStyleDeclaration',
    'HTMLOptionsCollection', 'HTMLFormControlsCollection']) addIteration(idl, false);

  // The entries of a FormData: the C interface has the list of their names and that of their values. Like the standard's
  // iterators, these read the entry at their place each time, so they see what a script adds meanwhile.
  {
    const { keys, values } = hidden('margen_form_data', ['keys', 'values']);
    const { prototype } = classes.get('margen_form_data');
    const iterator = (pick) => function* () {
      for (let i = 0; ; i++) {
        const names = keys.call(this);
        if (i >= names.length) return;
        yield pick(names[i], values.call(this)[i]);
      }
    };
    const members = { keys: iterator((name) => name), values: iterator((name, value) => value), entries: iterator((name, value) => [name, value]),
      forEach(callback, thisArg) { for (const [name, value] of this.entries()) callback.call(thisArg, value, name, this); } };
    for (const [name, value] of Object.entries(members)) Object.defineProperty(prototype, name, { value, writable: true, enumerable: true, configurable: true });
    Object.defineProperty(prototype, Symbol.iterator, { value: members.entries, writable: true, configurable: true });
  }

  // `instanceof` is answered by JavaScript alone (the prototype chain); it is recorded as a JavaScript-only step.
  for (const cls of classes.values()) {
    Object.defineProperty(cls, Symbol.hasInstance, { value(v) {
      jsStep('instanceof');
      return Function.prototype[Symbol.hasInstance].call(this, v);
    }, configurable: true });
  }

  /**
   * Answers the files a page asks for: `loadFile(url, mode)` returns `{ status, headers: [[name, value]], body: Uint8Array }`, or
   * null for a file that cannot be had. For createWindow.
   */
  function loadHook(loadFile) {
    const trampoline = new ffi.JSCallback((url, length, mode, reply) => {
      let answer = null;
      try { answer = loadFile(Buffer.from(ffi.toArrayBuffer(url, 0, Number(length))).toString('utf8'), mode); } catch (e) { reportException(e); }
      const words = new Words(6);
      const keep = [];
      words.setInt(0, Number(reply));
      if (answer) {
        words.setInt(1, answer.status);
        const body = answer.body.length ? answer.body : new Uint8Array(1);
        words.setInt(2, ffi.ptr(body));
        words.setInt(3, answer.body.length);
        const headers = new Words(Math.max(1, answer.headers.length * 4));
        answer.headers.forEach(([name, value], i) => { put(headers, i * 4, 'str', name, null, keep); put(headers, i * 4 + 2, 'str', value, null, keep); });
        words.setInt(4, ffi.ptr(headers.bytes));
        words.setInt(5, answer.headers.length);
        keep.push(body, headers.bytes);
      }
      S.mwt_load_answer(words.bytes);
    }, { args: ['ptr', 'u64', 'u32', 'u64'], returns: 'void' });
    return trampoline;
  }

  /** Lets the page have the files it asks for. Returns whether it has everything. */
  function pollLoaded(windowPointer) {
    const out = new Words(16);   // the listeners of the events that loading fires call the engine, which uses OUT
    if (S.mwt_window_poll_loaded(windowPointer, out.bytes) !== 0) throw exceptionFor(lastError());
    return out.getU(0) !== 0;
  }

  /** Makes a window from a page's text: `{ window pointer, document wrapper }`. `load` is a loadHook, for a window that loads. */
  function createWindow(...args) { return withArgumentWords((IN) => createWindowWith(IN, ...args)); }

  function createWindowWith(IN, html, url, contentType, { width = 800, height = 600, style = true, layout = style, animations = style, load = null } = {}) {
    const keep = [];
    put(IN, 0, 'str', html, null, keep);
    put(IN, 2, 'str', url, null, keep);
    IN.setInt(4, width); IN.setInt(5, height); IN.setInt(6, style ? 1 : 0); IN.setInt(9, animations ? 1 : 0); IN.setInt(10, layout ? 1 : 0);
    if (contentType) put(IN, 7, 'str', contentType, null, keep); else { IN.setInt(7, 0); IN.setInt(8, 0); }
    IN.setInt(11, load ? Number(load.ptr) : 0);
    const stepId = tracer ? ++seq : null;
    const status = S.mwt_window_new(IN.bytes, OUT.bytes);
    if (status !== 0) throw exceptionFor(lastError());
    const windowPointer = OUT.getU(0);
    const document = wrap(OUT.getU(1), 'margen_document');
    currentDocument = document;
    currentWindow = windowPointer;
    if (tracer) tracer({ t: 'engine', id: stepId, in: null, fn: 'margen_window_new', args: [html, url, contentType || null, width, height, style, layout, animations], result: { h: traceId(document[HANDLE]) }, status: 0 });
    return { windowPointer, document };
  }

  function getComputedStyle(...args) { return withArgumentWords((IN) => getComputedStyleWith(IN, ...args)); }

  function getComputedStyleWith(IN, windowPointer, element, pseudo) {
    if (callWatcher && callWatcher()) callWatcher = null;
    if (!isA(element, 'margen_element')) throw new TypeError("Failed to execute 'getComputedStyle': parameter 1 is not of type 'Element'.");
    const keep = [];
    IN.setInt(0, windowPointer);
    IN.setInt(1, element[HANDLE]);
    const p = put(IN, 2, 'str', pseudo === undefined || pseudo === null ? null : pseudo, { nullable: true, optional: true }, keep);
    const stepId = tracer ? ++seq : null;
    const outer = activeCall;
    activeCall = stepId;
    let status;
    try { status = S.mwt_window_get_computed_style(IN.bytes, OUT.bytes); } finally { activeCall = outer; }
    if (status !== 0) {
      const error = lastError();
      if (tracer) tracer({ t: 'engine', id: stepId, in: activeCallback, fn: 'margen_window_get_computed_style', args: [{ h: traceId(element[HANDLE]) }, p], status, error: error.name });
      throw exceptionFor(error);
    }
    const pointer = OUT.getU(0);
    const id = traceId(pointer);
    const result = wrap(pointer, 'margen_css_style_declaration');
    if (tracer) tracer({ t: 'engine', id: stepId, in: activeCallback, fn: 'margen_window_get_computed_style', args: [{ h: traceId(element[HANDLE]) }, p], result: { h: id }, status: 0 });
    return result;
  }

  function matchMedia(...args) { return withArgumentWords((IN) => matchMediaWith(IN, ...args)); }

  function matchMediaWith(IN, windowPointer, query) {
    IN.setInt(0, windowPointer);
    const keep = [];
    const p = put(IN, 1, 'str', query, null, keep);
    const stepId = tracer ? ++seq : null;
    const status = S.mwt_window_match_media(IN.bytes, OUT.bytes);
    const error = status !== 0 ? lastError() : null;
    const pointer = OUT.getU(0);
    const id = error ? null : traceId(pointer);
    if (tracer) tracer({ t: 'engine', id: stepId, in: activeCallback, fn: 'margen_window_match_media', args: [p], result: error ? null : { h: id }, status, ...(error && { error: error.name }) });
    if (error) throw exceptionFor(error);
    return wrap(pointer, 'margen_media_query_list');
  }

  /** Moves the window's clock. The engine dispatches the events of animations and transitions during the call. */
  function advance(...args) { return withArgumentWords((IN) => advanceWith(IN, ...args)); }

  function advanceWith(IN, windowPointer, milliseconds) {
    IN.setInt(0, windowPointer);
    IN.setF64(1, milliseconds);
    const stepId = tracer ? ++seq : null;
    const outer = activeCall;
    activeCall = stepId;
    let status;
    try { status = S.mwt_window_advance(IN.bytes, OUT.bytes); } finally { activeCall = outer; }
    const error = status !== 0 ? lastError() : null;
    if (tracer) tracer({ t: 'engine', id: stepId, in: activeCallback, fn: 'margen_window_advance', args: [milliseconds], result: null, status, ...(error && { error: error.name }) });
    if (error) throw exceptionFor(error);
  }

  let aroundTasks = (run) => run();   // animations.js runs promise reactions between the listeners here
  const observed = [];                // the nodes the page gave to a MutationObserver
  let hearsSlots = false;             // whether the page listens for slotchange
  let askingContains = false;
  let runTasksQueued = false;

  /**
   * Has the engine run what waits: it delivers mutation records and dispatches slotchange, toggle and the other events it
   * queued. Returns whether anything ran. In a callback nothing does: the engine refuses it, as the call that made the
   * callback is not done. What waits then runs the next time.
   */
  function runTasks() {
    return callbackDepth ? false : aroundTasks(() => withArgumentWords(runTasksWith));
  }

  function runTasksWith(IN) {
    IN.setInt(0, currentWindow);
    const ran = new Words(16);   // the callbacks call the engine, which uses OUT
    const stepId = tracer ? ++seq : null;
    const outer = activeCall;
    activeCall = stepId;
    let status;
    try { status = S.mwt_window_run_tasks(IN.bytes, ran.bytes); } finally { activeCall = outer; }
    const error = status !== 0 ? lastError() : null;
    const result = ran.getU(0) !== 0;
    if (tracer) tracer({ t: 'engine', id: stepId, in: activeCallback, fn: 'margen_window_run_tasks', args: [], result: error ? null : result, status, ...(error && { error: error.name }) });
    if (error) throw exceptionFor(error);
    return result;
  }

  /**
   * Whether a call on `self` with `args` may give an observer a record: one of them is in an observed tree, or `self` is not a
   * node (a Range, a class list) and may change any. Asked before the call, which may take the node out of the tree. It says
   * yes too often, for example for a call that only reads. That does no harm: then nothing waits in the engine.
   */
  function mayQueueRecords(self, args) {
    if (askingContains || isA(self, 'margen_mutation_observer')) return false;
    if (hearsSlots) return true;
    const nodes = [self, ...args].filter((value) => isWrapper(value) && isA(value, 'margen_node'));
    if (!nodes.includes(self)) return true;
    const outer = tracer;
    askingContains = true;
    tracer = null;   // the page did not make these calls
    try {
      return observed.some((target) => nodes.some((node) => nodeMembers.contains.call(target, node)));
    } finally {
      askingContains = false;
      tracer = outer;
    }
  }

  /**
   * A browser delivers mutation records and slotchange in a microtask, before the promise reactions that come later. So
   * after a call that may have queued one, a microtask here runs the window's tasks.
   */
  function queueRunTasks() {
    if (runTasksQueued) return;
    runTasksQueued = true;
    queueMicrotask(() => { runTasksQueued = false; runTasks(); });
  }

  return {
    classes,
    staticHolders,
    createWindow,
    loadHook,
    pollLoaded,
    getComputedStyle,
    matchMedia,
    advance,
    windowNumber(name, windowPointer) { return S['mwt_window_' + name](windowPointer); },
    releaseWindow(windowPointer) { releaseAll(); S.mwt_window_release(windowPointer); },
    setTracer(fn) { tracer = fn; },
    /** Calls `fn` before each web API call the page or the harness makes, until `fn` returns true. */
    watchCalls(fn) { callWatcher = fn; },
    /** Records a marker in the trace (the end of a test of the page). */
    traceMark(fields) { if (tracer) tracer(Object.assign({ t: 'mark', id: ++seq, in: activeCallback }, fields)); },
    setExceptionReporter(fn) { reportException = fn; },
    setAroundListener(fn) { aroundListener = fn; },
    setAroundTasks(fn) { aroundTasks = fn; },
    runTasks,
    isWrapper,
    HANDLE,
  };
}

function snakeOf(name) {
  return name.replace(/([a-z0-9])([A-Z])/g, '$1_$2').replace(/([A-Z]+)([A-Z][a-z])/g, '$1_$2').toLowerCase();
}

module.exports = { load };
