//! Case mapping and case folding.

use alloc::string::String;
use icu_locale_core::LanguageIdentifier;

fn language_identifier(language: Option<&str>) -> LanguageIdentifier {
    language
        .and_then(|l| l.parse().ok())
        .unwrap_or(LanguageIdentifier::UNKNOWN)
}

/// Full uppercase mapping (`ß` becomes `SS`), tailored to a language such as `tr` or `lt` when given.
pub fn to_uppercase(text: &str, language: Option<&str>) -> String {
    let id = language_identifier(language);
    icu_casemap::CaseMapper::new()
        .uppercase_to_string(text, &id)
        .into_owned()
}

/// Full lowercase mapping, including the final-sigma rule, tailored to a language when given.
pub fn to_lowercase(text: &str, language: Option<&str>) -> String {
    let id = language_identifier(language);
    icu_casemap::CaseMapper::new()
        .lowercase_to_string(text, &id)
        .into_owned()
}

/// Case folding, for caseless comparison. `turkic` selects the Turkish and Azeri treatment of `I` and `i`.
pub fn case_fold(text: &str, turkic: bool) -> String {
    let mapper = icu_casemap::CaseMapper::new();
    if turkic {
        mapper.fold_turkic_string(text).into_owned()
    } else {
        mapper.fold_string(text).into_owned()
    }
}
