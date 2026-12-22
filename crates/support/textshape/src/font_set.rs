// SPDX-License-Identifier: LGPL-2.1-or-later
use crate::sys::*;
use fontcore::{FontCascade, FontDescription, FontSelection};
use margen_fonts::FontList;

/// A font list opened by Skia. Reuse it for all jobs belonging to a document.
/// Invalid font data is ignored. An empty set stays empty.
#[derive(Debug)]
pub struct FontSet(FontSelection);

impl FontSet {
    /// Open an independent snapshot. Later changes to the list do not affect it.
    pub fn new(list: &FontList) -> Self {
        let list = list as *const FontList as usize;
        // SAFETY: the C++ backend reads this opaque handle only through margen-fonts, and copies the data before this
        // borrow ends; the handle it returns is an owned font set, which the selection frees.
        Self(unsafe { FontSelection::make(move || margen_textshape_font_set_open(list as *const margen_fonts_list)) })
    }

    /// The active set on the engine thread, normally the bundled fonts.
    pub fn current() -> Self {
        Self(FontSelection::current())
    }

    /// Run one engine job with these fonts, restoring the previous list even
    /// on unwind. Cascades created in the job retain this selection.
    pub fn run<T: Send>(&self, job: impl FnOnce() -> T + Send) -> T {
        self.0.run(job)
    }
}

/// Cascades over an explicit font list.
pub trait FontCascadeExt {
    /// Build a cascade over an explicit list. For several cascades sharing
    /// a list, open one [`FontSet`] and call [`FontCascade::new`] inside [`FontSet::run`].
    fn with_fonts(description: &FontDescription, list: &FontList) -> FontCascade;
}

impl FontCascadeExt for FontCascade {
    fn with_fonts(description: &FontDescription, list: &FontList) -> FontCascade {
        FontSet::new(list).run(|| FontCascade::new(description))
    }
}
