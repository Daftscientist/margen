//! Family lists, generic families per script, scripts of locales.

use fontvalues::{family_name_hash, family_names_equal, script_for_locale, Family, FontDescription, FontRequest, GenericFamilies, GenericFamily, Script};

fn script(name: &str) -> Script {
    Script::from_name(name).unwrap_or_else(|| panic!("{name} is a script WebKit knows"))
}

#[test]
fn locales_map_to_their_scripts() {
    for (locale, expected) in [
        ("ar", "Arab"),
        ("en-US", "Latn"),
        ("ru", "Cyrl"),
        ("he", "Hebr"),
        ("hi", "Deva"),
        ("ko", "Hang"),
        ("ja", "Hrkt"),
        ("zh", "Hani"),
        ("zh-TW", "Hant"),
        ("zh-HK", "Hant"),
        ("zh-Hant", "Hant"),
        ("zh_Hans_CN", "Hans"),
        // An explicit script subtag wins over the language's usual script.
        ("sr-Latn", "Latn"),
        ("sr", "Cyrl"),
    ] {
        assert_eq!(script_for_locale(locale).name(), expected, "{locale}");
    }
    assert_eq!(script_for_locale("x-unknown"), Script::COMMON);
    assert_eq!(script_for_locale(""), Script::COMMON);
}

#[test]
fn script_names_follow_webkits_settings_keys() {
    assert_eq!(script("Arab").name(), "Arab");
    assert_eq!(script("arab"), script("ARAB"));
    assert_eq!(script("Zyyy"), Script::COMMON);
    // All Japanese scripts share one setting.
    assert_eq!(script("Hira"), script("Kana"));
    assert_eq!(script("Hira").name(), "Hrkt");
    assert_eq!(Script::from_name("Qqqq"), None);
}

#[test]
fn generic_families_per_script_fall_back_to_common() {
    let mut families = GenericFamilies::new();
    assert_eq!(families.get(GenericFamily::Serif, Script::COMMON), "");

    assert!(families.set(GenericFamily::Serif, Script::COMMON, "DejaVu Serif"));
    assert!(families.set(GenericFamily::Serif, script("Arab"), "Amiri"));
    assert!(!families.set(GenericFamily::Serif, script("Arab"), "Amiri"), "setting the same family again changes nothing");
    assert!(families.set(GenericFamily::Fixed, Script::COMMON, "DejaVu Sans Mono"));

    assert_eq!(families.get(GenericFamily::Serif, script("Arab")), "Amiri");
    assert_eq!(families.get(GenericFamily::Serif, script("Cyrl")), "DejaVu Serif");
    assert_eq!(families.get(GenericFamily::Fixed, script("Arab")), "DejaVu Sans Mono");
    assert_eq!(families.get(GenericFamily::SansSerif, script("Arab")), "");

    // Han text with no Han setting of its own uses a traditional or simplified Chinese setting before the common one.
    assert!(families.set(GenericFamily::Standard, script("Hant"), "Traditional"));
    assert!(families.set(GenericFamily::Standard, script("Hans"), "Simplified"));
    let han = families.get(GenericFamily::Standard, script("Hani"));
    assert!(han == "Traditional" || han == "Simplified", "{han}");

    // An empty family removes the setting.
    assert!(families.set(GenericFamily::Serif, script("Arab"), ""));
    assert_eq!(families.get(GenericFamily::Serif, script("Arab")), "DejaVu Serif");
}

#[test]
fn family_names_compare_ignoring_ascii_case() {
    assert!(family_names_equal("DejaVu Sans", "dejavu SANS"));
    assert_eq!(family_name_hash("DejaVu Sans"), family_name_hash("DEJAVU sans"));
    assert!(!family_names_equal("DejaVu Sans", "DejaVu Serif"));
    // Only ASCII letters fold.
    assert!(!family_names_equal("Ärial", "ärial"));
}

fn description(families: &[Family], size: f32) -> FontDescription {
    let mut description = FontDescription::new();
    description.set_families(families);
    description.set_size(size, size);
    description
}

#[test]
fn descriptions_compare_like_the_engine() {
    let sans = [Family::Named("DejaVu Sans".into()), Family::Generic("-webkit-sans-serif".into())];
    let a = description(&sans, 16.0);
    let mut b = description(&sans, 16.0);
    assert_eq!(a, b);

    b.set_style(FontRequest { weight: 700.0, ..FontRequest::default() });
    assert_ne!(a, b);
    b.set_style(FontRequest::default());
    assert_eq!(a, b);

    assert_ne!(a, description(&sans, 17.0));
    assert_ne!(a, description(&sans[..1], 16.0));
    // A generic family is not the author family of the same name.
    assert_ne!(description(&[Family::Generic("x".into())], 16.0), description(&[Family::Named("x".into())], 16.0));
}

#[test]
fn the_locale_sets_the_script() {
    let mut d = FontDescription::new();
    assert_eq!(d.script(), Script::COMMON);
    d.set_locale("ar-EG");
    assert_eq!(d.script(), script("Arab"));
    assert_eq!(d.computed_locale(), "ar-EG");
    // Plain Chinese is shaped as the user's preferred Chinese: the first "zh-" of the preferred languages, else
    // "zh-hans".
    d.set_locale("zh");
    assert_eq!(d.script(), script("Hani"));
    let locale = d.computed_locale();
    assert!(locale.to_ascii_lowercase().starts_with("zh-") && locale.len() > 3, "{locale}");
}

#[test]
fn only_a_lone_generic_monospace_uses_the_fixed_size() {
    assert!(description(&[Family::Generic("-webkit-monospace".into())], 13.0).uses_fixed_default_size());
    // The CSS keyword reaches the font layer as "-webkit-monospace"; a family literally named "monospace" is not it.
    assert!(!description(&[Family::Named("monospace".into())], 13.0).uses_fixed_default_size());
    assert!(!description(&[Family::Generic("-webkit-monospace".into()), Family::Named("DejaVu Sans Mono".into())], 13.0).uses_fixed_default_size());
    assert!(!description(&[Family::Named("DejaVu Sans Mono".into())], 13.0).uses_fixed_default_size());
}
