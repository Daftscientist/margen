//! Leaf libraries from the Rust ecosystem, each behind a cargo feature. See the README for what they are measured
//! against and why each is on or off by default.
#![no_std]

extern crate alloc;

#[cfg(feature = "encoding")]
pub mod encoding;

#[cfg(feature = "fonts")]
pub mod fonts;

#[cfg(any(
    feature = "unicode-bidi",
    feature = "unicode-case",
    feature = "unicode-graphemes",
    feature = "unicode-lines",
    feature = "unicode-normalization",
    feature = "unicode-words"
))]
pub mod unicode;

#[cfg(feature = "url")]
pub mod url;
