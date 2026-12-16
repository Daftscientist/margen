//! Strings across the ABI: UTF-8 with an explicit length, borrowed going in ([`Str`], [`StrSlice`]) and owned
//! coming out ([`OwnedString`], [`StringArray`]).

use std::ffi::c_char;
use std::fmt;
use std::marker::PhantomData;

use crate::sys;

/// `margen_str`: a borrowed string passed into the engine for the duration of one call.
///
/// Null ([`Str::NULL`], for a `DOMString?` argument that is null) and empty (`Str::from("")`) are different.
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Str<'a> {
    data: *const c_char,
    len: usize,
    _borrow: PhantomData<&'a [u8]>,
}

impl<'a> Str<'a> {
    /// The null string.
    pub const NULL: Str<'static> = Str { data: std::ptr::null(), len: 0, _borrow: PhantomData };

    /// Borrow `text`.
    pub const fn new(text: &'a str) -> Self {
        Str { data: text.as_ptr().cast(), len: text.len(), _borrow: PhantomData }
    }

    /// Borrow bytes that may not be valid UTF-8; the engine replaces invalid sequences with U+FFFD.
    pub const fn from_bytes(bytes: &'a [u8]) -> Self {
        Str { data: bytes.as_ptr().cast(), len: bytes.len(), _borrow: PhantomData }
    }

    /// `None` becomes the null string.
    pub fn from_option(text: Option<&'a str>) -> Self {
        text.map_or(Str::NULL, Str::new)
    }

    pub fn is_null(&self) -> bool {
        self.data.is_null()
    }

    /// The bytes, or `None` for the null string.
    pub fn as_bytes(&self) -> Option<&'a [u8]> {
        // SAFETY: a non-null Str always borrows `len` bytes for 'a (its constructors guarantee it).
        (!self.data.is_null()).then(|| unsafe { std::slice::from_raw_parts(self.data.cast(), self.len) })
    }
}

impl<'a> From<&'a str> for Str<'a> {
    fn from(text: &'a str) -> Self {
        Str::new(text)
    }
}

impl<'a> From<Option<&'a str>> for Str<'a> {
    fn from(text: Option<&'a str>) -> Self {
        Str::from_option(text)
    }
}

impl fmt::Debug for Str<'_> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self.as_bytes() {
            Some(bytes) => fmt::Debug::fmt(&String::from_utf8_lossy(bytes), f),
            None => f.write_str("null"),
        }
    }
}

/// `margen_str_slice`: a borrowed list of borrowed strings, for `sequence<DOMString>` arguments.
#[repr(C)]
#[derive(Clone, Copy, Debug)]
pub struct StrSlice<'a> {
    items: *const Str<'a>,
    len: usize,
    _borrow: PhantomData<&'a [Str<'a>]>,
}

impl<'a> StrSlice<'a> {
    /// The null list (an absent `sequence<DOMString>?`).
    pub const NULL: StrSlice<'static> = StrSlice { items: std::ptr::null(), len: 0, _borrow: PhantomData };

    pub fn new(items: &'a [Str<'a>]) -> Self {
        StrSlice { items: items.as_ptr(), len: items.len(), _borrow: PhantomData }
    }
}

/// Call `f` with `texts` as a [`StrSlice`]: the usual way to pass `&[&str]` to a `sequence<DOMString>` argument.
pub fn with_str_slice<R>(texts: &[&str], f: impl FnOnce(StrSlice<'_>) -> R) -> R {
    let items: Vec<Str<'_>> = texts.iter().map(|t| Str::new(t)).collect();
    f(StrSlice::new(&items))
}

/// `margen_string`: a string the engine gave the caller. Freed when dropped.
///
/// Its bytes are always valid UTF-8 (the engine guarantees it) and NUL-terminated.
#[repr(C)]
pub struct OwnedString {
    data: *mut c_char,
    len: usize,
}

impl OwnedString {
    /// True for the null string (a `DOMString?` result that is null).
    pub fn is_null(&self) -> bool {
        self.data.is_null()
    }

    /// The text, or `None` for the null string.
    pub fn as_str(&self) -> Option<&str> {
        if self.data.is_null() {
            return None;
        }
        // SAFETY: a non-null margen_string owns `len` bytes until it is freed.
        let bytes = unsafe { std::slice::from_raw_parts(self.data.cast::<u8>(), self.len) };
        // The engine only produces valid UTF-8; fall back to an empty string rather than trust a broken library.
        Some(std::str::from_utf8(bytes).unwrap_or_else(|_| {
            debug_assert!(false, "the engine returned invalid UTF-8");
            ""
        }))
    }

    /// The text as a Rust `String`, or `None` for the null string.
    pub fn into_option(self) -> Option<String> {
        self.as_str().map(str::to_owned)
    }

    /// The text as a Rust `String`; the null string becomes the empty string.
    pub fn into_string(self) -> String {
        self.as_str().unwrap_or_default().to_owned()
    }
}

impl Drop for OwnedString {
    fn drop(&mut self) {
        // SAFETY: the string is owned and freed exactly once, here. Freeing the null string is allowed.
        unsafe { sys::margen_string_free(sys::RawString { data: self.data, len: self.len }) }
    }
}

impl fmt::Debug for OwnedString {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self.as_str() {
            Some(text) => fmt::Debug::fmt(text, f),
            None => f.write_str("null"),
        }
    }
}

/// `margen_string_array`: a list of strings the engine gave the caller. Freed when dropped.
pub struct StringArray(sys::margen_string_array);

impl StringArray {
    /// Take ownership of an array returned by the engine.
    ///
    /// # Safety
    /// `array` must come from the engine and not be owned by anything else.
    pub unsafe fn from_raw(array: sys::margen_string_array) -> Self {
        StringArray(array)
    }

    pub fn len(&self) -> usize {
        self.0.len
    }

    pub fn is_empty(&self) -> bool {
        self.0.len == 0
    }

    /// The item at `index` (`None` for a null item).
    pub fn get(&self, index: usize) -> Option<&str> {
        assert!(index < self.0.len, "index {index} out of bounds ({})", self.0.len);
        // SAFETY: the array owns `len` items; each is a margen_string (same layout as OwnedString). Borrowing it
        // as an OwnedString reference does not move it, so it is not freed here.
        let item = unsafe { &*self.0.items.add(index).cast::<OwnedString>() };
        item.as_str()
    }

    /// Every item as a Rust `String` (null items become empty strings).
    pub fn to_vec(&self) -> Vec<String> {
        (0..self.len()).map(|i| self.get(i).unwrap_or_default().to_owned()).collect()
    }
}

impl Drop for StringArray {
    fn drop(&mut self) {
        // SAFETY: owned, freed exactly once.
        unsafe { sys::margen_string_array_free(sys::margen_string_array { items: self.0.items, len: self.0.len }) }
    }
}

impl fmt::Debug for StringArray {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_list().entries((0..self.len()).map(|i| self.get(i))).finish()
    }
}
