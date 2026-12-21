//! Font descriptions: what a piece of text asks of its fonts (families, size, weight, width, style, locale), as
//! WebKit's `FontCascadeDescription` holds and compares it.

use crate::engine::{on_engine_thread, take_string, Native};
use crate::matching::{FontRequest, RawRequest};
use crate::script::Script;
use std::os::raw::c_char;

extern "C" {
    fn margen_textshape_description_new() -> *mut std::ffi::c_void;
    fn margen_textshape_description_free(description: *mut std::ffi::c_void);
    fn margen_textshape_description_set_families(description: *mut std::ffi::c_void, names: *const *const c_char, lengths: *const usize, generic: *const bool, count: usize);
    fn margen_textshape_description_set_size(description: *mut std::ffi::c_void, specified: f32, computed: f32);
    fn margen_textshape_description_set_style(description: *mut std::ffi::c_void, request: *const RawRequest);
    fn margen_textshape_description_set_locale(description: *mut std::ffi::c_void, locale: *const c_char, len: usize);
    fn margen_textshape_description_script(description: *const std::ffi::c_void) -> i32;
    fn margen_textshape_description_computed_locale(description: *const std::ffi::c_void, len: *mut usize) -> *mut c_char;
    fn margen_textshape_description_uses_fixed_default_size(description: *const std::ffi::c_void) -> bool;
    fn margen_textshape_description_equal(a: *const std::ffi::c_void, b: *const std::ffi::c_void) -> bool;
    fn margen_textshape_family_names_equal(a: *const c_char, a_len: usize, b: *const c_char, b_len: usize) -> bool;
    fn margen_textshape_family_name_hash(name: *const c_char, len: usize) -> u32;
}

/// One entry of a `font-family` list.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Family {
    /// A family named by the author (`"DejaVu Sans"`).
    Named(String),
    /// A generic family in WebKit's internal spelling (`"-webkit-monospace"`, `"-webkit-serif"`; see the `webnames`
    /// crate's font family names). The CSS keyword `monospace` reaches the font layer in this form.
    Generic(String),
}

/// A font description. Equality is the engine's: two descriptions are equal when they would select the same fonts.
///
/// ```
/// use textshape::{Family, FontDescription};
/// let mut a = FontDescription::new();
/// a.set_families(&[Family::Named("DejaVu Sans".into())]);
/// a.set_size(16.0, 16.0);
/// let mut b = FontDescription::new();
/// b.set_families(&[Family::Named("DejaVu Sans".into())]);
/// b.set_size(16.0, 16.0);
/// assert_eq!(a, b);
/// b.set_size(16.0, 20.0);
/// assert_ne!(a, b);
/// ```
#[derive(Debug)]
pub struct FontDescription {
    native: Native,
}

impl FontDescription {
    /// A description as WebKit's constructor makes it: one unnamed family, normal weight, width and style.
    pub fn new() -> Self {
        Self { native: on_engine_thread(|| Native(unsafe { margen_textshape_description_new() })) }
    }

    /// Replace the family list.
    pub fn set_families(&mut self, families: &[Family]) {
        let native = self.native;
        let families = families.to_vec();
        on_engine_thread(move || {
            let names: Vec<&str> = families.iter().map(|f| match f {
                Family::Named(n) | Family::Generic(n) => n.as_str(),
            }).collect();
            let pointers: Vec<*const c_char> = names.iter().map(|n| n.as_ptr().cast()).collect();
            let lengths: Vec<usize> = names.iter().map(|n| n.len()).collect();
            let generic: Vec<bool> = families.iter().map(|f| matches!(f, Family::Generic(_))).collect();
            unsafe { margen_textshape_description_set_families(native.ptr(), pointers.as_ptr(), lengths.as_ptr(), generic.as_ptr(), families.len()) }
        });
    }

    /// The size the style specified and the size used after zoom and adjustments, in CSS pixels.
    pub fn set_size(&mut self, specified: f32, computed: f32) {
        let native = self.native;
        on_engine_thread(move || unsafe { margen_textshape_description_set_size(native.ptr(), specified, computed) });
    }

    /// The native description, for the font cascades made from it.
    pub(crate) fn native(&self) -> Native {
        self.native
    }

    /// Weight, width and slope.
    pub fn set_style(&mut self, request: FontRequest) {
        let native = self.native;
        let raw = RawRequest::from(request);
        on_engine_thread(move || unsafe { margen_textshape_description_set_style(native.ptr(), &raw) });
    }

    /// The content language (`lang`), which decides the script and so the per-script fonts.
    pub fn set_locale(&mut self, locale: &str) {
        let native = self.native;
        let locale = locale.to_owned();
        on_engine_thread(move || unsafe { margen_textshape_description_set_locale(native.ptr(), locale.as_ptr().cast(), locale.len()) });
    }

    /// The script the locale is written in ([`Script::COMMON`] without a locale).
    pub fn script(&self) -> Script {
        let native = self.native;
        Script(on_engine_thread(move || unsafe { margen_textshape_description_script(native.ptr()) }))
    }

    /// The locale used for shaping and font fallback: the one set, except that plain `zh` becomes the user's
    /// preferred Chinese, the first `zh-` language among the preferred languages, or `zh-hans` when there is none.
    pub fn computed_locale(&self) -> String {
        let native = self.native;
        on_engine_thread(move || unsafe {
            let mut len = 0;
            let ptr = margen_textshape_description_computed_locale(native.ptr(), &mut len);
            take_string(ptr, len)
        })
        .unwrap_or_default()
    }

    /// Whether the fixed default size applies: the only family is the generic `monospace`.
    pub fn uses_fixed_default_size(&self) -> bool {
        let native = self.native;
        on_engine_thread(move || unsafe { margen_textshape_description_uses_fixed_default_size(native.ptr()) })
    }
}

impl Default for FontDescription {
    fn default() -> Self {
        Self::new()
    }
}

impl PartialEq for FontDescription {
    fn eq(&self, other: &Self) -> bool {
        let (a, b) = (self.native, other.native);
        on_engine_thread(move || unsafe { margen_textshape_description_equal(a.ptr(), b.ptr()) })
    }
}

impl Drop for FontDescription {
    fn drop(&mut self) {
        let native = self.native;
        on_engine_thread(move || unsafe { margen_textshape_description_free(native.ptr()) });
    }
}

/// Whether two family names name the same family: CSS compares them case-insensitively in ASCII.
pub fn family_names_equal(a: &str, b: &str) -> bool {
    let (a, b) = (a.to_owned(), b.to_owned());
    on_engine_thread(move || unsafe { margen_textshape_family_names_equal(a.as_ptr().cast(), a.len(), b.as_ptr().cast(), b.len()) })
}

/// The hash the font caches key family names by; equal for names that [`family_names_equal`] treats as equal.
pub fn family_name_hash(name: &str) -> u32 {
    let name = name.to_owned();
    on_engine_thread(move || unsafe { margen_textshape_family_name_hash(name.as_ptr().cast(), name.len()) })
}
