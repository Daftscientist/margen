package margen

import "fmt"

// DOMException is a failed web API call. In a browser a failing DOM call throws a DOMException; the C ABI reports the
// same failure as a status code (docs/BINDINGS.md section 9) and the bindings return it as an error:
//
//	_, err := document.CreateElement("not a name", nil)
//	var exception *margen.DOMException
//	if errors.As(err, &exception) {
//		exception.Code    // 5, the number DOMException.code has in every browser
//		exception.Name    // "InvalidCharacterError"
//		exception.Message // "The string contains invalid characters."
//	}
//	errors.Is(err, margen.ErrInvalidCharacter) // true
type DOMException struct {
	// Code is the legacy DOMException.code (1 to 25), or Margen's own number for names that have none.
	Code int
	// Name is the exception's name, such as "InvalidCharacterError". WebIDL's TypeError and RangeError appear as
	// "TypeError" and "RangeError".
	Name    string
	Message string
}

func (e *DOMException) Error() string {
	if e.Message == "" {
		return e.Name
	}
	return fmt.Sprintf("%s: %s", e.Name, e.Message)
}

// Is makes errors.Is(err, margen.ErrInvalidCharacter) compare by code, whatever the message is.
func (e *DOMException) Is(target error) bool {
	other, ok := target.(*DOMException)
	return ok && other.Code == e.Code
}

// Errors to compare with errors.Is. The legacy codes are the numbers every browser uses; 100 and up are names that
// have no legacy code.
var (
	ErrIndexSize             = &DOMException{Code: 1, Name: "IndexSizeError"}
	ErrHierarchyRequest      = &DOMException{Code: 3, Name: "HierarchyRequestError"}
	ErrWrongDocument         = &DOMException{Code: 4, Name: "WrongDocumentError"}
	ErrInvalidCharacter      = &DOMException{Code: 5, Name: "InvalidCharacterError"}
	ErrNoModificationAllowed = &DOMException{Code: 7, Name: "NoModificationAllowedError"}
	ErrNotFound              = &DOMException{Code: 8, Name: "NotFoundError"}
	ErrNotSupported          = &DOMException{Code: 9, Name: "NotSupportedError"}
	ErrInUseAttribute        = &DOMException{Code: 10, Name: "InUseAttributeError"}
	ErrInvalidState          = &DOMException{Code: 11, Name: "InvalidStateError"}
	ErrSyntax                = &DOMException{Code: 12, Name: "SyntaxError"}
	ErrInvalidModification   = &DOMException{Code: 13, Name: "InvalidModificationError"}
	ErrNamespace             = &DOMException{Code: 14, Name: "NamespaceError"}
	ErrInvalidAccess         = &DOMException{Code: 15, Name: "InvalidAccessError"}
	ErrTypeMismatch          = &DOMException{Code: 17, Name: "TypeMismatchError"}
	ErrSecurity              = &DOMException{Code: 18, Name: "SecurityError"}
	ErrNetwork               = &DOMException{Code: 19, Name: "NetworkError"}
	ErrAbort                 = &DOMException{Code: 20, Name: "AbortError"}
	ErrURLMismatch           = &DOMException{Code: 21, Name: "URLMismatchError"}
	ErrQuotaExceeded         = &DOMException{Code: 22, Name: "QuotaExceededError"}
	ErrTimeout               = &DOMException{Code: 23, Name: "TimeoutError"}
	ErrInvalidNodeType       = &DOMException{Code: 24, Name: "InvalidNodeTypeError"}
	ErrDataClone             = &DOMException{Code: 25, Name: "DataCloneError"}
	ErrEncoding              = &DOMException{Code: 100, Name: "EncodingError"}
	ErrNotReadable           = &DOMException{Code: 101, Name: "NotReadableError"}
	ErrUnknown               = &DOMException{Code: 102, Name: "UnknownError"}
	ErrConstraint            = &DOMException{Code: 103, Name: "ConstraintError"}
	ErrData                  = &DOMException{Code: 104, Name: "DataError"}
	ErrTransactionInactive   = &DOMException{Code: 105, Name: "TransactionInactiveError"}
	ErrReadonly              = &DOMException{Code: 106, Name: "ReadonlyError"}
	ErrVersion               = &DOMException{Code: 107, Name: "VersionError"}
	ErrOperation             = &DOMException{Code: 108, Name: "OperationError"}
	ErrNotAllowed            = &DOMException{Code: 109, Name: "NotAllowedError"}
	ErrType                  = &DOMException{Code: 200, Name: "TypeError"}
	ErrRange                 = &DOMException{Code: 201, Name: "RangeError"}
	ErrOutOfMemory           = &DOMException{Code: 300, Name: "OutOfMemoryError"}
)

// newError builds the error for a status code. A code this version does not know still carries what the engine said.
func newError(code int, name, message string) error {
	if name == "" {
		name = "Error"
	}
	return &DOMException{Code: code, Name: name, Message: message}
}

