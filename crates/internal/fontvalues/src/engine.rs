//! The engine thread: the font layer keeps family names as WebKit atom strings, which belong to the thread that
//! created them, so every call into the native code runs on the process's one engine thread
//! ([`margen_wtf::engine`]), once `webnames` has built the generic family names there.

use alloc::string::String;
use crate::sys::margen_fontvalues_string_free;

/// Run `job` on the engine thread and return its result.
pub(crate) fn on_engine_thread<T: Send>(job: impl FnOnce() -> T + Send) -> T {
    webnames::NAME_TABLES.run(job)
}

/// A pointer to a native object (`T` is its handle type in margen/fontvalues.h) that only the engine thread touches. It
/// is moved to the engine thread inside jobs.
#[derive(Debug)]
pub(crate) struct Native<T>(pub(crate) *mut T);

impl<T> Clone for Native<T> {
    fn clone(&self) -> Self {
        *self
    }
}

impl<T> Copy for Native<T> {}

// The object behind the pointer is only ever used from inside `on_engine_thread` jobs, one at a time.
unsafe impl<T> Send for Native<T> {}
unsafe impl<T> Sync for Native<T> {}

impl<T> Native<T> {
    /// The pointer. A method rather than the field, so that a closure captures the whole `Native` (which is `Send`)
    /// instead of the raw pointer inside it.
    pub(crate) fn ptr(self) -> *mut T {
        self.0
    }
}

/// A string the native side allocated with malloc, copied into Rust and freed.
pub(crate) unsafe fn take_string(ptr: *mut core::ffi::c_char, len: usize) -> Option<String> {
    if ptr.is_null() {
        return None;
    }
    let bytes = core::slice::from_raw_parts(ptr.cast::<u8>(), len);
    let string = String::from_utf8_lossy(bytes).into_owned();
    margen_fontvalues_string_free(ptr);
    Some(string)
}
