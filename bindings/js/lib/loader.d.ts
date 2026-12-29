/**
 * Loading: the `Load` engine for `new Window({ engines: [new Style(), new Load(hook)] })`, and what can be put around a
 * hook. Bun only.
 */

import { Load, type LoadHook, type LoadKind, type LoadLimits } from './index';

export { Load, type LoadHook, type LoadKind, type LoadLimits, type LoadRequest, type LoadResponse } from './index';

/** Why a request got no response. */
export type LoadErrorKind = 'network' | 'refused' | 'timeout' | 'limit-exceeded' | 'not-found' | 'cancelled';

/** Throw one from a hook to end a load on purpose. */
export class LoadError extends Error {
  /** `kind` is "network" if it is left out. */
  constructor(message?: string, kind?: LoadErrorKind);
  readonly kind: LoadErrorKind;
}

/** Which requests a rule is about: every part that is given must match. `host` and `url` may hold `*`. */
export interface Rule {
  scheme?: string;
  host?: string;
  url?: string;
  kind?: LoadKind;
}

/** Responses kept in memory, to share between windows: give it to the `Controls` of each. */
export class Cache {
  /** `maxBytes` bounds what it holds. 0, the default, is no bound. */
  constructor(maxBytes?: number);
  /** How many responses it holds. */
  readonly size: number;
  /** Forgets every response. */
  clear(): void;
}

/** Every answer of a run, to give again without a network. */
export class Recording {
  constructor();
  /** Reads what `save()` returned. Throws for bytes that are not a recording. */
  static load(bytes: Uint8Array | ArrayBuffer): Recording;
  /** The recording as bytes, to keep in a file. */
  save(): Uint8Array;
  /** A hook that answers from the recording alone. A request that is not in it fails as "not-found". */
  replay(): LoadHook;
  /** How many answers it holds. */
  readonly size: number;
}

/** One request of a `Controls.log`: what was asked for, and how it ended. */
export interface LogEntry {
  url: string;
  kind: LoadKind;
  /** Whether a response came. `status` and `bytes` are about it. */
  loaded: boolean;
  status: number;
  bytes: number;
  fromCache: boolean;
  /** Why there was no response, or null for a request that loaded. */
  errorKind: LoadErrorKind | null;
  message: string;
}

/** What `Controls` puts around a hook. Every one is optional. */
export interface ControlsInit {
  /** When there are any, a request must match one of them. */
  allow?: Iterable<Rule>;
  /** A request that matches one is refused. */
  deny?: Iterable<Rule>;
  /** Default false: private and local addresses are refused. */
  allowPrivateAddresses?: boolean;
  limits?: LoadLimits;
  cache?: Cache;
  /** Where to keep every answer. */
  record?: Recording;
  /** Added to every request the hook sees. */
  headers?: Record<string, string>;
}

/** Rules, limits, a cache, a recording and a log around a hook. Give it to `Load`, or to other `Controls`. */
export class Controls {
  constructor(hook: LoadHook, init?: ControlsInit);
  /** The controls as a hook. `Load` takes them as they are. */
  hook(): LoadHook;
  /** Every request so far, refused ones too, in the order they ended. */
  readonly log: LogEntry[];
}
