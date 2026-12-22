/**
 * The types of the package. The web's interfaces are in web.d.ts, which margen-bindgen writes; this file has the rest: the
 * window, the engines, the errors, and the functions about the library itself.
 *
 * A name here may also be a type of lib.dom.d.ts (`Element`, `Document`). They are different types: import the ones you use,
 * or leave "dom" out of `lib` in tsconfig.json.
 */

import type { CSSStyleProperties, Document, Element } from './web';

export * from './web';

/** What a window runs besides the DOM. Construct `Style` or `Layout`. */
export abstract class Engine {
  private readonly _engine: never;
}

/** Computed styles: the cascade, media queries, viewport units. */
export class Style extends Engine {}

/** Geometry; needs `Style`. Not part of the library yet: a window refuses it with a NotSupportedError. */
export class Layout extends Engine {}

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
}

/** A failed web API call. The web's TypeError and RangeError are JavaScript's own. */
export class DomException extends Error {
  constructor(code: number, name: string, message: string);
  /** The web's name of the error, such as "SyntaxError". */
  readonly name: string;
  /** The number of the error in Margen's C API. */
  readonly code: number;
}

// One class for each of the web's names.
export class IndexSizeError extends DomException {}
export class HierarchyRequestError extends DomException {}
export class WrongDocumentError extends DomException {}
export class InvalidCharacterError extends DomException {}
export class NoModificationAllowedError extends DomException {}
export class NotFoundError extends DomException {}
export class NotSupportedError extends DomException {}
export class InUseAttributeError extends DomException {}
export class InvalidStateError extends DomException {}
export class SyntaxError extends DomException {}
export class InvalidModificationError extends DomException {}
export class NamespaceError extends DomException {}
export class InvalidAccessError extends DomException {}
export class TypeMismatchError extends DomException {}
export class SecurityError extends DomException {}
export class NetworkError extends DomException {}
export class AbortError extends DomException {}
export class URLMismatchError extends DomException {}
export class QuotaExceededError extends DomException {}
export class TimeoutError extends DomException {}
export class InvalidNodeTypeError extends DomException {}
export class DataCloneError extends DomException {}
export class EncodingError extends DomException {}
export class NotReadableError extends DomException {}
export class UnknownError extends DomException {}
export class ConstraintError extends DomException {}
export class DataError extends DomException {}
export class TransactionInactiveError extends DomException {}
export class ReadonlyError extends DomException {}
export class VersionError extends DomException {}
export class OperationError extends DomException {}
export class NotAllowedError extends DomException {}
export class OutOfMemoryError extends DomException {}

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
