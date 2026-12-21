'use strict';

/**
 * Errors thrown by the Margen web API.
 *
 * In a browser, a failing DOM call throws a `DOMException` (or a `TypeError`). The C ABI reports the same failures as
 * a status code (docs/BINDINGS.md, section 9); this module turns each code into the same kind of error, so
 * `error.name === 'InvalidCharacterError'` and `error instanceof InvalidCharacterError` both work:
 *
 *     try {
 *       document.createElement('not a name');
 *     } catch (error) {
 *       error.code;     // 5, the number DOMException.code has in every browser
 *       error.name;     // 'InvalidCharacterError'
 *       error.message;  // 'The string contains invalid characters.'
 *     }
 */

/** A failed web API call. Catch this to catch every kind of failure; the subclasses name the specific ones. */
class DomException extends Error {
  constructor(code, name, message) {
    super(message);
    /** The legacy `DOMException.code` (1 to 25), or Margen's own number for names that have none. */
    this.code = code;
    this.name = name;
  }
}

// The DOMException legacy codes (1 to 25) are the numbers every browser uses. 100 and up are names that have no
// legacy code; they are Margen's own numbers.
const NAMES_BY_CODE = {
  1: 'IndexSizeError',
  3: 'HierarchyRequestError',
  4: 'WrongDocumentError',
  5: 'InvalidCharacterError',
  7: 'NoModificationAllowedError',
  8: 'NotFoundError',
  9: 'NotSupportedError',
  10: 'InUseAttributeError',
  11: 'InvalidStateError',
  12: 'SyntaxError',
  13: 'InvalidModificationError',
  14: 'NamespaceError',
  15: 'InvalidAccessError',
  17: 'TypeMismatchError',
  18: 'SecurityError',
  19: 'NetworkError',
  20: 'AbortError',
  21: 'URLMismatchError',
  22: 'QuotaExceededError',
  23: 'TimeoutError',
  24: 'InvalidNodeTypeError',
  25: 'DataCloneError',
  100: 'EncodingError',
  101: 'NotReadableError',
  102: 'UnknownError',
  103: 'ConstraintError',
  104: 'DataError',
  105: 'TransactionInactiveError',
  106: 'ReadonlyError',
  107: 'VersionError',
  108: 'OperationError',
  109: 'NotAllowedError',
  300: 'OutOfMemoryError',
};

// One class per name, exported under the web platform's name. They are properties of the package, so
// `margen.SyntaxError` does not hide JavaScript's own `SyntaxError` unless you destructure it into a variable.
const classesByCode = new Map();
const exported = { DomException };
for (const [code, name] of Object.entries(NAMES_BY_CODE)) {
  const Subclass = class extends DomException {};
  Object.defineProperty(Subclass, 'name', { value: name });
  classesByCode.set(Number(code), Subclass);
  exported[name] = Subclass;
}

/**
 * The error to throw for a status code. Called by the addon. WebIDL's `TypeError` and `RangeError` are JavaScript's own;
 * a code this version does not know gives a plain DomException.
 */
function errorFor(status, name, message) {
  if (status === 200) return Object.assign(new TypeError(message), { code: status });
  if (status === 201) return Object.assign(new RangeError(message), { code: status });
  const Subclass = classesByCode.get(status) || DomException;
  return new Subclass(status, name || (NAMES_BY_CODE[status] ?? 'Error'), message);
}

module.exports = { ...exported, errorFor };
