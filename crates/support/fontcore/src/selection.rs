//! The font backend's font set, selected for a while: which fonts families and fallback fonts are found in.

use crate::engine::{on_engine_thread, Native};
use crate::sys::*;

/// A font backend's set of fonts, as a value: the one that is active, or one the backend made (textshape's `FontSet`
/// makes them from a list of font sources). Cascades keep the set that was active when they were made, and every call on
/// a cascade runs with it active again. With no backend, or a backend without font sets, there is none and
/// [`run`](Self::run) does nothing but call the job.
#[derive(Debug)]
pub struct FontSelection(Native<margen_fontcore_font_set>);

impl FontSelection {
    /// Takes over a native font set made on the engine thread by `make` (an owned handle, or null).
    ///
    /// # Safety
    /// `make` must return an owned `margen_fontcore_font_set`, or null, and no one else may free it.
    #[doc(hidden)]
    pub unsafe fn make(make: impl FnOnce() -> *mut margen_fontcore_font_set + Send) -> Self {
        on_engine_thread(|| Self(Native(make())))
    }

    /// The set that is active on the engine thread.
    pub fn current() -> Self {
        on_engine_thread(|| Self(Native(unsafe { margen_fontcore_font_set_current() })))
    }

    /// Run one engine job with this set active, restoring the previous one even on unwind.
    pub fn run<T: Send>(&self, job: impl FnOnce() -> T + Send) -> T {
        let set = self.0;
        on_engine_thread(move || {
            // The job needs no new handles when the set is the active one already.
            if set.ptr().is_null() || unsafe { margen_fontcore_font_set_is_current(set.ptr()) } {
                return job();
            }
            let _restore = Restore(unsafe { margen_fontcore_font_set_exchange(set.ptr()) });
            job()
        })
    }
}

// Created and dropped inside one engine-thread job, in stack order.
struct Restore(*mut margen_fontcore_font_set);

impl Drop for Restore {
    fn drop(&mut self) {
        unsafe {
            let replaced = margen_fontcore_font_set_exchange(self.0);
            margen_fontcore_font_set_free(replaced);
            margen_fontcore_font_set_free(self.0);
        }
    }
}

impl Drop for FontSelection {
    fn drop(&mut self) {
        let set = self.0;
        on_engine_thread(move || unsafe { margen_fontcore_font_set_free(set.ptr()) });
    }
}
