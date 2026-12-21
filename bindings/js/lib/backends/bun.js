'use strict';

/**
 * The Bun backend: `bun:ffi` calls the Margen shared library directly. There is no addon to compile, so a program that
 * uses it still works after `bun build --compile` (the library is a separate file, named by `MARGEN_LIBRARY` or
 * `margen.load(path)`).
 *
 * The generated `dom_ffi.js` lists every C function with the kinds of its parameters and result. This file turns that
 * list into calls: it converts JavaScript values to what the C ABI takes (docs/BINDINGS.md, sections 3 to 9), makes the
 * call, checks the status, and converts what comes back.
 *
 * Two things in the C ABI that `bun:ffi` cannot express are handled here:
 *
 *  - Strings are passed by value as a two-word struct, `margen_str { data, len }`. `bun:ffi` has no structs, so the two
 *    words are passed as two integer arguments, which is exactly how the platform calling conventions pass such a struct
 *    (System V x86-64 and AAPCS64: two registers, or two stack slots; the register that is left over when only one is
 *    free is skipped, see `physicalParameters`). Win64 passes it by reference to a copy instead, which is what is done
 *    there.
 *  - A function that returns a string returns the two-word struct `margen_string { data, len }`. `bun:ffi` can read one
 *    return register only, so the function is declared to return the address, and the length is read with
 *    `margen_last_string_length()`, which every function that returns a string by value sets (docs/BINDINGS.md,
 *    section 3). Strings written through a pointer (`margen_string*`) need neither.
 *
 * Wrappers own one reference to an engine object. Bun runs finalizers on the thread that owns the object, which is the
 * document thread, so a collected wrapper releases its reference directly (no `margen_release_later`).
 */

const { define } = require('./dom_ffi');

const IS_WINDOWS = process.platform === 'win32';
/** How many integer arguments the calling convention passes in registers. */
const INTEGER_REGISTERS = process.arch === 'arm64' ? 8 : 6;
/** Whether a struct that does not fit in the registers left leaves them for the arguments after it (System V does). */
const LEFTOVER_REGISTERS_STAY_FREE = process.arch !== 'arm64' && !IS_WINDOWS;

const encoder = new TextEncoder();
const decoder = new TextDecoder('utf-8', { fatal: false });

/** An address for the empty string: `NULL` means null, so an empty string needs a real address. */
const EMPTY = new Uint8Array(8);

/**
 * Loads the library and returns the backend's functions. `file` names the shared library; without it `MARGEN_LIBRARY`
 * is used, then `libmargen` through the system's usual search.
 */
function load(file) {
  const ffi = require('bun:ffi');
  const state = { symbols: null, errorFactory: null, nextCallback: 1, callbacks: new Map() };
  const wanted = [];   // [name, { args, returns }] of every C function that will be called
  const wantedNames = new Set();
  const want = (name, args, returns) => {
    if (!wantedNames.has(name)) {
      wantedNames.add(name);
      wanted.push([name, { args, returns }]);
    }
  };

  const pointerOf = (view) => ffi.ptr(view);

  // -------------------------------------------------------------------------------------------------------------------
  // Strings
  // -------------------------------------------------------------------------------------------------------------------

  /** DOMString conversion: any value becomes text, as in a browser; a Symbol is a TypeError. */
  function toText(value) {
    if (typeof value === 'symbol') throw new TypeError('Cannot convert a Symbol value to a string');
    return String(value);
  }

  /** The UTF-8 bytes of a JavaScript string (a lone surrogate becomes U+FFFD) and where to find them. */
  function encode(value) {
    const bytes = encoder.encode(toText(value));
    return bytes.length === 0 ? { bytes: EMPTY, length: 0 } : { bytes, length: bytes.length };
  }

  /** Reads an owned string (`data` and `len`, as numbers); null when `data` is 0. Does not free it. */
  function readString(data, length) {
    if (!data) return null;
    return length === 0 ? '' : decoder.decode(new Uint8Array(ffi.toArrayBuffer(data, 0, length)));
  }

  // -------------------------------------------------------------------------------------------------------------------
  // How the parameters are passed: one logical parameter becomes one or two physical arguments
  // -------------------------------------------------------------------------------------------------------------------

  /**
   * Works out the physical arguments of a function: what `bun:ffi` is told, and for each logical parameter how many
   * physical ones it takes. A two-word struct (`str`, `nstr`, `slice`, `rawstr`) is two integer arguments, except that
   * when the registers left cannot hold both words the struct goes on the stack as a whole: the word that would have
   * used the last register is replaced by a padding argument, so that both words land on the stack.
   */
  function physicalParameters(name, kinds) {
    const types = [];
    const plan = [];
    let registers = INTEGER_REGISTERS;
    let stackedStruct = false;
    for (const kind of kinds) {
      const struct = kind === 'str' || kind === 'nstr' || kind === 'slice' || kind === 'rawstr';
      if (!struct) {
        if (stackedStruct && LEFTOVER_REGISTERS_STAY_FREE) {
          throw new Error(`${name}: an argument after a string that went on the stack would use a register the stack-passed struct skipped; this signature is not supported`);
        }
        const type = kind === 'bool' ? 'bool' : kind === 'u32' ? 'u32' : 'ptr';
        types.push(type);
        registers = Math.max(0, registers - 1);
        plan.push({ kind, padded: false });
      } else if (IS_WINDOWS) {
        types.push('ptr');
        plan.push({ kind, padded: false });
      } else if (registers >= 2) {
        types.push('ptr', 'u64');
        registers -= 2;
        plan.push({ kind, padded: false });
      } else {
        const padded = registers === 1;
        if (padded) types.push('u64');
        types.push('ptr', 'u64');
        stackedStruct = true;
        registers = 0;
        plan.push({ kind, padded });
      }
    }
    return { types, plan };
  }

  /** Appends the physical arguments of a two-word struct `(data, length)`. */
  function pushStruct(args, keep, entry, data, length) {
    if (IS_WINDOWS) {
      const copy = new BigUint64Array(2);
      copy[0] = BigInt(data);
      copy[1] = BigInt(length);
      keep.push(copy);
      args.push(pointerOf(copy));
      return;
    }
    if (entry.padded) args.push(0);
    args.push(data, length);
  }

  // -------------------------------------------------------------------------------------------------------------------
  // Dictionaries and unions (docs/BINDINGS.md, sections 5 and 7)
  // -------------------------------------------------------------------------------------------------------------------

  /**
   * A dictionary is a C struct that starts with its own size (a `size_t`), then holds `bool` members in the order of the
   * header, a `has_` flag before each member that has no default. Members the caller leaves out keep the IDL default,
   * which the library writes with its `_default` function.
   */
  function dictionary(fill, members) {
    want(fill, ['ptr'], 'void');
    const layout = [];
    for (const member of members) {
      if (member.flag) layout.push(member.flag);
      layout.push(member.member);
    }
    const size = Math.ceil((8 + layout.length) / 8) * 8;
    return {
      kind: 'dict',
      /** Fills a struct from a plain object; null for `undefined` or `null`, which the C ABI spells NULL. */
      encode(value, keep) {
        if (value === null || value === undefined) return 0;
        const struct = new Uint8Array(size);
        keep.push(struct);
        state.symbols[fill](pointerOf(struct));
        for (const member of members) {
          const given = value[member.name];
          if (given === undefined) continue;
          if (member.flag) struct[8 + layout.indexOf(member.flag)] = 1;
          struct[8 + layout.indexOf(member.member)] = given ? 1 : 0;
        }
        return pointerOf(struct);
      },
    };
  }

  /** A union is `{ tag, value }`: a 4-byte tag, then (at offset 8) a bool or the address of a dictionary. */
  function union(name, members) {
    const expected = members.map((member) => (member.kind === 'bool' ? 'boolean' : member.interface)).join(', ');
    return {
      kind: 'union',
      encode(value, keep) {
        if (value === null || value === undefined) return 0;
        const struct = new DataView(new ArrayBuffer(16));
        keep.push(struct.buffer);
        const wanted = typeof value === 'boolean' ? 'bool' : typeof value === 'object' ? 'dict' : null;
        const member = members.find((candidate) => candidate.kind === wanted);
        if (!member) throw new TypeError(`expected one of ${expected} for ${name}`);
        struct.setInt32(0, member.tag, true);
        if (member.kind === 'bool') {
          struct.setUint8(8, value ? 1 : 0);
        } else {
          struct.setBigUint64(8, BigInt(member.dictionary.encode(value, keep)), true);
        }
        return pointerOf(struct.buffer);
      },
    };
  }

  // -------------------------------------------------------------------------------------------------------------------
  // Handles
  // -------------------------------------------------------------------------------------------------------------------

  const releaseCollected = new FinalizationRegistry(({ address, release }) => {
    try {
      state.symbols[release](address);
    } catch {
      // A finalizer must not throw; the object stays alive, which the leak counters of the tests would show.
    }
  });

  /** One wrapper-owned reference: the address of the engine object, released when the handle is collected. */
  function wrap(address, release) {
    if (!address) return null;
    const handle = { ptr: Number(address) };
    releaseCollected.register(handle, { address: handle.ptr, release });
    return handle;
  }

  // -------------------------------------------------------------------------------------------------------------------
  // Calls
  // -------------------------------------------------------------------------------------------------------------------

  /** What the call returns, read from the return value or from the out buffer. */
  function resultReader(kind) {
    if (kind === 'bool') return { out: (view) => view.bytes[0] !== 0 };
    if (kind === 'u32') return { out: (view) => view.words32[0] };
    if (kind === 'string' || kind === 'nstring') {
      return {
        out: (view) => takeString(Number(view.words64[0]), Number(view.words64[1]), kind === 'nstring'),
      };
    }
    if (kind.startsWith('handle:')) {
      const release = kind.slice('handle:'.length);
      want(release, ['ptr'], 'void');
      return { out: (view) => wrap(view.words64[0], release) };
    }
    throw new Error(`unknown result kind ${kind}`);
  }

  /** Converts an owned string to JavaScript and gives it back to the library. */
  function takeString(data, length, nullable) {
    if (!data) return nullable ? null : '';
    const text = readString(data, length);
    state.freeString(data, length);
    return text;
  }

  /** The type `bun:ffi` returns a value of this kind as. */
  function returnType(kind) {
    if (kind === 'bool') return 'bool';
    if (kind === 'u32') return 'u32';
    return 'ptr';
  }

  function encoderOf(kind) {
    switch (kind) {
      case 'handle':
        return (args, keep, entry, value) => args.push(value === null || value === undefined ? 0 : value.ptr);
      case 'bool':
        return (args, keep, entry, value) => args.push(Boolean(value));
      case 'u32':
        return (args, keep, entry, value) => args.push(value >>> 0);
      case 'str':
        return (args, keep, entry, value) => {
          const { bytes, length } = encode(value);
          keep.push(bytes);
          pushStruct(args, keep, entry, pointerOf(bytes), length);
        };
      case 'nstr':
        return (args, keep, entry, value) => {
          if (value === null || value === undefined) return pushStruct(args, keep, entry, 0, 0);
          const { bytes, length } = encode(value);
          keep.push(bytes);
          return pushStruct(args, keep, entry, pointerOf(bytes), length);
        };
      case 'slice':
        return (args, keep, entry, value) => {
          const items = [...value].map(encode);
          // An array of `margen_str { data, len }`; an empty one still needs an address.
          const array = new BigUint64Array(Math.max(2, items.length * 2));
          items.forEach((item, index) => {
            keep.push(item.bytes);
            array[2 * index] = BigInt(pointerOf(item.bytes));
            array[2 * index + 1] = BigInt(item.length);
          });
          keep.push(array);
          pushStruct(args, keep, entry, pointerOf(array), items.length);
        };
      case 'rawstr':
        return (args, keep, entry, value) => pushStruct(args, keep, entry, value[0], value[1]);
      default:
        if (kind && typeof kind.encode === 'function') {
          return (args, keep, entry, value) => args.push(kind.encode(value, keep));
        }
        throw new Error(`unknown parameter kind ${JSON.stringify(kind)}`);
    }
  }

  const scratch = (() => {
    // A buffer for what a function writes through its last argument, with the views the readers use.
    const make = () => {
      const buffer = new ArrayBuffer(16);
      return { buffer, bytes: new Uint8Array(buffer), words32: new Uint32Array(buffer), words64: new BigUint64Array(buffer) };
    };
    return make;
  })();

  /**
   * `bind(name, parameters, result)`: the JavaScript function for one C function. The function takes the logical
   * parameters and returns what `result` says (see dom_ffi.js).
   */
  function bind(name, parameters, result) {
    const kinds = result.status && result.out ? [...parameters, 'out'] : parameters;
    const physical = physicalParameters(name, kinds.map((kind) => (kind === 'out' ? 'ptr' : kind)));
    const encoders = parameters.map(encoderOf);
    const hasOut = result.status && result.out;
    const reader = hasOut ? resultReader(result.out) : null;
    const returns = result.status ? 'i32' : result.returns ? returnType(result.returns) : 'void';
    const returnsString = !result.status && (result.returns === 'string' || result.returns === 'nstring');
    const returnsHandle = !result.status && result.returns && result.returns.startsWith('handle:');
    const returnsPlain = !result.status && (result.returns === 'bool' || result.returns === 'u32');
    want(name, physical.types, returns);
    const releaseOfHandle = returnsHandle ? result.returns.slice('handle:'.length) : null;
    if (releaseOfHandle) want(releaseOfHandle, ['ptr'], 'void');

    return function call(...values) {
      const args = [];
      const keep = [];
      for (let index = 0; index < encoders.length; index++) {
        encoders[index](args, keep, physical.plan[index], values[index]);
      }
      let view = null;
      if (hasOut) {
        view = scratch();
        keep.push(view.buffer);
        args.push(pointerOf(view.buffer));
      }
      const returned = state.symbols[name](...args);
      keep.length = 0;   // the buffers must stay alive until the call has returned
      if (result.status) {
        if (returned !== 0) throw lastError();
        return hasOut ? reader.out(view) : undefined;
      }
      if (returnsString) return takeString(Number(returned) || 0, returned ? state.lastStringLength() : 0, result.returns === 'nstring');
      if (returnsHandle) return wrap(returned, releaseOfHandle);
      if (returnsPlain) return returned;
      return undefined;
    };
  }

  /** The error for the failing call just made on this thread. */
  function lastError() {
    const code = state.symbols.margen_last_error_code();
    const name = takeByValue(state.symbols.margen_last_error_name());
    const message = takeByValue(state.symbols.margen_last_error_message());
    return state.errorFactory ? state.errorFactory(code, name, message) : new Error(`${name}: ${message}`);
  }

  /**
   * Reads and frees a string a function returned by value, which `bun:ffi` hands over as an address only. This is used for
   * the last error's name and message, which come from the runtime library itself, where the length is not recorded; the
   * ABI promises every owned string is NUL terminated (docs/BINDINGS.md, section 3), and an error name or message has no
   * NUL inside, so the end of the text is the first NUL.
   */
  function takeByValue(address) {
    const data = Number(address) || 0;
    if (!data) return '';
    let length = 0;
    while (ffi.read.u8(data, length) !== 0) length += 1;
    return takeString(data, length, false);
  }

  // -------------------------------------------------------------------------------------------------------------------
  // Callbacks (docs/BINDINGS.md, section 8)
  // -------------------------------------------------------------------------------------------------------------------

  /**
   * The constructor of a callback interface (`margen_event_listener_new`): the library gets the address of one shared
   * trampoline, a number that names the JavaScript function (user data), and the function that forgets it. Arguments
   * the library lends to the callback are retained, so the JavaScript objects own a reference of their own.
   */
  function callback(name, release, parameterTypes) {
    want(name, ['ptr', 'ptr', 'ptr'], 'ptr');
    want(release, ['ptr'], 'void');
    for (const c of parameterTypes) {
      want(`${c}_retain`, ['ptr'], 'ptr');
      want(`${c}_release`, ['ptr'], 'void');
    }
    let trampoline = null;
    return (fn) => {
      if (!trampoline) {
        trampoline = new ffi.JSCallback(
          (userData, ...borrowed) => {
            const target = state.callbacks.get(Number(userData));
            if (!target) return;
            target(...borrowed.map((address, index) => {
              const c = parameterTypes[index];
              return wrap(state.symbols[`${c}_retain`](address), `${c}_release`);
            }));
          },
          { args: ['ptr', ...parameterTypes.map(() => 'ptr')], returns: 'void' },
        );
        state.keepAlive.push(trampoline);
      }
      const id = state.nextCallback++;
      state.callbacks.set(id, fn);
      return wrap(state.symbols[name](trampoline.ptr, id, state.freeUserData.ptr), release);
    };
  }

  /** `margen_node_downcast`: the same object as a more derived interface, with a reference of its own, or null. */
  function downcast(name, ownRetain, release) {
    want(name, ['ptr'], 'ptr');
    want(ownRetain, ['ptr'], 'ptr');
    want(release, ['ptr'], 'void');
    return (other) => {
      const cast = state.symbols[name](other.ptr);
      return cast ? wrap(state.symbols[ownRetain](cast), release) : null;
    };
  }

  // -------------------------------------------------------------------------------------------------------------------
  // Putting it together
  // -------------------------------------------------------------------------------------------------------------------

  state.keepAlive = [];
  const functions = define({ bind, callback, downcast, dictionary, union });

  // The runtime functions that every group uses.
  want('margen_abi_version', [], 'i32');
  want('margen_last_error_code', [], 'i32');
  want('margen_last_error_name', [], 'ptr');
  want('margen_last_error_message', [], 'ptr');
  want('margen_last_string_length', [], 'u64');
  want('margen_drain_release_queue', [], 'void');
  const freeStringArgs = physicalParameters('margen_string_free', ['rawstr']);
  want('margen_string_free', freeStringArgs.types, 'void');

  const library = file || process.env.MARGEN_LIBRARY || `libmargen.${ffi.suffix}`;
  const spec = {};
  for (const [name, { args, returns }] of wanted) spec[name] = { args, returns };
  let opened;
  try {
    opened = ffi.dlopen(library, spec);
  } catch (error) {
    throw new Error(
      `the Margen library could not be loaded from ${library}: ${error.message}. Set MARGEN_LIBRARY to its path, or call ` +
        'margen.load(path)',
    );
  }
  state.symbols = opened.symbols;
  state.lastStringLength = () => Number(state.symbols.margen_last_string_length());
  state.freeString = (data, length) => {
    const args = [];
    pushStruct(args, [], freeStringArgs.plan[0], data, length);
    state.symbols.margen_string_free(...args);
  };
  state.freeUserData = new ffi.JSCallback(
    (userData) => {
      state.callbacks.delete(Number(userData));
    },
    { args: ['ptr'], returns: 'void' },
  );
  state.keepAlive.push(state.freeUserData, opened);

  return {
    ...functions,
    abiVersion: () => state.symbols.margen_abi_version(),
    setErrorFactory(factory) {
      state.errorFactory = factory;
    },
    sameObject: (a, b) => a.ptr === b.ptr,
    drainReleaseQueue: () => state.symbols.margen_drain_release_queue(),
  };
}

module.exports = { name: 'bun', load };
