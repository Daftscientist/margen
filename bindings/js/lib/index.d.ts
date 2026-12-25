/**
 * The types of the package. The web's interfaces are in web.d.ts, which margen-bindgen writes; this file has the rest: the
 * window, the engines, the errors, and the functions about the library itself.
 *
 * A name here may also be a type of lib.dom.d.ts (`Element`, `Document`). They are different types: import the ones you use,
 * or leave "dom" out of `lib` in tsconfig.json.
 */

import type { CSSStyleProperties, Document, Element } from './web';

export * from './web';

/** What a window runs besides the DOM. Construct `Style`, `Layout` or `Animations`. */
export abstract class Engine {
  private readonly _engine: never;
}

/** Computed styles: the cascade, media queries, viewport units. */
export class Style extends Engine {}

/**
 * Geometry (`getBoundingClientRect()`, `offsetTop`, `clientWidth` and the rest); needs `Style`. In a document with
 * content the engine cannot lay out yet, those members throw a `NotSupportedError` that names it.
 */
export class Layout extends Engine {}

/**
 * CSS animations, CSS transitions and the Web Animations API (`element.animate()`, `getAnimations()` and the rest); needs
 * `Style`. They run on the window's clock, which `window.advance()` moves.
 */
export class Animations extends Engine {}

/** The content and settings of a window. Every one is optional. */
export interface WindowInit {
  /** The page, parsed as a browser parses one. Left out: an empty document. */
  html?: string;
  /** How `html` is parsed. Default "text/html". */
  contentType?: 'text/html' | 'application/xhtml+xml' | 'application/xml';
  /** The document's address, which relative URLs start from. Default "about:blank". Nothing is fetched. */
  baseURL?: string;
  /** The viewport's width in CSS pixels. Default 1280. */
  width?: number;
  /** The viewport's height in CSS pixels. Default 720. */
  height?: number;
  /** Default 1. */
  devicePixelRatio?: number;
  /** What `@media` rules see. Default "screen". */
  mediaType?: 'screen' | 'print';
  /** What `prefers-color-scheme` sees. Default "light". */
  colorScheme?: 'light' | 'dark';
  /** Without any, the window has the DOM only. */
  engines?: Iterable<Engine>;
}

/** The one object you construct to get a document. */
export class Window {
  constructor(init?: WindowInit);
  readonly document: Document;
  readonly innerWidth: number;
  readonly innerHeight: number;
  readonly devicePixelRatio: number;
  /** Whether `close` was called. */
  readonly closed: boolean;
  /** Lets go of the window now, not when it is collected. Its document and elements stay valid. */
  close(): void;
  /** Whether the window runs an engine: `window.hasEngine(Style)`. */
  hasEngine(engine: new () => Engine): boolean;
  /** The live computed style of an element of this window. Needs the `Style` engine. */
  getComputedStyle(element: Element, pseudoElement?: string | null): CSSStyleProperties;
  /**
   * Moves the window's clock forward and runs the animations to that time, with their events. The clock starts at 0 and
   * nothing else moves it. One call is one frame, however long. Needs the `Animations` engine.
   */
  advance(milliseconds: number): void;
}

/** A failed web API call. The web's TypeError and RangeError are JavaScript's own. */
export class DOMException extends Error {
  constructor(code: number, name: string, message: string);
  /** The web's name of the error, such as "SyntaxError". */
  readonly name: string;
  /** The number of the error in Margen's C API. */
  readonly code: number;
}

// One class for each of the web's names.
export class IndexSizeError extends DOMException {}
export class HierarchyRequestError extends DOMException {}
export class WrongDocumentError extends DOMException {}
export class InvalidCharacterError extends DOMException {}
export class NoModificationAllowedError extends DOMException {}
export class NotFoundError extends DOMException {}
export class NotSupportedError extends DOMException {}
export class InUseAttributeError extends DOMException {}
export class InvalidStateError extends DOMException {}
export class SyntaxError extends DOMException {}
export class InvalidModificationError extends DOMException {}
export class NamespaceError extends DOMException {}
export class InvalidAccessError extends DOMException {}
export class TypeMismatchError extends DOMException {}
export class SecurityError extends DOMException {}
export class NetworkError extends DOMException {}
export class AbortError extends DOMException {}
export class URLMismatchError extends DOMException {}
export class QuotaExceededError extends DOMException {}
export class TimeoutError extends DOMException {}
export class InvalidNodeTypeError extends DOMException {}
export class DataCloneError extends DOMException {}
export class EncodingError extends DOMException {}
export class NotReadableError extends DOMException {}
export class UnknownError extends DOMException {}
export class ConstraintError extends DOMException {}
export class DataError extends DOMException {}
export class TransactionInactiveError extends DOMException {}
export class ReadonlyError extends DOMException {}
export class VersionError extends DOMException {}
export class OperationError extends DOMException {}
export class NotAllowedError extends DOMException {}
export class OutOfMemoryError extends DOMException {}

/** The version of the library's binary interface these bindings were written for. */
export const ABI_VERSION: number;
/** Loads the library, from `file` if given. Called for you on first use. */
export function load(file?: string): void;
/** How the library is called: directly under Bun, through an addon under Node. */
export function backend(): 'bun' | 'node';
/** Releases what other threads queued. */
export function drainReleaseQueue(): void;
/** Runs `call` in a later turn of the event loop. Every operation has an `...Async` variant that does this. */
export function runAsync<T>(call: () => T): Promise<T>;
/** Chooses where exceptions thrown by listeners and observers go. Default `console.error`. */
export function setCallbackErrorHandler(handler?: (error: unknown) => void): void;
