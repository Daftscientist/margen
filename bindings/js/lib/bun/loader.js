'use strict';

/**
 * Loading, for Bun: the `Load` engine for `new Window({ engines: [new Style(), new Load(hook)] })`, and what can be put
 * around a hook.
 *
 *     import { Window, Style, Load } from 'margen';
 *     const window = new Window({
 *       html: page,
 *       baseURL: 'https://example.com/',
 *       engines: [new Style(), new Load((request) => fetch(request.url))],
 *     });
 *     await window.loaded();
 *
 * The engine has no network, file or cookie code: it asks the hook for each style sheet, font and image the page needs, and
 * applies the answers as a browser does. A hook returns the web's `Response`, or a promise for one. `Controls` puts rules,
 * limits, a cache, a recording and a log around a hook, and a `Recording` answers later runs with the same bytes and no
 * network.
 */

const rt = require('./runtime');
const { Memory, NULL, copyOf, memory } = require('./library');
const { Engine } = require('../engines');

/** The names of `margen_load_kind`, `margen_load_mode`, `margen_load_error_kind` and `margen_load_limit`, by number. */
const KINDS = ['style', 'font', 'image', 'object', 'svg', 'other'];
const MODES = ['no-cors', 'cors', 'same-origin'];
const ERRORS = ['network', 'refused', 'timeout', 'limit-exceeded', 'not-found', 'cancelled'];
const LIMITS = ['responseBytes', 'totalBytes', 'requests', 'redirects', 'concurrent', 'requestTimeout', 'pageTimeout'];

const ABSENT = 0xffffffffffffffffn;   // MARGEN_LOAD_ABSENT, and the value of a limit that is off

const COPY = ['size', 'ptr', 'ref', 'size'];
const COPY_AT = ['size', 'ptr', 'size', 'ref', 'size'];

/** The functions of margen/loader.h, which is written by hand rather than generated. */
const _c = rt.library({
  margen_load_request_url: COPY,
  margen_load_request_method: COPY,
  margen_load_request_kind: ['i32', 'ptr'],
  margen_load_request_mode: ['i32', 'ptr'],
  margen_load_request_origin: COPY,
  margen_load_request_redirects: ['u32', 'ptr'],
  margen_load_request_header_count: ['size', 'ptr'],
  margen_load_request_header_name: COPY_AT,
  margen_load_request_header_value: COPY_AT,
  margen_load_response_new: ['ptr', 'u16'],
  margen_load_response_set_header: ['void', 'ptr', 'str', 'str'],
  margen_load_response_set_body: ['void', 'ptr', 'ref', 'size'],
  margen_load_response_set_url: ['void', 'ptr', 'str'],
  margen_load_hook_new: ['ptr', 'ptr', 'ptr', 'ptr'],
  margen_load_hook_release: ['void', 'ptr'],
  margen_load_reply_send: ['void', 'ptr', 'ptr'],
  margen_load_reply_fail: ['void', 'ptr', 'i32', 'str'],
  margen_load_reply_drop: ['void', 'ptr'],
  margen_load_controls_new: ['ptr', 'ptr'],
  margen_load_controls_release: ['void', 'ptr'],
  margen_load_controls_allow: ['status', 'ptr', 'str', 'str', 'str', 'i32'],
  margen_load_controls_deny: ['status', 'ptr', 'str', 'str', 'str', 'i32'],
  margen_load_controls_allow_private_addresses: ['status', 'ptr', 'bool'],
  margen_load_controls_limit: ['status', 'ptr', 'i32', 'size'],
  margen_load_controls_cache: ['status', 'ptr', 'ptr'],
  margen_load_controls_record: ['status', 'ptr', 'ptr'],
  margen_load_controls_header: ['status', 'ptr', 'str', 'str'],
  margen_load_controls_hook: ['ptr', 'ptr'],
  margen_load_controls_log_count: ['size', 'ptr'],
  margen_load_controls_log_url: COPY_AT,
  margen_load_controls_log_kind: ['i32', 'ptr', 'size'],
  margen_load_controls_log_loaded: ['bool', 'ptr', 'size'],
  margen_load_controls_log_status: ['u16', 'ptr', 'size'],
  margen_load_controls_log_bytes: ['size', 'ptr', 'size'],
  margen_load_controls_log_from_cache: ['bool', 'ptr', 'size'],
  margen_load_controls_log_error_kind: ['i32', 'ptr', 'size'],
  margen_load_controls_log_message: COPY_AT,
  margen_load_cache_new: ['ptr', 'size'],
  margen_load_cache_release: ['void', 'ptr'],
  margen_load_cache_count: ['size', 'ptr'],
  margen_load_cache_clear: ['void', 'ptr'],
  margen_load_recording_new: ['ptr'],
  margen_load_recording_release: ['void', 'ptr'],
  margen_load_recording_count: ['size', 'ptr'],
  margen_load_recording_save: COPY,
  margen_load_recording_load: ['status', 'ref', 'size', 'ptr'],
  margen_load_recording_replay: ['ptr', 'ptr'],
});

const decoder = new TextDecoder();

/** What one of the library's copy functions gives: asks for the length, then copies. Null if there is nothing. */
function copied(copy, ...args) {
  const length = BigInt(copy(...args, NULL, 0));
  if (length === ABSENT) return null;
  if (length === 0n) return new Uint8Array(0);
  const made = memory(Number(length));
  copy(...args, made, Number(length));
  return made.bytes;
}

function textOf(copy, ...args) {
  const bytes = copied(copy, ...args);
  return bytes === null ? null : decoder.decode(bytes);
}

/** Bytes to pass to C, where an empty array has no address of its own. */
function bytesOf(bytes) {
  return bytes.byteLength === 0 ? NULL : new Memory(bytes);
}

function numberOf(names, value, what) {
  const found = names.indexOf(value);
  if (found < 0) throw new TypeError(`'${value}' is not a ${what}: use one of ${names.map((name) => `'${name}'`).join(', ')}`);
  return found;
}

/** The value of a `margen_load_limit`: `null` and `Infinity` turn it off. */
function limitValue(name, value) {
  if (value === null || value === Infinity) return ABSENT;
  if (typeof value !== 'number' || !(value >= 0)) throw new RangeError(`${name} must be zero or more, or null for no limit`);
  return BigInt(Math.round(value));
}

/** The limits that were given, as `[margen_load_limit, value]`. */
function limitsOf(limits) {
  return Object.entries(limits ?? {})
    .filter(([, value]) => value !== undefined)
    .map(([name, value]) => [numberOf(LIMITS, name, 'limit'), limitValue(name, value)]);
}

// ---------------------------------------------------------------------------------------------------------------------
// Objects of the library
// ---------------------------------------------------------------------------------------------------------------------

const kAddress = Symbol('margen.loader.address');
const collected = new FinalizationRegistry(({ release, address }) => _c[release](address));

/** An object of the library that JavaScript owns one reference to, released when the wrapper is collected. */
class Owned {
  constructor(address, release) {
    this[kAddress] = address;
    collected.register(this, { release, address });
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Hooks
// ---------------------------------------------------------------------------------------------------------------------

/** Why a request got no response. Throw it from a hook to end a load on purpose. */
class LoadError extends Error {
  /** `kind` is "network" (the default), "refused", "timeout", "limit-exceeded", "not-found" or "cancelled". */
  constructor(message = '', kind = 'network') {
    super(message);
    numberOf(ERRORS, kind, 'kind of load error');
    this.name = 'LoadError';
    this.kind = kind;
  }
}

/** What the page asks for, as a hook gets it. */
class LoadRequest {
  constructor(pointer) {
    /** The absolute address. */
    this.url = textOf(_c.margen_load_request_url, pointer);
    /** What it is for: "style", "font", "image", "object", "svg" or "other". */
    this.kind = KINDS[_c.margen_load_request_kind(pointer)];
    /** The Fetch mode: "no-cors", "cors" or "same-origin". */
    this.mode = MODES[_c.margen_load_request_mode(pointer)];
    this.method = textOf(_c.margen_load_request_method, pointer);
    /** The page's origin, or null if it is not known. */
    this.origin = textOf(_c.margen_load_request_origin, pointer);
    /** What the engine would send. */
    this.headers = new Headers();
    const count = Number(_c.margen_load_request_header_count(pointer));
    for (let i = 0; i < count; i++) {
      this.headers.append(textOf(_c.margen_load_request_header_name, pointer, i), textOf(_c.margen_load_request_header_value, pointer, i));
    }
    /** How many redirects led here. */
    this.redirects = _c.margen_load_request_redirects(pointer);
  }
}

/** The promises of windows that wait for an answer (`nextAnswer`). */
let waiting = [];

/** Wakes them: something was answered. */
function wake() {
  const woken = waiting;
  waiting = [];
  for (const { resolve, timer } of woken) {
    clearTimeout(timer);
    resolve();
  }
}

/**
 * A promise for the next time a hook answers, or for a moment later: the engine's time limits are checked when it is asked,
 * so a window asks again now and then.
 */
function nextAnswer() {
  const PATIENCE = 50;   // milliseconds
  return new Promise((resolve) => waiting.push({ resolve, timer: setTimeout(wake, PATIENCE) }));
}

/** The answering end of one request. The first answer counts; one that is collected unanswered ends as cancelled. */
class Reply {
  #address;
  static #dropped = new FinalizationRegistry((address) => _c.margen_load_reply_drop(address));

  constructor(address) {
    this.#address = address;
    Reply.#dropped.register(this, address, this);
  }

  #take() {
    const address = this.#address;
    this.#address = 0;
    if (address) Reply.#dropped.unregister(this);
    return address;
  }

  /** `body` is read from the response already, because reading takes a promise. */
  send(response, body) {
    const headers = [];
    response.headers.forEach((value, name) => headers.push([rt.str(name), rt.str(value)]));
    const url = response.url ? rt.str(response.url) : null;
    const address = this.#take();
    if (!address) return;
    const made = _c.margen_load_response_new(response.status);
    for (const [name, value] of headers) _c.margen_load_response_set_header(made, name, value);
    _c.margen_load_response_set_body(made, bytesOf(body), body.byteLength);
    if (url) _c.margen_load_response_set_url(made, url);
    _c.margen_load_reply_send(address, made);
    wake();
  }

  fail(error) {
    const kind = error instanceof LoadError ? error.kind : 'network';
    const message = rt.str(error instanceof Error ? error.message || error.name : String(error));
    const address = this.#take();
    if (!address) return;
    _c.margen_load_reply_fail(address, ERRORS.indexOf(kind), message);
    wake();
  }
}

/** Calls the program's hook, waits for its response and answers. Never throws, and never rejects. */
async function answer(hook, request, reply) {
  try {
    const response = await hook(request);
    if (typeof response?.status !== 'number' || typeof response.arrayBuffer !== 'function') {
      throw new TypeError('the load hook must return a Response, or a promise for one');
    }
    if (response.status < 100 || response.status > 599) throw new LoadError('the response is a network error');   // Response.error()
    // Not a view of the body's own buffer: a small array gets its address only once it stands on its own.
    reply.send(response, new Uint8Array(await response.arrayBuffer()));
  } catch (error) {
    reply.fail(error);
    // A LoadError is an answer, not a mistake, and is only given to the page.
    if (!(error instanceof LoadError)) rt.report(() => { throw error; });
  }
}

let invoke = null;
let calls = new Map();   // the program's hooks, by the number the library has for each

/** A load hook as the library holds it: what `Controls` and `Recording.replay()` give to `Load`. */
class Hook extends Owned {
  constructor(address) {
    super(address, 'margen_load_hook_release');
  }

  static of(value) {
    if (value instanceof Hook) return value;
    if (value instanceof Controls) return value.hook();
    if (typeof value !== 'function') throw new TypeError('a load hook is a function that takes a request and returns a Response, or a promise for one');
    rt.load();
    invoke ??= rt.trampoline(['ptr', 'ptr'], 'void', (id, [request, reply]) => {
      // The request is the library's, and is gone when this returns: it is read here, before anything waits.
      rt.report(() => { answer(calls.get(id), new LoadRequest(request), new Reply(reply)); });
    });
    const id = rt.register(value, () => calls.delete(id));
    calls.set(id, value);
    return new Hook(_c.margen_load_hook_new(invoke.ptr, id, rt.freeUserData.ptr));
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Rules, limits, caches and recordings
// ---------------------------------------------------------------------------------------------------------------------

/** Responses kept in memory, to share between windows: give it to the `Controls` of each. */
class Cache extends Owned {
  /** `maxBytes` bounds what it holds (0, the default, is no bound). */
  constructor(maxBytes = 0) {
    rt.load();
    super(_c.margen_load_cache_new(limitValue('maxBytes', maxBytes)), 'margen_load_cache_release');
  }

  /** How many responses it holds. */
  get size() {
    return Number(_c.margen_load_cache_count(this[kAddress]));
  }

  /** Forgets every response. */
  clear() {
    _c.margen_load_cache_clear(this[kAddress]);
  }
}

/**
 * Every answer of a run, to give again. Pass one to `new Controls(hook, { record })` while loading, `save()` it, and later
 * load the same page with `new Load(Recording.load(bytes).replay())`: no network, and the same layout each time.
 */
class Recording extends Owned {
  constructor(address = undefined) {
    rt.load();
    super(address ?? _c.margen_load_recording_new(), 'margen_load_recording_release');
  }

  /** Reads what `save()` returned. Throws for bytes that are not a recording. */
  static load(bytes) {
    rt.load();
    const copy = new Uint8Array(bytes);
    rt.check(_c.margen_load_recording_load(bytesOf(copy), copy.byteLength, rt.out.address));
    return new Recording(rt.out.ptr());
  }

  /** The recording as a `Uint8Array`, to keep in a file. */
  save() {
    return copied(_c.margen_load_recording_save, this[kAddress]);
  }

  /** A hook that answers from the recording alone. A request that is not in it fails as "not-found". */
  replay() {
    return new Hook(_c.margen_load_recording_replay(this[kAddress]));
  }

  /** How many answers it holds. */
  get size() {
    return Number(_c.margen_load_recording_count(this[kAddress]));
  }
}

/**
 * Rules, limits, a cache, a recording and a log around a hook:
 * `new Load(new Controls(hook, { deny: [{ host: '*.ads.example' }] }))`.
 */
class Controls extends Owned {
  #hook = null;

  /**
   * `allow` and `deny` are rules `{ scheme, host, url, kind }`: every part that is given must match, and `host` and `url`
   * may hold `*`. A request that a deny rule matches is refused, and when there are allow rules one of them must match.
   * Private and local addresses are refused unless `allowPrivateAddresses` is true. `limits` has `responseBytes`,
   * `totalBytes`, `requests`, `redirects`, `concurrent`, and `requestTimeout` and `pageTimeout` in milliseconds. `cache` is a
   * `Cache`, `record` a `Recording`, and `headers` are added to every request the hook sees.
   */
  constructor(hook, { allow = [], deny = [], allowPrivateAddresses = false, limits, cache, record, headers } = {}) {
    super(_c.margen_load_controls_new(Hook.of(hook)[kAddress]), 'margen_load_controls_release');
    const address = this[kAddress];
    const add = (add, { scheme, host, url, kind }) =>
      rt.check(add(address, rt.nullableStr(scheme), rt.nullableStr(host), rt.nullableStr(url), kind == null ? -1 : numberOf(KINDS, kind, 'request kind')));
    for (const rule of allow) add(_c.margen_load_controls_allow, rule);
    for (const rule of deny) add(_c.margen_load_controls_deny, rule);
    rt.check(_c.margen_load_controls_allow_private_addresses(address, Boolean(allowPrivateAddresses)));
    for (const [limit, value] of limitsOf(limits)) rt.check(_c.margen_load_controls_limit(address, limit, value));
    if (cache) rt.check(_c.margen_load_controls_cache(address, cache[kAddress]));
    if (record) rt.check(_c.margen_load_controls_record(address, record[kAddress]));
    for (const [name, value] of new Headers(headers)) rt.check(_c.margen_load_controls_header(address, rt.str(name), rt.str(value)));
  }

  /** The controls as a hook. `Load` and `Controls` take them as they are, so there is rarely a reason to call it. */
  hook() {
    this.#hook ??= new Hook(_c.margen_load_controls_hook(this[kAddress]));
    return this.#hook;
  }

  /** Every request so far, refused ones too, in the order they ended. */
  get log() {
    const address = this[kAddress];
    return Array.from({ length: Number(_c.margen_load_controls_log_count(address)) }, (_, i) => {
      const loaded = _c.margen_load_controls_log_loaded(address, i);
      return {
        url: textOf(_c.margen_load_controls_log_url, address, i),
        kind: KINDS[_c.margen_load_controls_log_kind(address, i)],
        loaded,
        status: _c.margen_load_controls_log_status(address, i),
        bytes: Number(_c.margen_load_controls_log_bytes(address, i)),
        fromCache: _c.margen_load_controls_log_from_cache(address, i),
        errorKind: loaded ? null : ERRORS[_c.margen_load_controls_log_error_kind(address, i)],
        message: textOf(_c.margen_load_controls_log_message, address, i) ?? '',
      };
    });
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The engine
// ---------------------------------------------------------------------------------------------------------------------

/** What the page refers to by URL: its style sheets, `@import`, fonts and images, from the loader crate. */
class Load extends Engine {
  static _value = 3;
  #hook;
  #settings;

  /**
   * `hook` takes a request (`url`, `kind`, `headers`, ...) and returns a `Response` or a promise for one; a `Controls`, or
   * the hook of a `Recording`, does as well. `await window.loaded()` loads. `cors` checks cross-origin fonts and CORS
   * requests as a browser does, and `csp` applies the document's Content-Security-Policy; both are on by default.
   * `limits` are those of `Controls`. Without them a page may use 32 MiB for one response and 256 MiB for all, 2000
   * requests, 20 redirects in a row, 30 seconds for one request and 120 for the page.
   */
  constructor(hook, { cors = true, csp = true, limits } = {}) {
    super();
    this.#hook = Hook.of(hook);
    this.#settings = { cors: Boolean(cors), csp: Boolean(csp), limits: limitsOf(limits) };
  }

  _fill(put) {
    put('load_hook', 'ptr', this.#hook[kAddress]);
    put('load_cors', 'bool', this.#settings.cors);
    put('load_csp', 'bool', this.#settings.csp);
    for (const [limit, value] of this.#settings.limits) put('load_limits', 'ptr', value, limit);
  }
}

module.exports = { Load, nextAnswer, api: { Cache, Controls, Load, LoadError, LoadRequest, Recording } };
