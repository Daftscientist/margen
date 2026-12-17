//! font-size-adjust, font-feature-settings and the CSS text-spacing classes.

use textshape::{feature_settings, feature_settings_equal, size_adjust_aspect, spacing_class, SizeAdjustMetric, SizeMetrics, SpacingClass};

const METRICS: SizeMetrics = SizeMetrics { x_height: Some(8.0), cap_height: Some(11.0), zero_width: Some(9.0), ideogram_width: Some(16.0) };

#[test]
fn size_adjust_takes_the_metric_over_the_size() {
    assert_eq!(size_adjust_aspect(SizeAdjustMetric::ExHeight, 16.0, METRICS), Some(0.5));
    assert_eq!(size_adjust_aspect(SizeAdjustMetric::CapHeight, 16.0, METRICS), Some(11.0 / 16.0));
    assert_eq!(size_adjust_aspect(SizeAdjustMetric::ChWidth, 16.0, METRICS), Some(9.0 / 16.0));
    assert_eq!(size_adjust_aspect(SizeAdjustMetric::IcWidth, 16.0, METRICS), Some(1.0));
    assert_eq!(size_adjust_aspect(SizeAdjustMetric::IcHeight, 16.0, METRICS), Some(1.0));
}

#[test]
fn size_adjust_without_the_metric_or_size_has_no_value() {
    let latin_only = SizeMetrics { ideogram_width: None, ..METRICS };
    assert_eq!(size_adjust_aspect(SizeAdjustMetric::IcWidth, 16.0, latin_only), None);
    assert_eq!(size_adjust_aspect(SizeAdjustMetric::ExHeight, 0.0, METRICS), None);
}

#[test]
fn spacing_classes() {
    for (c, class) in [
        ('a', SpacingClass::NonIdeographLetter),
        ('é', SpacingClass::NonIdeographLetter),
        ('Ж', SpacingClass::NonIdeographLetter),
        ('7', SpacingClass::NonIdeographNumeral),
        ('漢', SpacingClass::Ideograph),
        ('あ', SpacingClass::Ideograph),
        ('カ', SpacingClass::Ideograph),
        ('「', SpacingClass::FullWidthOpeningPunctuation),
        ('」', SpacingClass::FullWidthClosingPunctuation),
        ('（', SpacingClass::FullWidthOpeningPunctuation),
        ('）', SpacingClass::FullWidthClosingPunctuation),
        ('\u{201C}', SpacingClass::FullWidthOpeningPunctuation),
        ('\u{201D}', SpacingClass::FullWidthClosingPunctuation),
        (' ', SpacingClass::Undefined),
        ('A', SpacingClass::NonIdeographLetter),
    ] {
        assert_eq!(spacing_class(c), class, "{c:?}");
    }
    // Full-width Latin letters are not spaced as letters.
    assert_eq!(spacing_class('Ａ'), SpacingClass::Undefined);
}

#[test]
fn feature_settings_keep_the_last_setting_of_each_tag_sorted() {
    let settings = feature_settings(&[(*b"liga", 0), (*b"kern", 1), (*b"liga", 1), (*b"aalt", 2)]);
    assert_eq!(settings, vec![(*b"aalt", 2), (*b"kern", 1), (*b"liga", 1)]);
    assert!(feature_settings(&[]).is_empty());
}

#[test]
fn feature_settings_compare_by_content_not_order() {
    assert!(feature_settings_equal(&[(*b"kern", 1), (*b"liga", 0)], &[(*b"liga", 0), (*b"kern", 1)]));
    assert!(feature_settings_equal(&[(*b"liga", 1), (*b"liga", 0)], &[(*b"liga", 0)]));
    assert!(!feature_settings_equal(&[(*b"liga", 1)], &[(*b"liga", 0)]));
    assert!(!feature_settings_equal(&[(*b"liga", 1)], &[(*b"liga", 1), (*b"kern", 1)]));
}
