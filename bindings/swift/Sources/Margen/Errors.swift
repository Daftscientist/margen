// Errors thrown by the Margen web API.
//
// In a browser, a failing DOM call throws a DOMException (or a TypeError). The C ABI reports the same failures as a
// status code (docs/BINDINGS.md, section 9); each becomes a thrown `DOMException` here:
//
//     do {
//         try document.createElement("not a name")
//     } catch let error as DOMException where error.kind == .invalidCharacter {
//         error.code      // 5, the number DOMException.code has in every browser
//         error.name      // "InvalidCharacterError"
//         error.message   // "The string contains invalid characters."
//     }

/// The kinds of failure the web platform has. `rawValue` is the legacy `DOMException.code` (1 to 25), or Margen's own
/// number (100 and up) for names that have none.
public enum DOMExceptionKind: Int32 {
    case indexSize = 1  // IndexSizeError
    case hierarchyRequest = 3  // HierarchyRequestError
    case wrongDocument = 4  // WrongDocumentError
    case invalidCharacter = 5  // InvalidCharacterError
    case noModificationAllowed = 7  // NoModificationAllowedError
    case notFound = 8  // NotFoundError
    case notSupported = 9  // NotSupportedError
    case inUseAttribute = 10  // InUseAttributeError
    case invalidState = 11  // InvalidStateError
    case syntax = 12  // SyntaxError
    case invalidModification = 13  // InvalidModificationError
    case namespace = 14  // NamespaceError
    case invalidAccess = 15  // InvalidAccessError
    case typeMismatch = 17  // TypeMismatchError
    case security = 18  // SecurityError
    case network = 19  // NetworkError
    case abort = 20  // AbortError
    case urlMismatch = 21  // URLMismatchError
    case quotaExceeded = 22  // QuotaExceededError
    case timeout = 23  // TimeoutError
    case invalidNodeType = 24  // InvalidNodeTypeError
    case dataClone = 25  // DataCloneError
    case encoding = 100  // EncodingError
    case notReadable = 101  // NotReadableError
    case unknown = 102  // UnknownError
    case constraint = 103  // ConstraintError
    case data = 104  // DataError
    case transactionInactive = 105  // TransactionInactiveError
    case readonly = 106  // ReadonlyError
    case version = 107  // VersionError
    case operation = 108  // OperationError
    case notAllowed = 109  // NotAllowedError
    case typeError = 200  // TypeError
    case rangeError = 201  // RangeError
    case outOfMemory = 300  // OutOfMemoryError
}

/// A failed web API call.
public struct DOMException: Error, CustomStringConvertible {
    /// The legacy `DOMException.code`, or Margen's own number.
    public let code: Int32
    /// The exception's name, such as "InvalidCharacterError".
    public let name: String
    /// The message the engine gave, without the name in front of it.
    public let message: String

    /// What kind of failure it is; nil for a code this version does not know.
    public var kind: DOMExceptionKind? {
        return DOMExceptionKind(rawValue: code)
    }

    public var description: String {
        return message.isEmpty ? name : "\(name): \(message)"
    }
}
