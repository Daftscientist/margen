//! The user's language: providers installed through the Rust API (and, in `c_tests_pass`, the C API) change what
//! the engine's own string and locale functions return, and without providers those functions give WebKit's
//! English and the plain locale.
//!
//! The engine is read through the test fixture (`tests/fixture/localization_fixture.h`), which calls the WebCore
//! functions an element would call (`submitButtonDefaultLabel()`, `Locale::convertToLocalizedNumber()`, ...).
//! Providers are process-wide, so every test runs on the one document thread, one at a time.

use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::mpsc::{channel, Sender};
use std::sync::{Arc, Mutex, OnceLock};

use domtree::localization::{self, LocaleData, LocaleProvider, UserStrings, WritingDirection};
use margen_abi::{OwnedString, Str};

#[allow(non_camel_case_types)]
mod fixture {
    use margen_abi::{OwnedString, Str};

    #[link(name = "margen_domtree_test_fixture", kind = "static")]
    extern "C" {
        pub fn margen_test_localization_initialize() -> bool;
        pub fn margen_test_submit_button_label() -> OwnedString;
        pub fn margen_test_input_alt_text() -> OwnedString;
        pub fn margen_test_reset_button_label() -> OwnedString;
        pub fn margen_test_choose_file_label() -> OwnedString;
        pub fn margen_test_details_summary_text() -> OwnedString;
        pub fn margen_test_value_missing_message() -> OwnedString;
        pub fn margen_test_too_short_message(min_length: i32) -> OwnedString;
        pub fn margen_test_too_long_message(max_length: i32) -> OwnedString;
        pub fn margen_test_range_overflow_message(maximum: Str<'_>) -> OwnedString;
        pub fn margen_test_step_mismatch_message(base: Str<'_>, step: Str<'_>) -> OwnedString;
        pub fn margen_test_month_field_label() -> OwnedString;
        pub fn margen_test_localize_number(locale: Str<'_>, number: Str<'_>) -> OwnedString;
        pub fn margen_test_delocalize_number(locale: Str<'_>, localized: Str<'_>) -> OwnedString;
        pub fn margen_test_decimal_separator(locale: Str<'_>) -> OwnedString;
        pub fn margen_test_month_label(locale: Str<'_>, month: u32) -> OwnedString;
        pub fn margen_test_am_pm_label(locale: Str<'_>, index: u32) -> OwnedString;
        pub fn margen_test_writing_direction(locale: Str<'_>) -> u32;
        pub fn margen_test_format_date(locale: Str<'_>, value: Str<'_>) -> OwnedString;
        pub fn margen_test_format_time(locale: Str<'_>, value: Str<'_>, short_format: bool) -> OwnedString;
        pub fn margen_test_format_month(locale: Str<'_>, value: Str<'_>, short_format: bool) -> OwnedString;
        pub fn margen_test_details_shadow_style_sheet() -> OwnedString;
    }

    #[link(name = "margen_domtree_c_tests", kind = "static")]
    extern "C" {
        /// Runs the C tests and returns the number of failed checks (each is printed to stderr).
        pub fn margen_localization_c_tests() -> std::ffi::c_int;
    }
}

type Job = Box<dyn FnOnce() + Send>;

/// Run `f` on the document thread, after any other test's job: the providers are process-wide, so tests that
/// install them must not overlap.
fn on_document_thread<R: Send + 'static>(f: impl FnOnce() -> R + Send + 'static) -> R {
    static JOBS: OnceLock<Mutex<Sender<Job>>> = OnceLock::new();
    static ONE_AT_A_TIME: Mutex<()> = Mutex::new(());
    let _turn = ONE_AT_A_TIME.lock().unwrap_or_else(|poisoned| poisoned.into_inner());
    let jobs = JOBS.get_or_init(|| {
        let (send, receive) = channel::<Job>();
        std::thread::Builder::new()
            .name("document".into())
            .spawn(move || {
                assert!(unsafe { fixture::margen_test_localization_initialize() }, "this thread must become the document thread");
                for job in receive {
                    job();
                }
            })
            .expect("spawn the document thread");
        Mutex::new(send)
    });
    let (send_result, receive_result) = channel();
    let job: Job = Box::new(move || {
        let result = std::panic::catch_unwind(std::panic::AssertUnwindSafe(f));
        // Whatever the test did, leave the engine with no providers for the next one.
        localization::clear_user_strings();
        localization::clear_locale_provider();
        let _ = send_result.send(result);
    });
    jobs.lock().unwrap().send(job).expect("the document thread is running");
    match receive_result.recv().expect("the job finished") {
        Ok(value) => value,
        Err(panic) => std::panic::resume_unwind(panic),
    }
}

fn text(s: OwnedString) -> Option<String> {
    s.into_option()
}

fn engine(f: unsafe extern "C" fn() -> OwnedString) -> String {
    text(unsafe { f() }).expect("the engine returned a string")
}

fn localize(locale: &str, number: &str) -> String {
    text(unsafe { fixture::margen_test_localize_number(Str::new(locale), Str::new(number)) }).unwrap()
}

fn delocalize(locale: &str, localized: &str) -> String {
    text(unsafe { fixture::margen_test_delocalize_number(Str::new(locale), Str::new(localized)) }).unwrap()
}

fn date(locale: &str, value: &str) -> Option<String> {
    text(unsafe { fixture::margen_test_format_date(Str::new(locale), Str::new(value)) })
}

fn time(locale: &str, value: &str, short: bool) -> Option<String> {
    text(unsafe { fixture::margen_test_format_time(Str::new(locale), Str::new(value), short) })
}

fn month(locale: &str, value: &str, short: bool) -> Option<String> {
    text(unsafe { fixture::margen_test_format_month(Str::new(locale), Str::new(value), short) })
}

fn month_label(locale: &str, index: u32) -> String {
    text(unsafe { fixture::margen_test_month_label(Str::new(locale), index) }).unwrap()
}

#[test]
fn without_providers_the_engine_shows_webkits_english() {
    on_document_thread(|| {
        assert_eq!(engine(fixture::margen_test_submit_button_label), "Submit");
        assert_eq!(engine(fixture::margen_test_input_alt_text), "Submit");
        assert_eq!(engine(fixture::margen_test_reset_button_label), "Reset");
        assert_eq!(engine(fixture::margen_test_choose_file_label), "Choose File");
        assert_eq!(engine(fixture::margen_test_details_summary_text), "Details");
        assert_eq!(engine(fixture::margen_test_value_missing_message), "Fill out this field");
        assert_eq!(engine(fixture::margen_test_month_field_label), "month");
        // The GTK port's English, with a singular form.
        assert_eq!(text(unsafe { fixture::margen_test_too_short_message(1) }).unwrap(), "Use at least one character");
        assert_eq!(text(unsafe { fixture::margen_test_too_short_message(5) }).unwrap(), "Use at least 5 characters");
        assert_eq!(text(unsafe { fixture::margen_test_too_long_message(0) }).unwrap(), "Use no more than 0 characters");
        // Formatted messages.
        assert_eq!(text(unsafe { fixture::margen_test_range_overflow_message(Str::new("10")) }).unwrap(), "Value must be less than or equal to 10");
        assert_eq!(
            text(unsafe { fixture::margen_test_step_mismatch_message(Str::new("0"), Str::new("0.5")) }).unwrap(),
            "Enter a valid value"
        );
    });
}

#[test]
fn without_providers_the_locale_is_plain() {
    on_document_thread(|| {
        for locale in ["", "en-US", "fr-FR", "ar"] {
            assert_eq!(localize(locale, "-1234.5"), "-1234.5", "{locale}");
            assert_eq!(delocalize(locale, " 1234.5 "), "1234.5", "{locale}");
            assert_eq!(date(locale, "2026-12-17").as_deref(), Some("2026-12-17"), "{locale}");
            assert_eq!(time(locale, "09:05:30", false).as_deref(), Some("09:05:30"), "{locale}");
            assert_eq!(time(locale, "09:05", true).as_deref(), Some("09:05"), "{locale}");
            assert_eq!(month(locale, "2026-02", false).as_deref(), Some("2026-02"), "{locale}");
            assert_eq!(month_label(locale, 0), "January");
            assert_eq!(month_label(locale, 11), "December");
            assert_eq!(text(unsafe { fixture::margen_test_am_pm_label(Str::new(locale), 1) }).unwrap(), "PM");
            assert_eq!(unsafe { fixture::margen_test_writing_direction(Str::new(locale)) }, localization::sys::MARGEN_WRITING_DIRECTION_DEFAULT);
        }
        assert_eq!(date("", "not a date"), None);
    });
}

/// German strings, counting the calls it answers.
struct German {
    calls: Arc<AtomicUsize>,
}

impl UserStrings for German {
    fn translate(&self, english: &str, context: Option<&str>) -> Option<String> {
        self.calls.fetch_add(1, Ordering::SeqCst);
        match (english, context) {
            ("Submit", None) => Some("Senden".into()),
            ("Submit", Some("Submit (input element)")) => Some("Absenden".into()),
            ("Fill out this field", None) => Some("Füllen Sie dieses Feld aus.".into()),
            ("Value must be less than or equal to %s", None) => Some("Der Wert muss kleiner oder gleich %s sein.".into()),
            // A translation that reads an int where the engine passes a string: not used.
            ("Value must be greater than or equal to %s", None) => Some("Mindestens %d".into()),
            _ => None,
        }
    }

    fn translate_plural(&self, singular: &str, plural: &str, count: u64) -> Option<String> {
        assert_eq!((singular, plural), ("Use at least one character", "Use at least %d characters"));
        Some(if count == 1 { "Mindestens ein Zeichen".into() } else { "Mindestens %d Zeichen".into() })
    }
}

#[test]
fn a_user_strings_provider_translates_what_the_engine_shows() {
    on_document_thread(|| {
        let calls = Arc::new(AtomicUsize::new(0));
        localization::set_user_strings(German { calls: calls.clone() });
        assert_eq!(engine(fixture::margen_test_submit_button_label), "Senden");
        // The same English with a context (the alt text of an image input) is told apart.
        assert_eq!(engine(fixture::margen_test_input_alt_text), "Absenden");
        assert_eq!(engine(fixture::margen_test_value_missing_message), "Füllen Sie dieses Feld aus.");
        // Not translated by the provider: the English stays.
        assert_eq!(engine(fixture::margen_test_reset_button_label), "Reset");
        assert_eq!(engine(fixture::margen_test_details_summary_text), "Details");
        // Plurals.
        assert_eq!(text(unsafe { fixture::margen_test_too_short_message(1) }).unwrap(), "Mindestens ein Zeichen");
        assert_eq!(text(unsafe { fixture::margen_test_too_short_message(8) }).unwrap(), "Mindestens 8 Zeichen");
        // Formats: used when the conversions match, ignored when they do not.
        assert_eq!(
            text(unsafe { fixture::margen_test_range_overflow_message(Str::new("10")) }).unwrap(),
            "Der Wert muss kleiner oder gleich 10 sein."
        );
        assert_eq!(calls.load(Ordering::SeqCst), 6);

        localization::clear_user_strings();
        assert_eq!(engine(fixture::margen_test_submit_button_label), "Submit");
        assert_eq!(calls.load(Ordering::SeqCst), 6, "a removed provider is not called");
    });
}

struct Strict;

impl UserStrings for Strict {
    fn translate(&self, english: &str, _context: Option<&str>) -> Option<String> {
        match english {
            // A wrong argument type, or an extra argument: each falls back to the English.
            "Value must be greater than or equal to %s" => Some("Mindestens %d".into()),
            "Value must be less than or equal to %s" => Some("%s und %s".into()),
            _ => None,
        }
    }

    fn translate_plural(&self, _singular: &str, _plural: &str, _count: u64) -> Option<String> {
        // Only %d may appear in a plural.
        Some("%s Zeichen".into())
    }
}

#[test]
fn translations_cannot_change_the_arguments_a_format_reads() {
    on_document_thread(|| {
        localization::set_user_strings(Strict);
        assert_eq!(
            text(unsafe { fixture::margen_test_range_overflow_message(Str::new("10")) }).unwrap(),
            "Value must be less than or equal to 10"
        );
        assert_eq!(text(unsafe { fixture::margen_test_too_short_message(3) }).unwrap(), "Use at least 3 characters");
    });
}

struct Locales;

impl LocaleProvider for Locales {
    fn locale(&self, identifier: &str) -> Option<LocaleData> {
        match identifier {
            "fr-FR" => Some(LocaleData {
                decimal_separator: Some(",".into()),
                group_separator: Some("\u{202f}".into()),
                date_format: Some("dd/MM/yyyy".into()),
                short_time_format: Some("HH 'h' mm".into()),
                month_format: Some("MMMM yyyy".into()),
                month_labels: Some(
                    ["janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre"]
                        .map(String::from),
                ),
                ..LocaleData::with_ascii_digits()
            }),
            "ar-EG" => Some(LocaleData {
                digits: Some(["٠", "١", "٢", "٣", "٤", "٥", "٦", "٧", "٨", "٩"].map(String::from)),
                decimal_separator: Some("٫".into()),
                negative_prefix: Some("\u{61c}-".into()),
                am_pm_labels: Some(["ص", "م"].map(String::from)),
                writing_direction: WritingDirection::RightToLeft,
                ..LocaleData::default()
            }),
            // Digits without a decimal separator: numbers stay plain. A short list of names is ignored.
            "xx" => Some(LocaleData {
                month_labels: None,
                short_month_labels: None,
                date_format: Some("yyyy/MM/dd".into()),
                ..LocaleData::with_ascii_digits()
            }),
            _ => None,
        }
    }
}

#[test]
fn a_locale_provider_changes_how_numbers_and_dates_are_written() {
    on_document_thread(|| {
        localization::set_locale_provider(Locales);

        assert_eq!(localize("fr-FR", "1234.5"), "1234,5");
        assert_eq!(localize("fr-FR", "-0.25"), "-0,25");
        assert_eq!(delocalize("fr-FR", "1234,5"), "1234.5");
        assert_eq!(text(unsafe { fixture::margen_test_decimal_separator(Str::new("fr-FR")) }).unwrap(), ",");
        assert_eq!(date("fr-FR", "2026-12-17").as_deref(), Some("17/12/2026"));
        assert_eq!(time("fr-FR", "09:05", true).as_deref(), Some("09 h 05"));
        // Not given by the provider: the plain pattern.
        assert_eq!(time("fr-FR", "09:05:30", false).as_deref(), Some("09:05:30"));
        assert_eq!(month("fr-FR", "2026-02", false).as_deref(), Some("février 2026"));
        assert_eq!(month_label("fr-FR", 7), "août");

        assert_eq!(localize("ar-EG", "-12.5"), "\u{61c}-١٢٫٥");
        assert_eq!(delocalize("ar-EG", "\u{61c}-١٢٫٥"), "-12.5");
        assert_eq!(text(unsafe { fixture::margen_test_am_pm_label(Str::new("ar-EG"), 0) }).unwrap(), "ص");
        assert_eq!(
            unsafe { fixture::margen_test_writing_direction(Str::new("ar-EG")) },
            localization::sys::MARGEN_WRITING_DIRECTION_RIGHT_TO_LEFT
        );

        assert_eq!(localize("xx", "1234.5"), "1234.5");
        assert_eq!(date("xx", "2026-12-17").as_deref(), Some("2026/12/17"));
        assert_eq!(month_label("xx", 0), "January");

        // A locale the provider does not know is the plain one.
        assert_eq!(localize("de-DE", "1234.5"), "1234.5");
        assert_eq!(date("de-DE", "2026-12-17").as_deref(), Some("2026-12-17"));

        localization::clear_locale_provider();
        assert_eq!(localize("fr-FR", "1234.5"), "1234.5");
        assert_eq!(date("fr-FR", "2026-12-17").as_deref(), Some("2026-12-17"));
    });
}

/// Drops count how often a provider was released.
struct Counted(Arc<AtomicUsize>);

impl Drop for Counted {
    fn drop(&mut self) {
        self.0.fetch_add(1, Ordering::SeqCst);
    }
}

impl UserStrings for Counted {
    fn translate(&self, _english: &str, _context: Option<&str>) -> Option<String> {
        None
    }
}

#[test]
fn a_replaced_provider_is_dropped_once() {
    on_document_thread(|| {
        let drops = Arc::new(AtomicUsize::new(0));
        localization::set_user_strings(Counted(drops.clone()));
        assert_eq!(drops.load(Ordering::SeqCst), 0);
        localization::set_user_strings(Counted(drops.clone()));
        assert_eq!(drops.load(Ordering::SeqCst), 1);
        localization::clear_user_strings();
        assert_eq!(drops.load(Ordering::SeqCst), 2);
        localization::clear_user_strings();
        assert_eq!(drops.load(Ordering::SeqCst), 2);
    });
}

#[test]
fn the_details_element_has_its_shadow_style_sheet() {
    on_document_thread(|| {
        let sheet = engine(fixture::margen_test_details_shadow_style_sheet);
        assert!(sheet.starts_with(":host summary { display: list-item;"), "{sheet}");
        assert!(sheet.contains("list-style-type: disclosure-open"), "{sheet}");
    });
}

#[test]
fn c_tests_pass() {
    let failures = on_document_thread(|| unsafe { fixture::margen_localization_c_tests() });
    assert_eq!(failures, 0, "{failures} C check(s) failed; see stderr");
}
