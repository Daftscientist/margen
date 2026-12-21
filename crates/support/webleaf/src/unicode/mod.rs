//! Unicode text algorithms from ICU4X: line breaking, grapheme, word and sentence segmentation, normalisation, case
//! mapping and the bidirectional algorithm (the `unicode-bidi` crate driven by ICU4X's character data).
//!
//! All data is compiled into the library: no data file is read and no operating system service (or locale database)
//! is asked, so a string breaks, folds and orders the same way on every platform.
//!
//! Each algorithm is its own cargo feature, because each was measured on its own against ICU (the library WebKit uses)
//! and adopted or not on that result: see the README.

#[cfg(feature = "unicode-bidi")]
mod bidi;
#[cfg(feature = "unicode-case")]
mod case;
#[cfg(feature = "unicode-graphemes")]
mod graphemes;
#[cfg(feature = "unicode-lines")]
mod lines;
#[cfg(feature = "unicode-normalization")]
mod normalization;
#[cfg(feature = "unicode-words")]
mod words;

#[cfg(feature = "unicode-bidi")]
pub use bidi::*;
#[cfg(feature = "unicode-case")]
pub use case::*;
#[cfg(feature = "unicode-graphemes")]
pub use graphemes::*;
#[cfg(feature = "unicode-lines")]
pub use lines::*;
#[cfg(feature = "unicode-normalization")]
pub use normalization::*;
#[cfg(feature = "unicode-words")]
pub use words::*;
