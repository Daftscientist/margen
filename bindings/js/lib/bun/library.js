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
 * `f32`, `f64`, `str` and `slice` (a `Memory`'s address and a length, two words by value), `optional_u32` and `optional_bool`
 * (as `runtime.js` packs them), `optional_f64` (a `Memory`, by value), and the name of a struct in `STRUCTS` (a `Memory`, by value).
 *
 * Kinds of results: `void`, `status`, the plain kinds above, `ptr` (null for none), `string` (null for none),
 * `optional_u32`, `array` (`[items, length]`) and the name of a union (a `DataView`).
 */

const { prebuilt } = require('../prebuilt');
const { NODE_FUNCTIONS, STRUCTS } = require('./abi');
const { layoutOf } = require('./layout');

const IS_WINDOWS = process.platform === 'win32';
const IS_ARM64 = process.arch === 'arm64';

/**
 * The `bun:ffi` type of every address passed to the library: handles, string data and buffers. Not `ptr`: Bun reads a
 * `ptr` argument as a JavaScript number that is stored as a double, and an address below 2^31 (the engine's allocator
 * hands those out) is stored as an integer, which `ptr` misreads. `u64_fast` reads either, and is passed in the same
 * register; as a result it is a number, not a BigInt, below 2^53. (`u64` does the same, and takes twice as long.)
 */
const ADDRESS = 'u64_fast';

/** The `bun:ffi` type of each plain kind, as a parameter and as a result. */
const PLAIN = { ptr: ADDRESS, bool: 'bool', i16: 'i16', u16: 'u16', i32: 'i32', u32: 'u32', f32: 'f32', f64: 'f64', size: 'u64_fast' };
const RETURNED = { ...PLAIN, ptr: 'ptr', void: 'void', status: 'i32', string: 'ptr', optional_u32: 'u64' };

const encoder = new TextEncoder();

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
    this.words = null;   // see addressOfPair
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

/**
 * The short strings encoded lately: a program passes the same names again and again (`setAttribute('class', ...)`). Only
 * read by C, so one `Memory` may serve several calls at once.
 */
const encoded = new Map();
const LONGEST_KEPT = 32;
const MOST_KEPT = 512;

/** The UTF-8 bytes of a string (a lone surrogate becomes U+FFFD, as in the engine). */
function encodeText(text) {
  if (text.length > LONGEST_KEPT) return new Memory(encoder.encode(text));
  const known = encoded.get(text);
  if (known !== undefined) return known;
  if (text.length === 0) return empty;
  const made = new Memory(encoder.encode(text));
  if (encoded.size >= MOST_KEPT) encoded.clear();
  encoded.set(text, made);
  return made;
}

/**
 * A copy of `length` bytes at a native address. Bun's own readers (`toArrayBuffer`, `read`) misread an address that
 * JavaScript stores as an integer (see ADDRESS), which one read out of memory can be; `memmove` gets it as an argument.
 */
function copyOf(address, length) {
  const bytes = new Uint8Array(new ArrayBuffer(length));
  if (length > 0) core.memmove(ffi.ptr(bytes), address, length);
  return bytes;
}

/** The address of the memory that a view shows. */
function addressOfView(view) {
  return ffi.ptr(view);
}

/** Where a short string is copied on its way to JavaScript; no call into the library happens while it is there. */
let page = null;
const PAGE_SIZE = 4096;

/** The text of an owned string at `address`, which is given back to the library. */
function takeText(address, length) {
  if (length <= PAGE_SIZE) {
    core.copyAndFree(address, length, page.address);
    return length === 0 ? '' : page.buffer.utf8Slice(0, length);
  }
  const bytes = Buffer.from(new ArrayBuffer(length));
  core.copyAndFree(address, length, ffi.ptr(bytes));
  return bytes.utf8Slice(0, length);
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
  for (let i = 0; i < length; i++) texts.push(Buffer.from(copyOf(Number(words[2 * i]), Number(words[2 * i + 1])).buffer).utf8Slice());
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
  f32() { return this.data.getFloat32(0, true); }
  f64() { return this.data.getFloat64(0, true); }
  optionalF64() { return this.bool() ? this.data.getFloat64(8, true) : null; }
  // Two halves, because a 64-bit read would make a BigInt first. An address is below 2^53.
  ptr() { return this.data.getUint32(0, true) + this.data.getUint32(4, true) * 0x100000000 || null; }
  array() { return [Number(this.data.getBigUint64(0, true)), Number(this.data.getBigUint64(8, true))]; }
  view() { return this.data; }

  string() { return takeStringAt(this.address, this.data); }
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
    if (words.length === 1 && (words[0].type === 'f64' || words[0].type === 'f32')) {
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
      if (IS_WINDOWS) place([{ type: ADDRESS, value: `addressOfPair(${name})` }]);
      else place([{ type: ADDRESS, value: `${name}.address` }, { type: ADDRESS, value: `${name}.length` }]);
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

/**
 * On Windows a string is passed as the address of its two words. They are made once and stay with the `Memory`, which never
 * changes its address or length: one `Memory` serves many calls (see `encodeText`).
 */
function addressOfPair(pair) {
  pair.words ??= BigUint64Array.of(BigInt(pair.address), BigInt(pair.length));
  return ffi.ptr(pair.words);
}

function open(name, args, returns) {
  const library = ffi.dlopen(file, { [name]: { args, returns } });
  opened.push(library);
  return library.symbols[name];
}

/** Makes the JavaScript function for one line of `SIGNATURES`. */
function makeFunction(name, [result, ...kinds]) {
  if (result === 'string' && kinds.length === 1 && kinds[0] === 'ptr' && helpers) {
    const { read_string } = helpers;
    const address = addressOf(name);
    return (object) => stringFrom(read_string(address, object));
  }
  const isStruct = result === 'array' || result in STRUCTS;
  const placed = placeArguments(kinds);
  const native = asNodeFunction(name, result, placed) ?? (isStruct
    ? returnThroughMemory(name, placed.map((argument) => argument.type), result === 'array' ? 16 : layoutOf(result).size)
    : open(name, placed.map((argument) => argument.type), RETURNED[result]));
  const parameters = kinds.map((_, index) => `a${index}`).join(', ');
  let call = `native(${placed.map((argument) => argument.value).join(', ')})`;
  // What an argument points to must still be reachable when the call has returned, or the collector may free it: using the
  // argument afterwards says so.
  const uses = kinds.flatMap((kind, i) => (wordsOf(kind) > 0 || kind === 'ref' ? [`use(a${i});`] : []));
  const finish = {
    ptr: 'r || null',
    string: 'r ? takeText(r, lastLength()) : null',
    optional_u32: '(r & 1n) ? Number(r >> 32n) : null',
  }[result] ?? 'r';
  // The function is written out, instead of looping over the arguments on every call, because it is the hot path.
  const body = `return (${parameters}) => { const r = ${call}; ${uses.join(' ')} return ${finish}; };`;
  return new Function('native', 'use', 'addressOfPair', 'takeText', 'lastLength', body)(native, use, addressOfPair, takeText, core.lastLength);
}

let used = null;
function use(argument) {
  used = argument;
}

/** The functions of C source, compiled in memory by the C compiler inside Bun. It reads the source from a file, which is deleted. */
function compile(source, symbols) {
  const fs = require('node:fs');
  const os = require('node:os');
  const path = require('node:path');
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'margen-'));
  const file = path.join(directory, 'call.c');
  try {
    fs.writeFileSync(file, source);
    const compiled = ffi.cc({ source: file, symbols });
    opened.push(compiled);
    return compiled.symbols;
  } finally {
    fs.rmSync(directory, { recursive: true, force: true });
  }
}

/**
 * A function that returns a struct `bun:ffi` cannot receive (see the top of this file). The C it compiles is as if
 * written for the platform by hand, so the compiler finds the struct wherever the convention returns it.
 */
function returnThroughMemory(name, types, size) {
  if (types.some((type) => type !== ADDRESS)) throw new Error(`${name}: only addresses can be passed here`);
  const parameters = types.map((_, i) => `, unsigned long long a${i}`).join('');
  const passed = types.map((_, i) => `a${i}`).join(', ');
  const declared = types.map(() => 'unsigned long long').join(', ') || 'void';
  const { call } = compile(`
    struct result { unsigned long long words[${size / 8}]; };
    void call(unsigned long long function, unsigned long long out${parameters}) {
      *(struct result*)out = ((struct result (*)(${declared}))function)(${passed});
    }
  `, { call: { args: [ADDRESS, ADDRESS, ...types], returns: 'void' } });
  const address = addressOf(name);
  return (...values) => {
    const out = new Uint8Array(new ArrayBuffer(size));
    call(address, ffi.ptr(out), ...values);
    const view = new DataView(out.buffer);
    return size === 16 ? [Number(view.getBigUint64(0, true)), Number(view.getBigUint64(8, true))] : view;
  };
}

// ---------------------------------------------------------------------------------------------------------------------
// Several calls in one
// ---------------------------------------------------------------------------------------------------------------------

/**
 * A few lines of C, compiled in memory by the C compiler inside Bun, that make several calls of the library in one:
 *
 * - A string: `read_string` calls the function that returns it, copies the text to `page` and frees it.
 * - A node: to make the JavaScript object for it, the package must know its type, its name and whether it is an HTML or an
 *   SVG element. Each question would be a call that waits for the engine's thread; `call_for_node` asks them all in one go
 *   there, straight after the call that returned the node. `first_cast` tries several casts in one go.
 * - References: `release_extra` gives back several of one object.
 *
 * Where it cannot be compiled, `helpers` stays null, and `describesNodes` stays false where the library lacks a function the
 * questions need; then each is a call of its own.
 */
const HELPERS = `
  typedef unsigned long long word;
  typedef word (*function)(word, word, word, word, word, word);
  struct string { char *data; word length; };
  struct answer { int status; unsigned type, family, length; char name[64]; struct string text; };
  static word string_free, on_document_thread, node_type, local_name, as_html_element, as_svg_element, last_error_message, set_last_error;
  static struct answer *answer;
  static char *page;

  void use(word to, word page_address, word a, word b, word c, word d, word e, word f, word g, word h)
  {
    answer = (struct answer *)to;
    page = (char *)page_address;
    string_free = a; on_document_thread = b; node_type = c; local_name = d; as_html_element = e; as_svg_element = f; last_error_message = g; set_last_error = h;
  }

  /*
   * Copies the text to the page, and frees it. Returns its length if it is ASCII, -3 - length if it is not, -1 for null,
   * and -2 if it is too long for the page: then it is in answer->text, for the caller to free.
   */
  int take_string(struct string *at)
  {
    struct string text = *at;
    char *to = page, all = 0;
    int length = (int)text.length;
    if (!text.data)
      return -1;
    if (text.length > ${PAGE_SIZE}) {
      answer->text = text;
      return -2;
    }
    for (int i = 0; i < length; i++)
      all |= to[i] = text.data[i];
    ((void (*)(struct string))string_free)(text);
    return all & 0x80 ? -3 - length : length;
  }

  int read_string(word function, word object)
  {
    struct string text = ((struct string (*)(word))function)(object);
    return take_string(&text);
  }

  static int run(void (*job)(void *), void *context) { return ((_Bool (*)(void (*)(void *), void *))on_document_thread)(job, context); }

  struct call { word function, arguments[6], out, result; struct string message; };

  static void call_and_describe(void *context)
  {
    struct call *call = context;
    word *a = call->arguments;
    word returned = ((function)call->function)(a[0], a[1], a[2], a[3], a[4], a[5]);
    answer->status = call->out ? (int)returned : 0;
    if (answer->status) {
      call->message = ((struct string (*)(void))last_error_message)();
      return;
    }
    call->result = call->out ? *(word *)call->out : returned;
    if (!call->result)
      return;
    answer->type = ((unsigned short (*)(word))node_type)(call->result);
    /* 1 for an HTML element, 2 for an SVG element: the place in runtime.js's ELEMENT_FAMILIES, from 1. */
    answer->family = 0;
    if (answer->type == 1)
      answer->family = ((word (*)(word))as_html_element)(call->result) ? 1 : ((word (*)(word))as_svg_element)(call->result) ? 2 : 0;
    if (answer->family) {
      struct string name = ((struct string (*)(word))local_name)(call->result);
      answer->length = (unsigned)name.length;
      for (word i = 0; i < name.length && i < sizeof answer->name; i++)
        answer->name[i] = name.data[i];
      ((void (*)(struct string))string_free)(name);
    }
  }

  /* Calls a function that returns a node, or, when out is not 0, one that writes a node there and returns a status. */
  word call_for_node(word function, word a, word b, word c, word d, word e, word f, word out)
  {
    struct call call = { function, { a, b, c, d, e, f }, out, 0, { 0, 0 } };
    answer->type = 0;
    if (!run(call_and_describe, &call)) {
      answer->status = 11;   /* InvalidStateError: the engine's thread cannot run it */
      return 0;
    }
    if (call.message.data) {
      /* An error belongs to the thread it happened on, which was the engine's. */
      ((int (*)(int, struct string))set_last_error)(answer->status, call.message);
      ((void (*)(struct string))string_free)(call.message);
    }
    return call.result;
  }

  struct casts { word object, *functions; int count, found; };

  static void try_casts(void *context)
  {
    struct casts *casts = context;
    for (int i = 0; i < casts->count && casts->found < 0; i++) {
      if (((word (*)(word))casts->functions[i])(casts->object))
        casts->found = i;
    }
  }

  /* The position of the first cast that the object passes, or -1. */
  int first_cast(word object, word functions, int count)
  {
    struct casts casts = { object, (word *)functions, count, -1 };
    run(try_casts, &casts);
    return casts.found;
  }

  struct releases { word function, object; int count; };

  static void release_each(void *context)
  {
    struct releases *releases = context;
    for (int i = 0; i < releases->count; i++)
      ((void (*)(word))releases->function)(releases->object);
  }

  /*
   * Gives back several references to an object. The caller must keep one: what a job on the engine's thread frees is freed on
   * that thread, and the JavaScript functions of the object's listeners can only be freed on their own.
   */
  void release_extra(word function, word object, int count)
  {
    struct releases releases = { function, object, count };
    run(release_each, &releases);
  }
`;

let helpers = null;
let describesNodes = false;

/** Compiles `HELPERS`, once the library is open. */
function compileHelpers() {
  helpers = null;
  describesNodes = false;
  try {
    const words = (count) => Array(count).fill(ADDRESS);
    const { use: init, ...compiled } = compile(HELPERS, {
      use: { args: words(10), returns: 'void' },
      take_string: { args: [ADDRESS], returns: 'i32' },
      read_string: { args: words(2), returns: 'i32' },
      call_for_node: { args: words(8), returns: 'ptr' },
      first_cast: { args: [ADDRESS, ADDRESS, 'i32'], returns: 'i32' },
      release_extra: { args: [ADDRESS, ADDRESS, 'i32'], returns: 'void' },
    });
    const answer = memory(16 + 64 + 16);
    let questions = [0, 0, 0, 0, 0, 0, 0];
    try {
      questions = ['margen_run_on_document_thread', 'margen_node_node_type', 'margen_element_local_name', 'margen_html_element_downcast',
        'margen_svg_element_downcast', 'margen_last_error_message', 'margen_set_last_error'].map(addressOf);
      // On the engine's own thread there is no hand-over to save.
      describesNodes = !core.isDocumentThread();
    } catch {
      // The library has no such functions (the test double's DOM is small).
    }
    init(answer.address, page.address, addressOf('margen_string_free'), ...questions);
    const { buffer } = answer.bytes;
    helpers = { ...compiled, answer, numbers: new Uint32Array(buffer, 0, 4), name: Buffer.from(buffer, 16, 64), text: new BigUint64Array(buffer, 80, 2) };
  } catch {
    describesNodes = false;
  }
}

/** The string that `take_string` or `read_string` left, by what it returned. */
function stringFrom(length) {
  if (length >= 0) return length === 0 ? '' : page.buffer.latin1Slice(0, length);
  if (length === -1) return null;
  if (length === -2) return takeText(Number(helpers.text[0]), Number(helpers.text[1]));
  return page.buffer.utf8Slice(0, -3 - length);
}

/** The string of the `margen_string` at an address, which is given back to the library. */
function takeStringAt(address, view) {
  if (helpers) return stringFrom(helpers.take_string(address));
  const text = Number(view.getBigUint64(0, true));
  return text ? takeText(text, Number(view.getBigUint64(8, true))) : null;
}

/** What `call_for_node` learned last: about the node at `address`, until it is taken. */
const described = { address: 0, type: 0, family: 0, name: '' };

/** The description of the node at `address` if the call that returned it asked for one, else null. For the next `wrap` only. */
function takeDescription(address) {
  const known = described.address === address;
  described.address = 0;
  return known ? described : null;
}

/**
 * How an argument of each type is written as the 64-bit word `call_for_node` takes. `true` itself would arrive as 0. The C
 * function reads only the low bits of a word that holds a smaller number.
 */
const AS_WORD = {
  [ADDRESS]: (value) => value,
  bool: (value) => `(${value} ? 1 : 0)`,
  u32: (value) => `(${value} >>> 0)`,
  i32: (value) => `(${value} >>> 0)`,
};

/** A function that returns a node, made so that the call also learns the node's class; null for any other function. */
function asNodeFunction(name, result, placed) {
  if (!describesNodes || !NODE_FUNCTIONS.has(name) || placed.length > 6 || placed.some(({ type }) => !(type in AS_WORD))) return null;
  for (const argument of placed) argument.value = AS_WORD[argument.type](argument.value);
  const { call_for_node: call, numbers, name: bytes } = helpers;
  const address = addressOf(name);
  const writes = result === 'status';   // the last argument is where the node goes
  const LONGEST_NAME = 64;
  return (a = 0, b = 0, c = 0, d = 0, e = 0, f = 0) => {
    const node = call(address, a, b, c, d, e, f, writes ? [a, b, c, d, e, f][placed.length - 1] : 0);
    const length = numbers[3];
    described.address = node !== null && (numbers[2] === 0 || length <= LONGEST_NAME) ? node : 0;
    described.type = numbers[1];
    described.family = numbers[2];
    if (described.family > 0 && length <= LONGEST_NAME) described.name = bytes.latin1Slice(0, length);
    return writes ? numbers[0] : node;
  };
}

/** The position in `names` (of casts) of the first that the object passes, or -1; undefined when they must be tried one by one. */
function firstCast(address, names) {
  if (!describesNodes) return undefined;
  let list = castLists.get(names);
  if (!list) {
    try {
      list = new Memory(BigUint64Array.from(names, (name) => BigInt(addressOf(name))), names.length);
    } catch {
      return undefined;   // the library does not have them all
    }
    castLists.set(names, list);
  }
  return helpers.first_cast(address, list.address, names.length);
}
const castLists = new WeakMap();

/**
 * Calls the release function `name` on an object `count` times in one hand-over, or returns false when the calls must be made
 * one by one. The caller must own one more reference than it gives back here (see `release_extra`).
 */
function releaseExtra(name, address, count) {
  if (!describesNodes) return false;
  if (!releaseAddresses.has(name)) releaseAddresses.set(name, addressOf(name));
  helpers.release_extra(releaseAddresses.get(name), address, count);
  return true;
}
const releaseAddresses = new Map();

const zeroEnded = (text) => encoder.encode(`${text}\0`);
let findAddress = null;

/** The address of a function of the library, asked of the system's loader: `bun:ffi` does not tell it. */
function addressOf(name) {
  if (!findAddress) {
    const [load, find] = IS_WINDOWS ? ['LoadLibraryA', 'GetProcAddress'] : ['dlopen', 'dlsym'];
    const NOW = 2;   // RTLD_NOW; LoadLibraryA takes one argument, and ignores a second one in its register
    const own = file;
    if (IS_WINDOWS) file = 'kernel32.dll';
    const opener = open(load, [ADDRESS, 'i32'], ADDRESS);
    const finder = open(find, [ADDRESS, ADDRESS], ADDRESS);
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
  page = memory(PAGE_SIZE);
  page.buffer = Buffer.from(page.bytes.buffer);
  const pair = (name, extra) => {
    const placed = placeArguments(['str', ...extra]);
    const native = open(name, placed.map((argument) => argument.type), 'void');
    return IS_WINDOWS
      ? (address, length, ...rest) => native(addressOfPair({ address, length }), ...rest)
      : (address, length, ...rest) => native(address, length, ...rest);
  };
  // Two functions of the C library, found through ours, which links it. (Windows looks only in the file itself.) Not
  // memcpy: the C that `bun:ffi` compiles around each function defines one of its own.
  const own = file;
  if (IS_WINDOWS) file = 'ntdll.dll';
  const memmove = open('memmove', [ADDRESS, ADDRESS, 'u64'], 'void');
  const strlen = open('strlen', [ADDRESS], ADDRESS);
  file = own;
  core = {
    memmove,
    strlen,
    abiVersion: version,
    init: open('margen_init', [], 'bool'),
    isDocumentThread: open('margen_is_document_thread', [], 'bool'),
    lastLength: open('margen_last_string_length', [], ADDRESS),
    copyAndFree: pair('margen_string_copy_and_free', ['ptr']),
    freeStrings: pair('margen_string_array_free', []),
    lastErrorCode: open('margen_last_error_code', [], 'i32'),
    lastErrorName: open('margen_last_error_name', [], 'ptr'),
    lastErrorMessage: open('margen_last_error_message', [], 'ptr'),
    drainReleaseQueue: open('margen_drain_release_queue', [], ADDRESS),
  };
  return core;
}

module.exports = {
  Memory,
  NULL,
  Result,
  addressOf,
  addressOfView,
  addressOfPair,
  copyOf,
  compileHelpers,
  encodeText,
  firstCast,
  functions,
  get core() { return core; },
  get empty() { return empty; },
  get ffi() { return ffi; },
  memory,
  openLibrary,
  placeArguments,
  pointersAt,
  releaseExtra,
  takeDescription,
  takeText,
  takeTexts,
};
