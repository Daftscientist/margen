//! Normalization forms (UAX #15).

use alloc::borrow::Cow;

/// A Unicode normalization form.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Normalization {
    Nfc,
    Nfd,
    Nfkc,
    Nfkd,
}

/// Normalize `text`. Borrowed when it already is in the form.
pub fn normalize(text: &str, form: Normalization) -> Cow<'_, str> {
    use icu_normalizer::{ComposingNormalizer, DecomposingNormalizer};
    match form {
        Normalization::Nfc => ComposingNormalizer::new_nfc().normalize(text),
        Normalization::Nfkc => ComposingNormalizer::new_nfkc().normalize(text),
        Normalization::Nfd => DecomposingNormalizer::new_nfd().normalize(text),
        Normalization::Nfkd => DecomposingNormalizer::new_nfkd().normalize(text),
    }
}

/// Whether `text` is already in `form`.
pub fn is_normalized(text: &str, form: Normalization) -> bool {
    use icu_normalizer::{ComposingNormalizer, DecomposingNormalizer};
    match form {
        Normalization::Nfc => ComposingNormalizer::new_nfc().is_normalized(text),
        Normalization::Nfkc => ComposingNormalizer::new_nfkc().is_normalized(text),
        Normalization::Nfd => DecomposingNormalizer::new_nfd().is_normalized(text),
        Normalization::Nfkd => DecomposingNormalizer::new_nfkd().is_normalized(text),
    }
}
