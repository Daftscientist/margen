//! The test counters (`margen_testing_*` in `margen/abi.h`): what a language binding's tests read to find a leaked
//! reference or string, or a call made from a thread other than the document thread.
//!
//! They count nothing until [`enable`] is called. Call it once, on the document thread, before anything else: a
//! string or an object handed out earlier is not counted.

use crate::sys;

/// Starts counting. There is no way to stop.
pub fn enable() {
    // SAFETY: a plain call, safe from any thread.
    unsafe { sys::margen_testing_enable() }
}

/// The engine objects functions have returned since counting began that are still alive, each once. Call on the
/// document thread.
pub fn live_objects() -> i32 {
    debug_assert!(crate::is_document_thread(), "live_objects must run on the document thread");
    // SAFETY: called on the document thread.
    unsafe { sys::margen_testing_live_objects() }
}

/// The strings handed out since counting began and not given back yet.
pub fn live_strings() -> i32 {
    // SAFETY: a plain call, safe from any thread.
    unsafe { sys::margen_testing_live_strings() }
}

/// The releases queued with `margen_release_later` that have not run yet.
pub fn pending_releases() -> i32 {
    // SAFETY: a plain call, safe from any thread.
    unsafe { sys::margen_testing_pending_releases() }
}

/// The calls that reached the engine on a thread other than the document thread since counting began. Calls from other
/// threads are handed over, so only a binding that bypasses the hand-over can make this more than 0.
pub fn wrong_thread_calls() -> i32 {
    // SAFETY: a plain call, safe from any thread.
    unsafe { sys::margen_testing_wrong_thread_calls() }
}

/// The calls handed to the document thread from another thread since counting began.
pub fn handed_over_calls() -> i32 {
    // SAFETY: a plain call, safe from any thread.
    unsafe { sys::margen_testing_handed_over_calls() }
}

/// The callbacks (and frees of user data) that ran on the thread of the call that caused them, not on the document
/// thread, since counting began.
pub fn callbacks_on_caller() -> i32 {
    // SAFETY: a plain call, safe from any thread.
    unsafe { sys::margen_testing_callbacks_on_caller() }
}
