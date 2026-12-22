//! Status codes and [`DomException`], the Rust form of a failed call.

use alloc::{borrow::ToOwned, string::String};
use core::ffi::CStr;
use core::fmt;

use crate::string::Str;
use crate::sys;

macro_rules! error_codes {
    ($($variant:ident = $code:literal, $name:literal;)*) => {
        /// What kind of failure a status reports: the `DOMException` names with their legacy codes, the names
        /// without one, WebIDL's `TypeError` and `RangeError`, and out of memory.
        #[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
        #[non_exhaustive]
        pub enum ErrorCode {
            $(
                #[doc = concat!("`", $name, "` (", stringify!($code), ")")]
                $variant,
            )*
            /// A code this version of the crate does not know (from a newer library).
            Other(i32),
        }

        impl ErrorCode {
            /// The code for a non-zero status.
            pub fn from_status(status: i32) -> Self {
                match status {
                    $($code => ErrorCode::$variant,)*
                    other => ErrorCode::Other(other),
                }
            }

            /// The numeric status (`DOMException.code` for the legacy codes).
            pub fn status(self) -> i32 {
                match self {
                    $(ErrorCode::$variant => $code,)*
                    ErrorCode::Other(other) => other,
                }
            }

            /// The exception name JavaScript would show (`"SyntaxError"`); `"Error"` for an unknown code.
            pub fn name(self) -> &'static str {
                match self {
                    $(ErrorCode::$variant => $name,)*
                    ErrorCode::Other(_) => "Error",
                }
            }
        }
    };
}

error_codes! {
    IndexSize = 1, "IndexSizeError";
    HierarchyRequest = 3, "HierarchyRequestError";
    WrongDocument = 4, "WrongDocumentError";
    InvalidCharacter = 5, "InvalidCharacterError";
    NoModificationAllowed = 7, "NoModificationAllowedError";
    NotFound = 8, "NotFoundError";
    NotSupported = 9, "NotSupportedError";
    InUseAttribute = 10, "InUseAttributeError";
    InvalidState = 11, "InvalidStateError";
    Syntax = 12, "SyntaxError";
    InvalidModification = 13, "InvalidModificationError";
    Namespace = 14, "NamespaceError";
    InvalidAccess = 15, "InvalidAccessError";
    TypeMismatch = 17, "TypeMismatchError";
    Security = 18, "SecurityError";
    Network = 19, "NetworkError";
    Abort = 20, "AbortError";
    UrlMismatch = 21, "URLMismatchError";
    QuotaExceeded = 22, "QuotaExceededError";
    Timeout = 23, "TimeoutError";
    InvalidNodeType = 24, "InvalidNodeTypeError";
    DataClone = 25, "DataCloneError";
    Encoding = 100, "EncodingError";
    NotReadable = 101, "NotReadableError";
    Unknown = 102, "UnknownError";
    Constraint = 103, "ConstraintError";
    Data = 104, "DataError";
    TransactionInactive = 105, "TransactionInactiveError";
    Readonly = 106, "ReadonlyError";
    Version = 107, "VersionError";
    Operation = 108, "OperationError";
    NotAllowed = 109, "NotAllowedError";
    Type = 200, "TypeError";
    Range = 201, "RangeError";
    OutOfMemory = 300, "OutOfMemoryError";
}

/// A failed call: what JavaScript would see as a thrown `DOMException`, `TypeError` or `RangeError`.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct DomException {
    pub code: ErrorCode,
    /// The exception name (`"SyntaxError"`).
    pub name: String,
    /// The engine's message (`"The string did not match the expected pattern."`); may be empty.
    pub message: String,
}

impl DomException {
    /// The exception for a failed `status`, with the message the engine recorded for it on this thread.
    /// Call it right after the failing call, on the same thread.
    pub fn from_status(status: i32) -> Self {
        debug_assert_ne!(status, sys::MARGEN_OK, "MARGEN_OK is not an error");
        let code = ErrorCode::from_status(status);
        // SAFETY: plain calls; both return owned strings that free themselves.
        let (last_code, name, message) =
            unsafe { (sys::margen_last_error_code(), sys::margen_last_error_name(), sys::margen_last_error_message()) };
        // The recorded message belongs to this failure only if the codes match.
        let (name, message) = if last_code == status {
            (name.into_string(), message.into_string())
        } else {
            (code.name().to_owned(), String::new())
        };
        DomException { code, name, message }
    }

    /// The last failure on this thread, or `None` if nothing has failed on it yet.
    pub fn last() -> Option<Self> {
        // SAFETY: a plain call.
        let status = unsafe { sys::margen_last_error_code() };
        (status != sys::MARGEN_OK).then(|| DomException::from_status(status))
    }
}

impl fmt::Display for DomException {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        if self.message.is_empty() {
            f.write_str(&self.name)
        } else {
            write!(f, "{}: {}", self.name, self.message)
        }
    }
}

impl core::error::Error for DomException {}

/// `Ok(())` for `MARGEN_OK`, otherwise the [`DomException`] for the status.
pub fn check(status: i32) -> Result<(), DomException> {
    if status == sys::MARGEN_OK {
        Ok(())
    } else {
        Err(DomException::from_status(status))
    }
}

/// The library's name for a status (`margen_status_name`), or `None` for `MARGEN_OK` and unknown codes.
pub fn status_name(status: i32) -> Option<&'static str> {
    // SAFETY: the result is NULL or a static NUL-terminated ASCII string.
    let name = unsafe { sys::margen_status_name(status) };
    (!name.is_null()).then(|| unsafe { CStr::from_ptr(name) }.to_str().expect("status names are ASCII"))
}

/// Record a failure as this thread's last error, as engine functions do, and return its status. For Rust code
/// that implements a Margen-style C function (a host adapter); not needed to call the engine.
pub fn set_last_error(code: ErrorCode, message: &str) -> i32 {
    // SAFETY: a plain call with a borrowed string.
    unsafe { sys::margen_set_last_error(code.status(), Str::new(message)) }
}
