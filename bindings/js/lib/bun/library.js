'use strict';

/**
 * The C functions of libmargen for Bun, called directly through `bun:ffi`: nothing is compiled ahead of time, so a program
 * that uses the package still works after `bun build --compile` (the library is a separate file, named by
 * `MARGEN_LIBRARY` or `margen.load(path)`).
 *
 * The generated `abi.js` lists every function with the kinds of its result and parameters. This file turns a line of it
 * into a JavaScript function the first time it is used, and owns everything about native memory: how each kind of value
 * is passed, and how what comes back is read.
 *
 * `bun:ffi` passes numbers and addresses only. The C ABI also passes small structs by value (a string is
 * `margen_str { data, len }`), so a struct is passed the way the platform's calling convention passes it, spelled out as
 * numbers (`placeArguments`). Three kinds of result need help too:
 *
 *  - A string comes back as the struct `margen_string { data, len }` in two registers, of which `bun:ffi` reads one. The
 *    length is read with `margen_last_string_length()`, which every function that returns a string sets
 *    (docs/BINDINGS.md, section 3).
 *  - An optional number (`margen_optional_u32`) fits in one register and is taken apart here.
 *  - A list or a union returned by value (three functions) has neither help: a few lines of C, compiled in memory by the
 *    C compiler inside Bun, put the result where JavaScript can read it (`returnThroughMemory`).
 *
 * Kinds of parameters: `ptr` (a handle's address), `ref` (a `Memory`, by address, or null), `bool`, `u16`, `u32`, `i32`,
 * `f64`, `str` and `slice` (a `Memory`'s address and a length, two words by value), `optional_u32` and `optional_bool`
 * (as `runtime.js` packs them), `optional_f64` (a `Memory`, by value), and the name of a struct in `STRUCTS` (a `Memory`, by value).
 *
 * Kinds of results: `void`, `status`, the plain kinds above, `ptr` (null for none), `string` (null for none),
 * `optional_u32`, `array` (`[items, length]`) and the name of a union (a `DataView`).
 */

const { prebuilt } = require('../prebuilt');
const { STRUCTS } = require('./abi');
const { layoutOf } = require('./layout');

const IS_WINDOWS = process.platform === 'win32';
const IS_ARM64 = process.arch === 'arm64';

/**
 * The `bun:ffi` type of every address passed to the library: handles, string data and buffers. Not `ptr`: Bun reads a
 * `ptr` argument as a JavaScript number that is stored as a double, and an address below 2^31 (the engine's allocator
 * hands those out) is stored as an integer, which `ptr` misreads. `u64` reads either, and is passed in the same register.
 */
const ADDRESS = 'u64';

/** The `bun:ffi` type of each plain kind, as a parameter and as a result. */
const PLAIN = { ptr: ADDRESS, bool: 'bool', i16: 'i16', u16: 'u16', i32: 'i32', u32: 'u32', f64: 'f64', size: 'u64' };
const RETURNED = { ...PLAIN, ptr: 'ptr', void: 'void', status: 'i32', string: 'ptr', optional_u32: 'u64' };

const encoder = new TextEncoder();
const decoder = new TextDecoder('utf-8', { fatal: false });

let ffi = null;
let file = null;           // the library's file name, once it is loaded
const opened = [];         // what dlopen returned: the functions live as long as these do

/** The runtime functions every module uses, which are not in the generated list. */
let core = null;

// ---------------------------------------------------------------------------------------------------------------------
// Memory
// ---------------------------------------------------------------------------------------------------------------------

/**
 * Bytes of ours that a call reads or writes. `address` is passed to C; the object must be reachable until the call has
 * returned, which the generated functions see to. `keep` holds the memory these bytes point to. `length` is what goes
 * with the address where the two are passed together: a string's bytes, a list's items.
 */
class Memory {
  constructor(bytes, length = bytes.byteLength, keep = null) {
    this.bytes = bytes;
    this.address = ffi.ptr(bytes);
    this.length = length;
    this.keep = keep;
  }

  /** To read and write members. Only for what `memory` made. */
  get view() {
    return new DataView(this.bytes.buffer, this.bytes.byteOffset, this.bytes.byteLength);
  }

  /** The words of a struct that is passed by value. */
  word(index) {
    return this.view.getBigUint64(index * 8, true);
  }

  /** The same word as a double. */
  double(index) {
    return this.view.getFloat64(index * 8, true);
  }
}

/** What null is where a `Memory` is expected. */
const NULL = { address: 0, length: 0 };

/** An address for the empty string and the empty list: NULL would mean null. */
let empty = null;

/**
 * Zeroed memory to write a struct into, or for C to write into. On an ArrayBuffer from the start: JavaScriptCore keeps a
 * small typed array elsewhere until someone asks for its `buffer`, and then moves the bytes, away from the address that
 * was taken.
 */
function memory(size) {
  return new Memory(new Uint8Array(new ArrayBuffer(size)));
}

/** The UTF-8 bytes of a string (a lone surrogate becomes U+FFFD, as in the engine). */
function encodeText(text) {
  const bytes = encoder.encode(text);
  return bytes.length === 0 ? empty : new Memory(bytes);
}

/**
 * A copy of `length` bytes at a native address. Bun's own readers (`toArrayBuffer`, `read`) misread an address that
 * JavaScript stores as an integer (see ADDRESS), which one read out of memory can be; `memmove` gets it as an argument.
 */
function copyOf(address, length) {
  const bytes = new Uint8Array(length);
  if (length > 0) core.memmove(ffi.ptr(bytes), address, length);
  return bytes;
}

/** The address of the memory that a view shows. */
function addressOfView(view) {
  return ffi.ptr(view);
}

/** The text of an owned string at `address`, which is given back to the library. */
function takeText(address, length) {
  if (length === 0) {
    core.copyAndFree(address, 0, empty.address);
    return '';
  }
  const bytes = new Uint8Array(length);
  core.copyAndFree(address, length, ffi.ptr(bytes));
  return decoder.decode(bytes);
}

/** The addresses in a native array of pointers. */
function pointersAt(items, length) {
  const words = new BigUint64Array(copyOf(items, length * 8).buffer);
  return Array.from(words, Number);
}

/** The strings of an owned `margen_string_array`, which is given back to the library. */
function takeTexts([items, length]) {
  const words = new BigUint64Array(copyOf(items, length * 16).buffer);
  const texts = [];
  for (let i = 0; i < length; i++) texts.push(decoder.decode(copyOf(words[2 * i], Number(words[2 * i + 1]))));
  core.freeStrings(items, length);
  return texts;
}

/**
 * Where a function writes its result when it returns a status. One place is enough: the library writes a result last,
 * after every callback of the call has run, and the generated code reads it at once.
 */
class Result {
  constructor() {
    this.memory = memory(256);   // the largest dictionary that a member returns fits
    this.address = this.memory.address;
    this.data = this.memory.view;
  }

  bool() { return this.data.getUint8(0) !== 0; }
  i16() { return this.data.getInt16(0, true); }
  u16() { return this.data.getUint16(0, true); }
  i32() { return this.data.getInt32(0, true); }
  u32() { return this.data.getUint32(0, true); }
  f64() { return this.data.getFloat64(0, true); }
  optionalF64() { return this.bool() ? this.data.getFloat64(8, true) : null; }
  ptr() { return Number(this.data.getBigUint64(0, true)) || null; }
  array() { return [Number(this.data.getBigUint64(0, true)), Number(this.data.getBigUint64(8, true))]; }
  view() { return this.data; }

  string() {
    const [address, length] = this.array();
    return address ? takeText(address, length) : null;
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Calls
// ---------------------------------------------------------------------------------------------------------------------

/** How many words a struct of this kind is, or 0 for a plain value. */
function wordsOf(kind) {
  if (kind === 'str' || kind === 'slice' || kind === 'optional_f64') return 2;
  if (kind in PLAIN || kind === 'ref' || kind.startsWith('optional_')) return 0;
  const layout = layoutOf(kind);
  if (layout.size <= 16 && layout.hasFloat) throw new Error(`${kind}: a small struct with a double is not supported`);
  return Math.ceil(layout.size / 8);
}

/**
 * Where the C calling convention puts each argument, as the list of numbers to give `bun:ffi`: `{ type, value }`, with the
 * JavaScript expression of each value (`a0`, `a1`, ... are the parameters).
 *
 *  - System V (x86-64): a struct of two words takes two integer registers, or goes on the stack whole when fewer than two
 *    of the six are left; a larger one always goes on the stack. Arguments after it still get the registers that are left.
 *    `bun:ffi` fills the registers first, so the registers' values come first, padded to six when anything is on the stack.
 *  - AArch64: the same with eight registers, but once something does not fit, everything after goes on the stack, and a
 *    struct larger than two words is passed as the address of a copy.
 *  - Windows x64: every struct larger than a word is passed as the address of a copy.
 *  - `margen_optional_f64` (a flag, then a double) is a struct of two words, but System V passes each word in the kind of
 *    register that fits it: the flag in an integer register and the double in one of the eight for doubles.
 *
 * Doubles have registers of their own (on Windows their place in the list matters, so the order is kept there).
 */
function placeArguments(kinds) {
  const registers = [];
  const stack = [];
  const doubles = [];
  const available = IS_ARM64 ? 8 : 6;
  let full = false;
  const inOrder = [];
  const place = (words) => {
    inOrder.push(...words);
    if (words.length === 1 && words[0].type === 'f64') {
      doubles.push(...words);
    } else if (!full && registers.length + words.length <= available) {
      registers.push(...words);
    } else {
      stack.push(...words);
      full = full || IS_ARM64;
    }
  };
  kinds.forEach((kind, index) => {
    const name = `a${index}`;
    const words = wordsOf(kind);
    if (kind === 'str' || kind === 'slice') {
      if (IS_WINDOWS) place([{ type: ADDRESS, value: `copyOfPair(${name})` }]);
      else place([{ type: ADDRESS, value: `${name}.address` }, { type: 'u64', value: `${name}.length` }]);
    } else if (kind === 'optional_f64' && !IS_WINDOWS && !IS_ARM64) {
      if (registers.length >= available || doubles.length >= 8) throw new Error('an optional double on the stack is not supported');
      registers.push({ type: 'u64', value: `${name}.word(0)` });
      doubles.push({ type: 'f64', value: `${name}.double(1)` });
    } else if (kind === 'ref') {
      place([{ type: ADDRESS, value: `${name}.address` }]);
    } else if (words === 0) {
      place([{ type: PLAIN[kind] ?? 'u64', value: name }]);
    } else if (words > 2 && !IS_ARM64 && !IS_WINDOWS) {
      const all = Array.from({ length: words }, (_, i) => ({ type: 'u64', value: `${name}.word(${i})` }));
      inOrder.push(...all);
      stack.push(...all);
    } else if (words > 2 || (words === 2 && IS_WINDOWS)) {
      place([{ type: ADDRESS, value: `${name}.address` }]);
    } else {
      place(Array.from({ length: words }, (_, i) => ({ type: 'u64', value: `${name}.word(${i})` })));
    }
  });
  if (IS_WINDOWS) return inOrder;
  while (stack.length > 0 && registers.length < available) registers.push({ type: 'u64', value: '0' });
  return [...registers, ...stack, ...doubles];
}

/** On Windows a string is passed as the address of its two words. */
function copyOfPair(pair) {
  const words = new BigUint64Array(2);
  words[0] = BigInt(pair.address);
  words[1] = BigInt(pair.length);
  pair.keep = [pair.keep, words];
  return ffi.ptr(words);
}

function open(name, args, returns) {
  const library = ffi.dlopen(file, { [name]: { args, returns } });
  opened.push(library);
  return library.symbols[name];
}

/** Makes the JavaScript function for one line of `SIGNATURES`. */
function makeFunction(name, [result, ...kinds]) {
  const isStruct = result === 'array' || result in STRUCTS;
  const placed = placeArguments(kinds);
  const native = isStruct
    ? returnThroughMemory(name, placed.map((argument) => argument.type), result === 'array' ? 16 : layoutOf(result).size)
    : open(name, placed.map((argument) => argument.type), RETURNED[result]);
  const parameters = kinds.map((_, index) => `a${index}`).join(', ');
  let call = `native(${placed.map((argument) => argument.value).join(', ')})`;
  // What an argument points to must still be reachable when the call has returned, or the collector may free it: using the
  // argument afterwards says so.
  const uses = kinds.flatMap((kind, i) => (wordsOf(kind) > 0 || kind === 'ref' ? [`use(a${i});`] : []));
  const finish = {
    ptr: 'r || null',
    string: 'r ? takeText(r, Number(lastLength())) : null',
    optional_u32: '(r & 1n) ? Number(r >> 32n) : null',
  }[result] ?? 'r';
  // The function is written out, instead of looping over the arguments on every call, because it is the hot path.
  const body = `return (${parameters}) => { const r = ${call}; ${uses.join(' ')} return ${finish}; };`;
  return new Function('native', 'use', 'copyOfPair', 'takeText', 'lastLength', body)(native, use, copyOfPair, takeText, core.lastLength);
}

let used = null;
function use(argument) {
  used = argument;
}

/**
 * A function that returns a struct `bun:ffi` cannot receive (see the top of this file). The C it compiles is as if
 * written for the platform by hand, so the compiler finds the struct wherever the convention returns it.
 */
function returnThroughMemory(name, types, size) {
  if (types.some((type) => type !== ADDRESS)) throw new Error(`${name}: only addresses can be passed here`);
  const fs = require('node:fs');
  const os = require('node:os');
  const path = require('node:path');
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'margen-'));
  const parameters = types.map((_, i) => `, unsigned long long a${i}`).join('');
  const passed = types.map((_, i) => `a${i}`).join(', ');
  const declared = types.map(() => 'unsigned long long').join(', ') || 'void';
  const source = path.join(directory, 'call.c');
  try {
    fs.writeFileSync(source, `
      struct result { unsigned long long words[${size / 8}]; };
      void call(unsigned long long function, unsigned long long out${parameters}) {
        *(struct result*)out = ((struct result (*)(${declared}))function)(${passed});
      }
    `);
    const compiled = ffi.cc({ source, symbols: { call: { args: ['u64', 'u64', ...types], returns: 'void' } } });
    opened.push(compiled);
    const address = addressOf(name);
    const { call } = compiled.symbols;
    return (...values) => {
      const out = new Uint8Array(size);
      call(address, ffi.ptr(out), ...values);
      const view = new DataView(out.buffer);
      return size === 16 ? [Number(view.getBigUint64(0, true)), Number(view.getBigUint64(8, true))] : view;
    };
  } finally {
    fs.rmSync(directory, { recursive: true, force: true });
  }
}

const zeroEnded = (text) => encoder.encode(`${text}\0`);
let findAddress = null;

/** The address of a function of the library, asked of the system's loader: `bun:ffi` does not tell it. */
function addressOf(name) {
  if (!findAddress) {
    const [load, find] = IS_WINDOWS ? ['LoadLibraryA', 'GetProcAddress'] : ['dlopen', 'dlsym'];
    const NOW = 2;   // RTLD_NOW; LoadLibraryA takes one argument, and ignores a second one in its register
    const own = file;
    if (IS_WINDOWS) file = 'kernel32.dll';
    const opener = open(load, [ADDRESS, 'i32'], 'u64');
    const finder = open(find, [ADDRESS, ADDRESS], 'u64');
    file = own;
    const handle = opener(ffi.ptr(zeroEnded(file)), NOW);
    findAddress = (wanted) => Number(finder(handle, ffi.ptr(zeroEnded(wanted))));
  }
  const address = findAddress(name);
  if (!address) throw new Error(`the Margen library has no function ${name}`);
  return address;
}

/**
 * The C functions of a module as properties, each made when it is first used: `_c.margen_node_first_child(address)`.
 * Making them late keeps `import` quick (there are about 1,900) and lets it succeed before a library is available.
 */
function functions(signatures, load) {
  // An object finds what it does not have in its prototype, which makes it and puts it on the object.
  const made = Object.create(new Proxy({}, {
    get(_, name) {
      const signature = signatures[name];
      if (!signature) return undefined;
      load();
      const value = makeFunction(name, signature);
      Object.defineProperty(made, name, { value });
      return value;
    },
  }));
  return made;
}

/** Opens the library. `chosen` names its file; see `load` in runtime.js for where it is looked for otherwise. */
function openLibrary(chosen) {
  ffi = require('bun:ffi');
  const filename = IS_WINDOWS ? 'margen.dll' : `libmargen.${ffi.suffix}`;
  file = chosen || process.env.MARGEN_LIBRARY || prebuilt(filename) || filename;
  let version;
  try {
    version = open('margen_abi_version', [], 'u32');
  } catch (error) {
    const tried = file;
    file = null;
    throw new Error(
      `the Margen library could not be loaded from ${tried}: ${error.message}. Set MARGEN_LIBRARY to its path, or call ` +
        'margen.load(path)',
    );
  }
  empty = new Memory(new Uint8Array(8), 0);
  const pair = (name, extra) => {
    const placed = placeArguments(['str', ...extra]);
    const native = open(name, placed.map((argument) => argument.type), 'void');
    return IS_WINDOWS
      ? (address, length, ...rest) => native(copyOfPair({ address, length }), ...rest)
      : (address, length, ...rest) => native(address, length, ...rest);
  };
  // Two functions of the C library, found through ours, which links it. (Windows looks only in the file itself.) Not
  // memcpy: the C that `bun:ffi` compiles around each function defines one of its own.
  const own = file;
  if (IS_WINDOWS) file = 'ntdll.dll';
  const memmove = open('memmove', [ADDRESS, ADDRESS, 'u64'], 'void');
  const strlen = open('strlen', [ADDRESS], 'u64');
  file = own;
  core = {
    memmove,
    strlen,
    abiVersion: version,
    init: open('margen_init', [], 'bool'),
    lastLength: open('margen_last_string_length', [], 'u64'),
    copyAndFree: pair('margen_string_copy_and_free', ['ptr']),
    freeStrings: pair('margen_string_array_free', []),
    lastErrorCode: open('margen_last_error_code', [], 'i32'),
    lastErrorName: open('margen_last_error_name', [], 'ptr'),
    lastErrorMessage: open('margen_last_error_message', [], 'ptr'),
    releaseLater: open('margen_release_later', [ADDRESS, ADDRESS], 'void'),
    drainReleaseQueue: open('margen_drain_release_queue', [], 'u64'),
  };
  return core;
}

module.exports = {
  Memory,
  NULL,
  Result,
  addressOf,
  addressOfView,
  copyOf,
  encodeText,
  functions,
  get core() { return core; },
  get empty() { return empty; },
  get ffi() { return ffi; },
  memory,
  openLibrary,
  placeArguments,
  pointersAt,
  takeText,
  takeTexts,
};
