//! The user's language, as the application tells it to the engine.
//!
//! The engine shows some words by itself: the labels of form controls ("Submit", "Choose File"), validation
//! messages ("Fill out this field", "Use at least 5 characters"), the default text of `<summary>` ("Details") and
//! accessibility labels. It also writes numbers and dates for the user: the value of an `<input type=number>` as a
//! user would type it, the fields of date and time inputs. Only the application knows the user's language, so it
//! can install two providers:
//!
//! - [`UserStrings`] translates the engine's English strings;
//! - [`LocaleProvider`] describes how a locale writes numbers and dates, as [`LocaleData`].
//!
//! Both are optional. Without them the engine shows WebKit's English strings and uses a plain locale: ASCII digits,
//! a `.` decimal separator, ISO-style date patterns (`yyyy-MM-dd`, `HH:mm`) and English month names.
//!
//! Providers are process-wide and are called on whichever thread runs the engine, so they must be `Send + Sync`.
//! Install them before creating documents: a document asks for each locale once and keeps it.
//!
//! ```
//! use domtree::localization::{self, LocaleData, LocaleProvider, UserStrings};
//!
//! struct French;
//! impl UserStrings for French {
//!     fn translate(&self, english: &str, _context: Option<&str>) -> Option<String> {
//!         match english {
//!             "Submit" => Some("Envoyer".into()),
//!             "Fill out this field" => Some("Veuillez renseigner ce champ.".into()),
//!             _ => None, // keep the English
//!         }
//!     }
//! }
//! impl LocaleProvider for French {
//!     fn locale(&self, identifier: &str) -> Option<LocaleData> {
//!         identifier.starts_with("fr").then(|| LocaleData {
//!             decimal_separator: Some(",".into()),
//!             group_separator: Some("\u{202f}".into()),
//!             date_format: Some("dd/MM/y".into()),
//!             ..LocaleData::with_ascii_digits()
//!         })
//!     }
//! }
//!
//! localization::set_user_strings(French);
//! localization::set_locale_provider(French);
//! // ... create documents ...
//! localization::clear_user_strings();
//! localization::clear_locale_provider();
//! ```
//!
//! The same functions are available to C hosts in `margen/localization.h` (this crate's include directory,
//! `DEP_MARGEN_DOMTREE_INCLUDE` for crates that depend on it).

use std::ffi::c_void;

use margen_abi::sys::margen_free_fn;
use margen_abi::{callback, Str};

/// Translates the engine's English strings.
pub trait UserStrings: Send + Sync + 'static {
    /// The text to show for `english`, or `None` to show the English. `context` is `None`, or a short note that
    /// tells apart strings with the same English (`"Submit (input element)"`), as gettext's message contexts do.
    ///
    /// Some strings are `printf` formats (`"Value must be less than or equal to %s"`). A translation of one is
    /// used only if its conversions read the same arguments as the English (the same types, in the same order, or
    /// with the same positions when written as `%1$s`, `%2$d`); otherwise the English is shown.
    fn translate(&self, english: &str, context: Option<&str>) -> Option<String>;

    /// The text to show for a message about `count` things, or `None` to show the English: `singular` and
    /// `plural` are the English forms (`"Use at least one character"`, `"Use at least %d characters"`); answer
    /// with the form your language uses for `count`. `%d` in the answer is replaced with the count; an answer with
    /// any other `%` conversion (except `%%`) is not used. The default keeps the English.
    fn translate_plural(&self, singular: &str, plural: &str, count: u64) -> Option<String> {
        let _ = (singular, plural, count);
        None
    }
}

/// How a locale writes numbers and dates. Members left `None` keep the plain locale's value.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct LocaleData {
    /// The ten digits, zero first. Numbers are written in the locale's way only when the digits and the decimal
    /// separator are given.
    pub digits: Option<[String; 10]>,
    pub decimal_separator: Option<String>,
    pub group_separator: Option<String>,
    pub positive_prefix: Option<String>,
    pub positive_suffix: Option<String>,
    /// `"-"` in English (the default when the locale gives no sign at all).
    pub negative_prefix: Option<String>,
    pub negative_suffix: Option<String>,
    /// Day, month and year, as a [Unicode LDML pattern](https://unicode.org/reports/tr35/tr35-dates.html#Date_Format_Patterns): `"dd/MM/y"`.
    pub date_format: Option<String>,
    /// Month and year: `"MMMM y"`.
    pub month_format: Option<String>,
    /// Month and year with a short month: `"MMM y"`.
    pub short_month_format: Option<String>,
    /// Hours, minutes and seconds: `"HH:mm:ss"`.
    pub time_format: Option<String>,
    /// Hours and minutes: `"HH:mm"`.
    pub short_time_format: Option<String>,
    pub date_time_format_with_seconds: Option<String>,
    pub date_time_format_without_seconds: Option<String>,
    /// January first.
    pub month_labels: Option<[String; 12]>,
    pub short_month_labels: Option<[String; 12]>,
    /// The names on their own rather than inside a date (some languages inflect them).
    pub stand_alone_month_labels: Option<[String; 12]>,
    pub short_stand_alone_month_labels: Option<[String; 12]>,
    /// AM, then PM.
    pub am_pm_labels: Option<[String; 2]>,
    pub writing_direction: WritingDirection,
}

impl LocaleData {
    /// Locale data with the digits `0` to `9` and nothing else, to fill in with `..LocaleData::with_ascii_digits()`.
    pub fn with_ascii_digits() -> LocaleData {
        LocaleData { digits: Some(std::array::from_fn(|digit| digit.to_string())), ..LocaleData::default() }
    }
}

/// A locale's writing direction.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum WritingDirection {
    /// Not given: the engine decides from the content.
    #[default]
    Default,
    LeftToRight,
    RightToLeft,
}

/// Describes locales.
pub trait LocaleProvider: Send + Sync + 'static {
    /// The data of the locale `identifier` (a BCP 47 language tag such as `"fr-FR"`, empty for the default
    /// language), or `None` to use the plain locale.
    fn locale(&self, identifier: &str) -> Option<LocaleData>;
}

/// Install a user-strings provider, replacing any other. The previous one is dropped once no call into it is in
/// progress.
pub fn set_user_strings(provider: impl UserStrings) {
    let provider: Box<dyn UserStrings> = Box::new(provider);
    let (user_data, free_user_data) = callback::into_user_data(provider);
    let raw = sys::margen_user_strings { invoke: translate_trampoline, user_data, free_user_data };
    // SAFETY: the struct is valid for the call; the engine copies it and frees the user data once.
    unsafe { sys::margen_localization_set_user_strings(&raw) };
}

/// Remove the user-strings provider: the engine shows its English strings again.
pub fn clear_user_strings() {
    // SAFETY: null removes the provider.
    unsafe { sys::margen_localization_set_user_strings(std::ptr::null()) };
}

/// Install a locale provider, replacing any other. The previous one is dropped once no call into it is in progress.
pub fn set_locale_provider(provider: impl LocaleProvider) {
    let provider: Box<dyn LocaleProvider> = Box::new(provider);
    let (user_data, free_user_data) = callback::into_user_data(provider);
    let raw = sys::margen_locale_provider { invoke: locale_trampoline, user_data, free_user_data };
    // SAFETY: as in set_user_strings.
    unsafe { sys::margen_localization_set_locale_provider(&raw) };
}

/// Remove the locale provider: the engine uses the plain locale again.
pub fn clear_locale_provider() {
    // SAFETY: null removes the provider.
    unsafe { sys::margen_localization_set_locale_provider(std::ptr::null()) };
}

/// A borrowed engine string as `&str`: `None` for null. The engine passes valid UTF-8.
fn text<'a>(s: Str<'a>) -> Option<&'a str> {
    s.as_bytes().map(|bytes| std::str::from_utf8(bytes).unwrap_or_default())
}

unsafe extern "C" fn translate_trampoline(
    user_data: *mut c_void,
    english: Str<'_>,
    context: Str<'_>,
    english_plural: Str<'_>,
    count: u64,
    out: *mut sys::margen_text_out,
) {
    callback::call::<Box<dyn UserStrings>, _>(user_data, |provider| {
        let english = text(english).unwrap_or_default();
        let answer = match text(english_plural) {
            Some(plural) => provider.translate_plural(english, plural, count),
            None => provider.translate(english, text(context)),
        };
        if let Some(answer) = answer {
            // SAFETY: `out` is valid for the duration of this call.
            unsafe { sys::margen_text_out_set(out, Str::new(&answer)) };
        }
    })
}

unsafe extern "C" fn locale_trampoline(user_data: *mut c_void, identifier: Str<'_>, out: *mut sys::margen_locale_out) {
    callback::call::<Box<dyn LocaleProvider>, _>(user_data, |provider| {
        let Some(data) = provider.locale(text(identifier).unwrap_or_default()) else {
            return;
        };
        // SAFETY (every call below): `out` is valid for the duration of this call, and the fields and indexes are
        // the ones the header defines, so the calls cannot fail.
        let set = |field: u32, index: u32, value: &str| unsafe {
            sys::margen_locale_out_set(out, field, index, Str::new(value));
        };
        let set_all = |field: u32, values: &[String]| {
            for (index, value) in values.iter().enumerate() {
                set(field, index as u32, value);
            }
        };
        if let Some(digits) = &data.digits {
            set_all(sys::MARGEN_LOCALE_DIGIT, digits);
        }
        for (field, value) in [
            (sys::MARGEN_LOCALE_DECIMAL_SEPARATOR, &data.decimal_separator),
            (sys::MARGEN_LOCALE_GROUP_SEPARATOR, &data.group_separator),
            (sys::MARGEN_LOCALE_POSITIVE_PREFIX, &data.positive_prefix),
            (sys::MARGEN_LOCALE_POSITIVE_SUFFIX, &data.positive_suffix),
            (sys::MARGEN_LOCALE_NEGATIVE_PREFIX, &data.negative_prefix),
            (sys::MARGEN_LOCALE_NEGATIVE_SUFFIX, &data.negative_suffix),
            (sys::MARGEN_LOCALE_DATE_FORMAT, &data.date_format),
            (sys::MARGEN_LOCALE_MONTH_FORMAT, &data.month_format),
            (sys::MARGEN_LOCALE_SHORT_MONTH_FORMAT, &data.short_month_format),
            (sys::MARGEN_LOCALE_TIME_FORMAT, &data.time_format),
            (sys::MARGEN_LOCALE_SHORT_TIME_FORMAT, &data.short_time_format),
            (sys::MARGEN_LOCALE_DATE_TIME_FORMAT_WITH_SECONDS, &data.date_time_format_with_seconds),
            (sys::MARGEN_LOCALE_DATE_TIME_FORMAT_WITHOUT_SECONDS, &data.date_time_format_without_seconds),
        ] {
            if let Some(value) = value {
                set(field, 0, value);
            }
        }
        for (field, labels) in [
            (sys::MARGEN_LOCALE_MONTH_LABEL, &data.month_labels),
            (sys::MARGEN_LOCALE_SHORT_MONTH_LABEL, &data.short_month_labels),
            (sys::MARGEN_LOCALE_STAND_ALONE_MONTH_LABEL, &data.stand_alone_month_labels),
            (sys::MARGEN_LOCALE_SHORT_STAND_ALONE_MONTH_LABEL, &data.short_stand_alone_month_labels),
        ] {
            if let Some(labels) = labels {
                set_all(field, labels);
            }
        }
        if let Some(labels) = &data.am_pm_labels {
            set_all(sys::MARGEN_LOCALE_AM_PM_LABEL, labels);
        }
        let direction = match data.writing_direction {
            WritingDirection::Default => sys::MARGEN_WRITING_DIRECTION_DEFAULT,
            WritingDirection::LeftToRight => sys::MARGEN_WRITING_DIRECTION_LEFT_TO_RIGHT,
            WritingDirection::RightToLeft => sys::MARGEN_WRITING_DIRECTION_RIGHT_TO_LEFT,
        };
        // SAFETY: as above.
        unsafe { sys::margen_locale_out_set_writing_direction(out, direction) };
    })
}

/// The raw declarations of `margen/localization.h`.
#[allow(non_camel_case_types)]
pub mod sys {
    use super::*;
    use margen_abi::sys::margen_status;

    /// Where a user-strings provider writes its answer (opaque).
    #[repr(C)]
    pub struct margen_text_out {
        _private: [u8; 0],
    }

    /// Where a locale provider writes its answer (opaque).
    #[repr(C)]
    pub struct margen_locale_out {
        _private: [u8; 0],
    }

    pub type margen_user_strings_fn =
        unsafe extern "C" fn(user_data: *mut c_void, english: Str<'_>, context: Str<'_>, english_plural: Str<'_>, count: u64, out: *mut margen_text_out);

    #[repr(C)]
    pub struct margen_user_strings {
        pub invoke: margen_user_strings_fn,
        pub user_data: *mut c_void,
        pub free_user_data: margen_free_fn,
    }

    pub type margen_locale_provider_fn = unsafe extern "C" fn(user_data: *mut c_void, locale_identifier: Str<'_>, out: *mut margen_locale_out);

    #[repr(C)]
    pub struct margen_locale_provider {
        pub invoke: margen_locale_provider_fn,
        pub user_data: *mut c_void,
        pub free_user_data: margen_free_fn,
    }

    pub type margen_locale_field = u32;
    pub const MARGEN_LOCALE_DIGIT: margen_locale_field = 0;
    pub const MARGEN_LOCALE_DECIMAL_SEPARATOR: margen_locale_field = 1;
    pub const MARGEN_LOCALE_GROUP_SEPARATOR: margen_locale_field = 2;
    pub const MARGEN_LOCALE_POSITIVE_PREFIX: margen_locale_field = 3;
    pub const MARGEN_LOCALE_POSITIVE_SUFFIX: margen_locale_field = 4;
    pub const MARGEN_LOCALE_NEGATIVE_PREFIX: margen_locale_field = 5;
    pub const MARGEN_LOCALE_NEGATIVE_SUFFIX: margen_locale_field = 6;
    pub const MARGEN_LOCALE_DATE_FORMAT: margen_locale_field = 7;
    pub const MARGEN_LOCALE_MONTH_FORMAT: margen_locale_field = 8;
    pub const MARGEN_LOCALE_SHORT_MONTH_FORMAT: margen_locale_field = 9;
    pub const MARGEN_LOCALE_TIME_FORMAT: margen_locale_field = 10;
    pub const MARGEN_LOCALE_SHORT_TIME_FORMAT: margen_locale_field = 11;
    pub const MARGEN_LOCALE_DATE_TIME_FORMAT_WITH_SECONDS: margen_locale_field = 12;
    pub const MARGEN_LOCALE_DATE_TIME_FORMAT_WITHOUT_SECONDS: margen_locale_field = 13;
    pub const MARGEN_LOCALE_MONTH_LABEL: margen_locale_field = 14;
    pub const MARGEN_LOCALE_SHORT_MONTH_LABEL: margen_locale_field = 15;
    pub const MARGEN_LOCALE_STAND_ALONE_MONTH_LABEL: margen_locale_field = 16;
    pub const MARGEN_LOCALE_SHORT_STAND_ALONE_MONTH_LABEL: margen_locale_field = 17;
    pub const MARGEN_LOCALE_AM_PM_LABEL: margen_locale_field = 18;

    pub type margen_writing_direction = u32;
    pub const MARGEN_WRITING_DIRECTION_DEFAULT: margen_writing_direction = 0;
    pub const MARGEN_WRITING_DIRECTION_LEFT_TO_RIGHT: margen_writing_direction = 1;
    pub const MARGEN_WRITING_DIRECTION_RIGHT_TO_LEFT: margen_writing_direction = 2;

    extern "C" {
        pub fn margen_text_out_set(out: *mut margen_text_out, text: Str<'_>);
        pub fn margen_localization_set_user_strings(provider: *const margen_user_strings);
        pub fn margen_locale_out_set(out: *mut margen_locale_out, field: margen_locale_field, index: u32, value: Str<'_>) -> margen_status;
        pub fn margen_locale_out_set_writing_direction(out: *mut margen_locale_out, direction: margen_writing_direction) -> margen_status;
        pub fn margen_localization_set_locale_provider(provider: *const margen_locale_provider);
    }
}
