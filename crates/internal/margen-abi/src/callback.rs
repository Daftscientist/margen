//! Rust closures as C callbacks: user data that owns a boxed closure, and trampolines that never let a panic
//! unwind into the engine.
//!
//! A generated binding turns a closure into a C callback struct like this:
//!
//! ```text
//! unsafe extern "C" fn invoke<F: Fn(&TestObject, i32) + 'static>(user_data: *mut c_void, object: *mut raw, value: i32) {
//!     margen_abi::callback::call::<F, _>(user_data, |f| f(&TestObject::borrowed(object), value))
//! }
//! let (user_data, free_user_data) = margen_abi::callback::into_user_data(closure);
//! let callback = margen_test_callback { invoke: invoke::<F>, user_data, free_user_data };
//! ```
//!
//! The engine calls `free_user_data` exactly once, on the document thread, when it no longer needs the callback;
//! that drops the closure.

use std::ffi::c_void;
use std::panic::{catch_unwind, AssertUnwindSafe};

use crate::sys;

/// Box `value` as callback user data. Returns the pointer and the function that frees it, for the
/// `user_data` and `free_user_data` fields of a callback struct.
pub fn into_user_data<F: 'static>(value: F) -> (*mut c_void, sys::margen_free_fn) {
    let user_data = Box::into_raw(Box::new(value)).cast::<c_void>();
    (user_data, Some(free_user_data::<F>))
}

/// Free user data made by [`into_user_data::<F>`]. This is what goes in `free_user_data`.
///
/// # Safety
/// `user_data` must come from `into_user_data::<F>` and be freed only once.
pub unsafe extern "C" fn free_user_data<F: 'static>(user_data: *mut c_void) {
    abort_on_panic("dropping a callback", || drop(Box::from_raw(user_data.cast::<F>())));
}

/// Call the closure stored in `user_data` from a C trampoline. A panic aborts the process with a message,
/// because unwinding into the engine's C++ is undefined behaviour.
///
/// The closure is borrowed shared (`&F`) because a callback may re-enter the engine and be called again before
/// it returns; a closure that needs to mutate state uses a `Cell` or `RefCell`.
///
/// # Safety
/// `user_data` must come from `into_user_data::<F>` and not have been freed.
pub unsafe fn call<F: 'static, R>(user_data: *mut c_void, invoke: impl FnOnce(&F) -> R) -> R {
    let closure = &*user_data.cast::<F>();
    abort_on_panic("a callback", || invoke(closure))
}

/// Run `f`; if it panics, print what panicked and abort instead of unwinding.
pub fn abort_on_panic<R>(what: &str, f: impl FnOnce() -> R) -> R {
    match catch_unwind(AssertUnwindSafe(f)) {
        Ok(value) => value,
        Err(payload) => {
            let message = payload
                .downcast_ref::<&str>()
                .copied()
                .or_else(|| payload.downcast_ref::<String>().map(String::as_str))
                .unwrap_or("(no message)");
            eprintln!("margen: panic in {what}, which cannot unwind into the engine: {message}");
            std::process::abort();
        }
    }
}
