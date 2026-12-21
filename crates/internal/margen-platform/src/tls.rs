//! Thread-local storage: slots with one value per thread.

use core::ffi::c_void;

use crate::{host, single};

/// A thread-local slot (see [`Threads::tls_create`](crate::Threads::tls_create)).
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct TlsKey(pub u32);

/// Called with a thread's value of a slot when the thread ends.
pub type TlsDestructor = unsafe extern "C" fn(*mut c_void);

/// Creates a slot (see [`Threads::tls_create`](crate::Threads::tls_create)). On a single-threaded host the slots
/// are one table, and their destructors never run: the only thread does not end while the engine is in use.
pub fn create(destructor: Option<TlsDestructor>) -> Option<TlsKey> {
    match host().threads() {
        Some(threads) => threads.tls_create(destructor),
        None => single::TLS.create(),
    }
}

/// Deletes a slot.
///
/// # Safety
/// Nothing uses the key afterwards.
pub unsafe fn delete(key: TlsKey) {
    match host().threads() {
        // SAFETY: forwarded from the caller.
        Some(threads) => unsafe { threads.tls_delete(key) },
        None => single::TLS.delete(key),
    }
}

/// The calling thread's value of a slot.
pub fn get(key: TlsKey) -> *mut c_void {
    match host().threads() {
        Some(threads) => threads.tls_get(key),
        None => single::TLS.get(key),
    }
}

/// Sets the calling thread's value of a slot.
pub fn set(key: TlsKey, value: *mut c_void) {
    match host().threads() {
        Some(threads) => threads.tls_set(key, value),
        None => single::TLS.set(key, value),
    }
}
