//! The generic font families (`serif`, `sans-serif`, `monospace`, ...) as an application configures them: one family
//! name per generic family and script, with WebKit's fallbacks between scripts.

use alloc::{borrow::ToOwned, string::String};
use crate::engine::{on_engine_thread, take_string, Native};
use crate::script::Script;
use crate::sys::*;

/// A CSS generic font family. `Standard` is the family used when a style names none.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum GenericFamily {
    Standard = 0,
    Serif = 1,
    SansSerif = 2,
    /// `monospace`
    Fixed = 3,
    Cursive = 4,
    Fantasy = 5,
    Pictograph = 6,
    Math = 7,
}

/// The family names an application chose for the generic families, per script (WebKit's `FontGenericFamilies`,
/// the table behind the page settings `standardFontFamily`, `serifFontFamily` and so on).
///
/// ```
/// use fontvalues::{GenericFamilies, GenericFamily, Script};
/// let mut families = GenericFamilies::new();
/// families.set(GenericFamily::Serif, Script::COMMON, "DejaVu Serif");
/// families.set(GenericFamily::Serif, Script::from_name("Arab").unwrap(), "Amiri");
/// assert_eq!(families.get(GenericFamily::Serif, Script::from_name("Arab").unwrap()), "Amiri");
/// // Scripts without their own setting use the common script's.
/// assert_eq!(families.get(GenericFamily::Serif, Script::from_name("Cyrl").unwrap()), "DejaVu Serif");
/// ```
#[derive(Debug)]
pub struct GenericFamilies {
    native: Native<margen_fontvalues_generic_families>,
}

impl GenericFamilies {
    /// An empty table: every lookup gives the empty string.
    pub fn new() -> Self {
        let native = on_engine_thread(|| Native(unsafe { margen_fontvalues_generic_families_new() }));
        Self { native }
    }

    /// Use `family` for `generic` text in `script`; an empty `family` removes the setting. Returns whether the table
    /// changed.
    pub fn set(&mut self, generic: GenericFamily, script: Script, family: &str) -> bool {
        let native = self.native;
        let family = family.to_owned();
        on_engine_thread(move || unsafe { margen_fontvalues_generic_families_set(native.ptr(), generic as u8, script.0, family.as_ptr().cast(), family.len()) })
    }

    /// The family for `generic` text in `script`. When the script has no setting of its own, Han text (`Hani`) uses
    /// the simplified or traditional Chinese setting that matches the user's preferred languages, and every script
    /// then falls back to the common script. Empty when nothing applies.
    pub fn get(&self, generic: GenericFamily, script: Script) -> String {
        let native = self.native;
        on_engine_thread(move || unsafe {
            let mut len = 0;
            let ptr = margen_fontvalues_generic_families_get(native.ptr(), generic as u8, script.0, &mut len);
            take_string(ptr, len)
        })
        .unwrap_or_default()
    }
}

impl Default for GenericFamilies {
    fn default() -> Self {
        Self::new()
    }
}

impl Drop for GenericFamilies {
    fn drop(&mut self) {
        let native = self.native;
        on_engine_thread(move || unsafe { margen_fontvalues_generic_families_free(native.ptr()) });
    }
}
