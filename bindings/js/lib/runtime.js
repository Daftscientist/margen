'use strict';

/**
 * The runtime layer under the generated modules: loading the library through a backend, and the base class of every
 * interface wrapper. Nothing here is specific to one interface or one backend. It implements, for JavaScript, the rules of
 * docs/BINDINGS.md: every handle owns one reference and releases it once (section 2); a failing call throws (section
 * 9); a callback is a function the engine calls back (section 8); a call is handed to the engine's thread and
 * the callback it causes runs on the calling JavaScript thread (section 18). Strings, numbers and the C calls themselves are in the backend (backends/node.js with
 * addon/node_runtime.c, or backends/bun.js).
 *
 * The generated modules (`dom.js`, ...) import from here; application code does not.
 */

const { errorFor } = require('./errors');
const { chooseBackend } = require('./backends');

/** The ABI version these bindings were written for. The library's `margen_abi_version()` must equal it. */
const ABI_VERSION = 1;

/** The key under which a wrapper keeps its handle (what the backend gives for one reference to an engine object). */
const kHandle = Symbol('margen.handle');

/** Proves that a wrapper is made by this package: public code cannot call the base constructor. */
const TOKEN = Symbol('margen.token');

let loaded = null;
let backendName = null;

/**
 * Loads the library through the backend that suits the JavaScript runtime and checks the ABI version. Called for you on
 * first use.
 *
 * Two backends give the same classes: under Bun, `bun:ffi` calls the C ABI directly (no compiled addon, so it works in
 * a `bun build --compile` executable); under Node, a Node-API addon does. `MARGEN_BACKEND=bun` or `MARGEN_BACKEND=node`
 * chooses one by hand. See backends/index.js.
 *
 * Every JavaScript thread, the main one or a worker, loads the package for itself and uses documents of its own; a
 * document cannot be passed from one to another. The engine runs on a thread of its own, which each call is handed to
 * (docs/BINDINGS.md, section 18). `file` names what the backend loads: the addon (`margen.node`) for Node, the shared
 * library for Bun. Without it the environment variable `MARGEN_NODE_ADDON` (Node) or `MARGEN_LIBRARY` (Bun) is used.
 * Calling `load` again on the same thread returns the same object.
 */
function load(file) {
  if (loaded) return loaded;
  const chosen = chooseBackend();
  const native = chosen.load(file);
  if (native.abiVersion() !== ABI_VERSION) {
    throw new Error(`the Margen library has ABI version ${native.abiVersion()}, these bindings need ${ABI_VERSION}`);
  }
  native.setErrorFactory(errorFor);
  backendName = chosen.name;
  loaded = native;
  return native;
}

/** Which backend is in use, `'bun'` or `'node'`; loads the library if that has not happened yet. */
function backend() {
  load();
  return backendName;
}

/**
 * The backend's functions, looked up on first use, so that `require('margen')` works before a library is available,
 * for example while building documentation.
 */
const native = new Proxy(Object.create(null), {
  get(_, name) {
    return (loaded || load())[name];
  },
});

/**
 * Base class of every interface wrapper: owns one reference to a Margen object.
 *
 * Subclasses are generated, one per interface. JavaScript's inheritance mirrors the IDL's: an `Element` is a `Node` is
 * an `EventTarget`, and since every handle of one object holds the same address (docs/BINDINGS.md, section 12) an
 * `Element` can be passed anywhere a `Node` is expected without conversion.
 *
 * The reference is dropped when the wrapper is garbage collected (the backend's finalizer).
 */
class Handle {
  constructor(token, handle) {
    if (token !== TOKEN) {
      throw new TypeError(`${new.target.name} cannot be created directly; get one from the API that returns it`);
    }
    this[kHandle] = handle;
  }

  /** Takes over one reference. A null handle stays null. Called with the class that the handle should be. */
  static _wrap(handle) {
    if (handle === null || handle === undefined) return null;
    const wrapper = Object.create(this.prototype);
    wrapper[kHandle] = handle;
    return wrapper;
  }

  /** Whether another wrapper names the same engine object. Two wrappers of one object are not `===`. */
  equals(other) {
    return other instanceof Handle && native.sameObject(this[kHandle], other[kHandle]);
  }
}

/**
 * The handle of an argument, after checking it is an instance of `Class` (a web API throws a TypeError for an argument
 * of the wrong type). Where a callback interface is expected, a plain function is accepted and wrapped.
 */
function handleOf(value, Class, name) {
  if (typeof value === 'function' && typeof Class.fromCallback === 'function') value = Class.fromCallback(value);
  if (!(value instanceof Class)) {
    throw new TypeError(`${name} is not a ${Class.name}`);
  }
  return value[kHandle];
}

/** Like handleOf, but null and undefined are passed on as null. */
function handleOrNull(value, Class, name) {
  return value === null || value === undefined ? null : handleOf(value, Class, name);
}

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
 * threw), so that promises, timers and I/O that are waiting get their turn before it. Every generated operation has an
 * `...Async` variant that is this around the call, and `runAsync(() => { ...many calls... })` runs several in one turn.
 *
 * Calls started this way run one at a time, in the order they were started, and the calls that were waiting for a turn
 * run together in it. The call itself still occupies the JavaScript thread while the engine works: it is handed to the
 * engine's thread and waited for, a few microseconds, so what the promise buys today is the event loop's turn-taking and
 * the ordering, not parallel work (docs/STUBS.md, "Threads and concurrency").
 *
 * @template T
 * @param {() => T} call
 * @returns {Promise<T>}
 */
function runAsync(call) {
  if (typeof call !== 'function') throw new TypeError('call must be a function');
  load();
  return new Promise((resolve, reject) => {
    if (waitingCalls.length === 0) setImmediate(runWaitingCalls);
    waitingCalls.push({ call, resolve, reject });
  });
}

const defaultCallbackErrorHandler = (error) => console.error('Uncaught exception in a Margen callback:', error);
let reportCallbackError = defaultCallbackErrorHandler;

/**
 * Chooses where exceptions thrown by callbacks go. The default is `console.error`; call without an argument to go back
 * to it.
 */
function setCallbackErrorHandler(handler = defaultCallbackErrorHandler) {
  if (typeof handler !== 'function') throw new TypeError('handler must be a function');
  reportCallbackError = handler;
}

/**
 * Makes a function safe to call from the engine. An exception must not unwind into the engine. As on the web, where
 * an exception in a listener is reported and the other listeners still run, it is reported here and dispatch goes on.
 */
function guardCallback(callback) {
  return (...args) => {
    try {
      callback(...args);
    } catch (error) {
      reportCallbackError(error);
    }
  };
}

/** Runs the releases that `margen_release_later` queued (a binding never queues one itself: a collected wrapper
 * releases at once, through the hand-over). Any thread may call it. */
function drainReleaseQueue() {
  native.drainReleaseQueue();
}

module.exports = {
  ABI_VERSION,
  kHandle,
  TOKEN,
  load,
  backend,
  native,
  Handle,
  handleOf,
  handleOrNull,
  guardCallback,
  runAsync,
  setCallbackErrorHandler,
  drainReleaseQueue,
};
