// Errors thrown by the Margen web API.
//
// In a browser, a failing DOM call throws a DOMException (or a TypeError). The C ABI reports the same failures as a
// status code (docs/BINDINGS.md, section 9); each code becomes an exception here, so
// `catch (InvalidCharacterError)` reads the way `catch (e) { if (e.name === "InvalidCharacterError") ... }` does in
// JavaScript:
//
//     try { document.CreateElement("not a name"); }
//     catch (InvalidCharacterError error)
//     {
//         error.Code;      // 5, the number DOMException.code has in every browser
//         error.Name;      // "InvalidCharacterError"
//         error.Message;   // "The string contains invalid characters."
//     }

using System;

namespace Margen;

/// <summary>A failed web API call. Catch this to catch every kind of failure; the subclasses name the specific ones.</summary>
public class DomException : Exception
{
    /// <summary>The legacy <c>DOMException.code</c> (1 to 25), or Margen's own number for names that have none.</summary>
    public int Code { get; }

    /// <summary>The exception's name, such as "InvalidCharacterError".</summary>
    public string Name { get; }

    public DomException(int code, string name, string message)
        : base(message.Length == 0 ? name : name + ": " + message)
    {
        Code = code;
        Name = name;
        DomMessage = message;
    }

    /// <summary>The message the engine gave, without the name in front of it.</summary>
    public string DomMessage { get; }

    /// <summary>The exception for a status code. A code this version does not know gives a plain DomException.</summary>
    internal static DomException For(int code, string name, string message) => code switch
    {
        1 => new IndexSizeError(code, name, message),
        3 => new HierarchyRequestError(code, name, message),
        4 => new WrongDocumentError(code, name, message),
        5 => new InvalidCharacterError(code, name, message),
        7 => new NoModificationAllowedError(code, name, message),
        8 => new NotFoundError(code, name, message),
        9 => new NotSupportedError(code, name, message),
        10 => new InUseAttributeError(code, name, message),
        11 => new InvalidStateError(code, name, message),
        12 => new SyntaxError(code, name, message),
        13 => new InvalidModificationError(code, name, message),
        14 => new NamespaceError(code, name, message),
        15 => new InvalidAccessError(code, name, message),
        17 => new TypeMismatchError(code, name, message),
        18 => new SecurityError(code, name, message),
        19 => new NetworkError(code, name, message),
        20 => new AbortError(code, name, message),
        21 => new UrlMismatchError(code, name, message),
        22 => new QuotaExceededError(code, name, message),
        23 => new TimeoutError(code, name, message),
        24 => new InvalidNodeTypeError(code, name, message),
        25 => new DataCloneError(code, name, message),
        100 => new EncodingError(code, name, message),
        101 => new NotReadableError(code, name, message),
        102 => new UnknownError(code, name, message),
        103 => new ConstraintError(code, name, message),
        104 => new DataError(code, name, message),
        105 => new TransactionInactiveError(code, name, message),
        106 => new ReadonlyError(code, name, message),
        107 => new VersionError(code, name, message),
        108 => new OperationError(code, name, message),
        109 => new NotAllowedError(code, name, message),
        200 => new WebTypeError(code, name, message),
        201 => new WebRangeError(code, name, message),
        300 => new OutOfMemoryError(code, name, message),
        _ => new DomException(code, name, message),
    };
}

// The DOMException legacy codes (1 to 25): the numbers every browser uses.
public class IndexSizeError(int code, string name, string message) : DomException(code, name, message);
public class HierarchyRequestError(int code, string name, string message) : DomException(code, name, message);
public class WrongDocumentError(int code, string name, string message) : DomException(code, name, message);
public class InvalidCharacterError(int code, string name, string message) : DomException(code, name, message);
public class NoModificationAllowedError(int code, string name, string message) : DomException(code, name, message);
public class NotFoundError(int code, string name, string message) : DomException(code, name, message);
public class NotSupportedError(int code, string name, string message) : DomException(code, name, message);
public class InUseAttributeError(int code, string name, string message) : DomException(code, name, message);
public class InvalidStateError(int code, string name, string message) : DomException(code, name, message);
public class SyntaxError(int code, string name, string message) : DomException(code, name, message);
public class InvalidModificationError(int code, string name, string message) : DomException(code, name, message);
public class NamespaceError(int code, string name, string message) : DomException(code, name, message);
public class InvalidAccessError(int code, string name, string message) : DomException(code, name, message);
public class TypeMismatchError(int code, string name, string message) : DomException(code, name, message);
public class SecurityError(int code, string name, string message) : DomException(code, name, message);
public class NetworkError(int code, string name, string message) : DomException(code, name, message);
public class AbortError(int code, string name, string message) : DomException(code, name, message);
public class UrlMismatchError(int code, string name, string message) : DomException(code, name, message);
public class QuotaExceededError(int code, string name, string message) : DomException(code, name, message);
public class TimeoutError(int code, string name, string message) : DomException(code, name, message);
public class InvalidNodeTypeError(int code, string name, string message) : DomException(code, name, message);
public class DataCloneError(int code, string name, string message) : DomException(code, name, message);

// DOMException names that have no legacy code (Margen's own numbers, 100 and up).
public class EncodingError(int code, string name, string message) : DomException(code, name, message);
public class NotReadableError(int code, string name, string message) : DomException(code, name, message);
public class UnknownError(int code, string name, string message) : DomException(code, name, message);
public class ConstraintError(int code, string name, string message) : DomException(code, name, message);
public class DataError(int code, string name, string message) : DomException(code, name, message);
public class TransactionInactiveError(int code, string name, string message) : DomException(code, name, message);
public class ReadonlyError(int code, string name, string message) : DomException(code, name, message);
public class VersionError(int code, string name, string message) : DomException(code, name, message);
public class OperationError(int code, string name, string message) : DomException(code, name, message);
public class NotAllowedError(int code, string name, string message) : DomException(code, name, message);

/// <summary>WebIDL <c>TypeError</c>: an argument of the wrong type or a value the operation does not accept.</summary>
public class WebTypeError(int code, string name, string message) : DomException(code, name, message);

/// <summary>WebIDL <c>RangeError</c>: a number outside its allowed range.</summary>
public class WebRangeError(int code, string name, string message) : DomException(code, name, message);

/// <summary>The engine could not allocate.</summary>
public class OutOfMemoryError(int code, string name, string message) : DomException(code, name, message);
