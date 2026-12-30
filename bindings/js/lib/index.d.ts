/**
 * The types of the package. The web's interfaces are in web.d.ts, which margen-bindgen writes; this file has the rest: the
 * window, the engines, the errors, and the functions about the library itself.
 *
 * A name here may also be a type of lib.dom.d.ts (`Element`, `Document`). They are different types: import the ones you use,
 * or leave "dom" out of `lib` in tsconfig.json.
 */

import type { AddEventListenerOptions, CSSStyleProperties, Document, Element, Event, EventListener, EventListenerOptions, MediaQueryList } from './web';
import type { Controls } from './loader';

export * from './web';

/** What a window runs besides the DOM. Construct `Style`, `Layout`, `Animations` or `Load`. */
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

/** What a request is for. */
export type LoadKind = 'style' | 'font' | 'image' | 'object' | 'svg' | 'other';

/** What the page asks for, as a load hook gets it. */
export interface LoadRequest {
  /** The absolute address. */
  readonly url: string;
  readonly kind: LoadKind;
  /** The Fetch mode. */
  readonly mode: 'no-cors' | 'cors' | 'same-origin';
  readonly method: string;
  /** The page's origin, or null if it is not known. */
  readonly origin: string | null;
  /** What the engine would send: the web's `Headers`. */
  readonly headers: { get(name: string): string | null; has(name: string): boolean; forEach(callback: (value: string, name: string) => void): void };
  /** How many redirects led here. */
  readonly redirects: number;
}

/** What a load hook returns: the web's `Response`, or anything with these members. */
export interface LoadResponse {
  readonly status: number;
  readonly headers: { forEach(callback: (value: string, name: string) => void): void };
  /** The address the body came from, when the hook followed redirects itself. */
  readonly url?: string;
  arrayBuffer(): Promise<ArrayBuffer>;
}

/** Answers what a page asks for: `(request) => fetch(request.url)`, `Controls` around such a function, or a replay. */
export type LoadHook = ((request: LoadRequest) => LoadResponse | Promise<LoadResponse>) | Controls;

/** What may be loaded. A limit left out has its default; null turns it off. */
export interface LoadLimits {
  /** Bytes in one response. */
  responseBytes?: number | null;
  /** Bytes in all responses together. */
  totalBytes?: number | null;
  /** Requests. A redirect is one more. */
  requests?: number | null;
  /** Redirects in a row for one load. */
  redirects?: number | null;
  /** Requests the hook works on at once. */
  concurrent?: number | null;
  /** Milliseconds from asking the hook to its answer. */
  requestTimeout?: number | null;
  /** Milliseconds from the first request on. */
  pageTimeout?: number | null;
}

/**
 * What the page refers to by URL: its style sheets, `@import`, fonts and images, through `hook`. Bun only. Call
 * `await window.loaded()` to load.
 */
export class Load extends Engine {
  constructor(hook: LoadHook, options?: {
    /** Check cross-origin fonts and CORS requests as a browser does. Default true. */
    cors?: boolean;
    /** Apply the document's Content-Security-Policy. Default true. */
    csp?: boolean;
    limits?: LoadLimits;
  });
}

/** The content and settings of a window. Every one is optional. */
export interface WindowInit {
  /** The page, parsed as a browser parses one. Left out: an empty document. */
  html?: string;
  /** How `html` is parsed. Default "text/html". */
  contentType?: 'text/html' | 'application/xhtml+xml' | 'application/xml';
  /** The document's address, which relative URLs start from. Default "about:blank". The page itself is not fetched. */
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
  hasEngine(engine: new (...args: never[]) => Engine): boolean;
  /** The live computed style of an element of this window. Needs the `Style` engine. */
  getComputedStyle(element: Element, pseudoElement?: string | null): CSSStyleProperties;
  /**
   * Whether the window fits a media query, now and whenever that changes: a `change` event comes when the answer does
   * (`resizeTo`). The window keeps a list that has a listener. Needs the `Style` engine.
   */
  matchMedia(query: string): MediaQueryList;
  /**
   * Gives the window another viewport, in CSS pixels. Styles, geometry and media queries are those of the new size when it
   * returns. There is no `resize` event.
   */
  resizeTo(width: number, height: number): void;
  /**
   * Moves the window's clock forward and runs the animations to that time, with their events. The clock starts at 0 and
   * nothing else moves it. One call is one frame, however long. Needs the `Animations` engine. Throws an
   * `InvalidStateError` in a callback.
   */
  advance(milliseconds: number): void;
  /**
   * Runs what waits in the window, as a browser does when a script has ended: the callbacks of mutation observers, and the
   * `slotchange`, `toggle` and `select` events. Returns whether anything ran. `advance` and `loaded` do it too, and nothing
   * else does. Throws an `InvalidStateError` in a callback.
   */
  runTasks(): boolean;
  /**
   * Loads the page: fulfilled when every style sheet, font and image it asked for has arrived or failed. The document is
   * then complete and the window's `load` event has fired. Without a `Load` engine it only runs what waits (`runTasks`).
   */
  loaded(): Promise<void>;
  /** The page's `load` event fires here, and events that bubble past the document arrive here. */
  addEventListener(type: string, listener: EventListener | null, options?: AddEventListenerOptions | boolean): void;
  removeEventListener(type: string, listener: EventListener | null, options?: EventListenerOptions | boolean): void;
  /** False if a listener cancelled the event. */
  dispatchEvent(event: Event): boolean;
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
