//! Rust closures as C callbacks: user data that owns a boxed closure, and trampolines that never let a panic
//! unwind into the engine.
//!
//! A generated binding turns a closure into a C callback struct like this:
//!
//! ```text
//! unsafe extern "C" fn invoke<F: Fn(&TestObject, i32) + Send + 'static>(user_data: *mut c_void, object: *mut raw, value: i32) {
//!     margen_abi::callback::call::<F, _>(user_data, |f| f(&TestObject::borrowed(object), value))
//! }
//! let (user_data, free_user_data) = margen_abi::callback::into_user_data(closure);
//! let callback = margen_test_callback { invoke: invoke::<F>, user_data, free_user_data };
//! ```
//!
//! The engine calls `free_user_data` exactly once, on the thread whose call dropped the callback, when it no longer needs it;
//! that drops the closure. Any thread may make that call, and any thread may make the one that runs the closure, so the
//! closure must be `Send`. It need not be `Sync`: the engine runs one call at a time.

use alloc::{boxed::Box, format, string::String};
use core::ffi::c_void;

use crate::sys;

/// Box `value` as callback user data. Returns the pointer and the function that frees it, for the
/// `user_data` and `free_user_data` fields of a callback struct. `Send`, because the engine calls and frees it on
/// whichever thread made the call that caused it.
pub fn into_user_data<F: Send + 'static>(value: F) -> (*mut c_void, sys::margen_free_fn) {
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

/// Run `f`; if it panics, report what panicked and abort instead of unwinding.
///
/// The panic is caught through the platform host ([`margen_platform::thread::catch_panic`]). On a host that does
/// not catch panics it goes on to the `extern "C"` trampoline that called this, and Rust aborts there.
pub fn abort_on_panic<R>(what: &str, f: impl FnOnce() -> R) -> R {
    match margen_platform::thread::catch_panic(f) {
        Ok(value) => value,
        Err(payload) => {
            let message = payload
                .downcast_ref::<&str>()
                .copied()
                .or_else(|| payload.downcast_ref::<String>().map(String::as_str))
                .unwrap_or("(no message)");
            abort(&format!("margen: panic in {what}, which cannot unwind into the engine: {message}"))
        }
    }
}

/// Stops the program with `message`, without `std`: a panic that starts in an `extern "C"` function cannot unwind
/// out of it, so the panic handler reports the message (on `std`, on standard error) and Rust aborts the process.
fn abort(message: &str) -> ! {
    extern "C" fn panic_without_unwinding(message: *const u8, len: usize) -> ! {
        // SAFETY: the pointer and length of the `&str` below, which outlives this call.
        let message = unsafe { core::str::from_utf8_unchecked(core::slice::from_raw_parts(message, len)) };
        panic!("{message}")
    }
    panic_without_unwinding(message.as_ptr(), message.len())
}
