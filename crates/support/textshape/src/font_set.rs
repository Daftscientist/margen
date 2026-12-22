// SPDX-License-Identifier: LGPL-2.1-or-later
use crate::engine::{on_engine_thread, Native};
use crate::sys::*;
use margen_fonts::FontList;

/// A font list opened by Skia. Reuse it for all jobs belonging to a document.
/// Invalid font data is ignored. An empty set stays empty.
#[derive(Debug)]
pub struct FontSet(Native<margen_textshape_font_set>);

impl FontSet {
    /// Open an independent snapshot. Later changes to the list do not affect it.
    pub fn new(list: &FontList) -> Self {
        on_engine_thread(|| {
            // SAFETY: the C++ backend reads this opaque handle only through
            // margen-fonts, and copies the data before this borrow ends.
            Self(Native(unsafe {
                margen_textshape_font_set_open(core::ptr::from_ref(list).cast())
            }))
        })
    }

    /// The active set on the engine thread, normally the bundled fonts.
    pub fn current() -> Self {
        on_engine_thread(|| Self(Native(unsafe { margen_textshape_font_set_current() })))
    }

    /// Run one engine job with these fonts, restoring the previous list even
    /// on unwind. Cascades created in the job retain this selection.
    pub fn run<T: Send>(&self, job: impl FnOnce() -> T + Send) -> T {
        on_engine_thread(|| {
            // A measurement in the current document needs no new handles.
            if unsafe { margen_textshape_font_set_is_current(self.0.ptr()) } {
                return job();
            }
            let _restore = Restore(unsafe { margen_textshape_font_set_exchange(self.0.ptr()) });
            job()
        })
    }
}

// Created and dropped inside one engine-thread job, in stack order.
struct Restore(*mut margen_textshape_font_set);

impl Drop for Restore {
    fn drop(&mut self) {
        unsafe {
            let replaced = margen_textshape_font_set_exchange(self.0);
            margen_textshape_font_set_free(replaced);
            margen_textshape_font_set_free(self.0);
        }
    }
}

impl Drop for FontSet {
    fn drop(&mut self) {
        on_engine_thread(|| unsafe { margen_textshape_font_set_free(self.0.ptr()) });
    }
}
