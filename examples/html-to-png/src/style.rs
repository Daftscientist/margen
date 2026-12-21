// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Reading computed style values.
//!
//! `cssstyle` hands out computed values as text, serialized the way `getComputedStyle` serializes them:
//! `rgb(0, 128, 0)`, `12px`, `Poppins, serif`. Painting needs them as numbers, so this module parses the few forms
//! that computed values come in. It is not a CSS parser: computed values are already resolved and normalised.

use boxpaint::{BackgroundClip, BorderStyle, Color};
use textshape::Family;

/// A computed length in CSS pixels: `12px`, `0.5px`. Computed lengths are always in pixels.
pub fn length(value: &str) -> Option<f32> {
    value.strip_suffix("px")?.trim().parse().ok()
}

/// A computed number: `0.5`, `2`.
pub fn number(value: &str) -> Option<f32> {
    value.trim().parse().ok()
}

/// A computed percentage: `100%`.
pub fn percentage(value: &str) -> Option<f32> {
    value.strip_suffix('%')?.trim().parse().ok()
}

/// A computed colour as 8-bit sRGB.
///
/// Colours written in the classic ways (names, hex, `rgb()`, `hsl()`) compute to `rgb(r, g, b)` or
/// `rgba(r, g, b, a)`. Colours in other colour spaces keep their space (`color(display-p3 1 0 0)`, `lab(...)`,
/// `oklch(...)`); those are converted to sRGB by the engine's own conversion and clipped to what sRGB can show,
/// because the picture is an sRGB picture.
pub fn color(value: &str) -> Option<Color> {
    let value = value.trim();
    let (function, arguments) = value.strip_suffix(')')?.split_once('(')?;
    // Arguments are separated by commas (the legacy forms) or by spaces with a slash before the alpha.
    let mut parts: Vec<&str> = arguments.split(|c: char| c == ',' || c == '/' || c.is_whitespace()).filter(|part| !part.is_empty()).collect();
    // A missing component is written `none` and counts as zero.
    let component = |part: &str| if part == "none" { Some(0.0) } else { part.parse::<f32>().ok() };
    let to_byte = |unit: f32| (unit.clamp(0.0, 1.0) * 255.0).round() as u8;

    match function {
        "rgb" | "rgba" => {
            let channel = |part: &str| component(part).map(|value| value.clamp(0.0, 255.0).round() as u8);
            let alpha = match parts.get(3) {
                Some(alpha) => to_byte(component(alpha)?),
                None => 255,
            };
            Some(Color::rgba(channel(parts.first()?)?, channel(parts.get(1)?)?, channel(parts.get(2)?)?, alpha))
        }
        _ => {
            use gfxtypes::ColorSpace;
            let space = match function {
                "color" => {
                    let name = parts.first().copied()?;
                    parts.remove(0);
                    match name {
                        "srgb" => ColorSpace::Srgb,
                        "srgb-linear" => ColorSpace::LinearSrgb,
                        "display-p3" => ColorSpace::DisplayP3,
                        "a98-rgb" => ColorSpace::A98Rgb,
                        "prophoto-rgb" => ColorSpace::ProPhotoRgb,
                        "rec2020" => ColorSpace::Rec2020,
                        "xyz" | "xyz-d65" => ColorSpace::XyzD65,
                        "xyz-d50" => ColorSpace::XyzD50,
                        _ => return None,
                    }
                }
                "lab" => ColorSpace::Lab,
                "lch" => ColorSpace::Lch,
                "oklab" => ColorSpace::Oklab,
                "oklch" => ColorSpace::Oklch,
                _ => return None,
            };
            let alpha = match parts.get(3) {
                Some(alpha) => component(alpha)?,
                None => 1.0,
            };
            let components = [component(parts.first()?)?, component(parts.get(1)?)?, component(parts.get(2)?)?, alpha];
            let [red, green, blue, alpha] = gfxtypes::Color::new(space, components).to_space(ColorSpace::Srgb);
            Some(Color::rgba(to_byte(red), to_byte(green), to_byte(blue), to_byte(alpha)))
        }
    }
}

/// A computed `border-*-style`.
pub fn border_style(value: &str) -> BorderStyle {
    match value {
        "solid" => BorderStyle::Solid,
        "double" => BorderStyle::Double,
        "dashed" => BorderStyle::Dashed,
        "dotted" => BorderStyle::Dotted,
        "groove" => BorderStyle::Groove,
        "ridge" => BorderStyle::Ridge,
        "inset" => BorderStyle::Inset,
        "outset" => BorderStyle::Outset,
        // `none` and `hidden`.
        _ => BorderStyle::None,
    }
}

/// A computed `background-clip`. With several background layers the value is a list; the colour is painted with the
/// last layer's.
pub fn background_clip(value: &str) -> BackgroundClip {
    match value.rsplit(',').next().unwrap_or("").trim() {
        "padding-box" => BackgroundClip::PaddingBox,
        "content-box" => BackgroundClip::ContentBox,
        _ => BackgroundClip::BorderBox,
    }
}

/// A computed `font-family` as the font layer takes it: names as they are, and the generic families (`serif`,
/// `monospace`...) in the engine's internal spelling.
pub fn font_families(value: &str) -> Vec<Family> {
    let mut families = Vec::new();
    let mut rest = value.trim();
    while !rest.is_empty() {
        let (name, quoted, after);
        if let Some(inner) = rest.strip_prefix('"') {
            // A quoted name runs to the closing quote; quotes and backslashes inside it are escaped with a backslash.
            let mut text = String::new();
            let mut characters = inner.char_indices();
            let mut end = inner.len();
            while let Some((index, character)) = characters.next() {
                match character {
                    '\\' => text.extend(characters.next().map(|(_, escaped)| escaped)),
                    '"' => {
                        end = index + 1;
                        break;
                    }
                    other => text.push(other),
                }
            }
            (name, quoted) = (text, true);
            after = inner[end.min(inner.len())..].trim_start();
        } else {
            let end = rest.find(',').unwrap_or(rest.len());
            (name, quoted) = (rest[..end].trim().to_string(), false);
            after = &rest[end..];
        }
        rest = after.strip_prefix(',').unwrap_or(after).trim_start();
        if name.is_empty() {
            continue;
        }
        let generic = match name.as_str() {
            _ if quoted => None,
            "serif" => Some("-webkit-serif"),
            "sans-serif" => Some("-webkit-sans-serif"),
            "monospace" => Some("-webkit-monospace"),
            "cursive" => Some("-webkit-cursive"),
            "fantasy" => Some("-webkit-fantasy"),
            "system-ui" => Some("-webkit-system-ui"),
            "math" => Some("math"),
            // What a document that names no family computes to: the user's standard font.
            "-webkit-standard" => Some("-webkit-standard"),
            "-webkit-pictograph" => Some("-webkit-pictograph"),
            _ => None,
        };
        families.push(match generic {
            Some(internal) => Family::Generic(internal.to_string()),
            None => Family::Named(name),
        });
    }
    families
}

/// Whether a run of text is laid out right to left, judged by its first letter. Layout already split the text into
/// runs of one direction each, but does not say which direction; the first letter of a run tells.
pub fn is_right_to_left(text: &str) -> bool {
    for character in text.chars() {
        let code = character as u32;
        // Hebrew, Arabic, Syriac, Thaana, N'Ko and the other right-to-left blocks, with their presentation forms.
        let right_to_left = matches!(code, 0x0590..=0x08ff | 0xfb1d..=0xfdff | 0xfe70..=0xfeff | 0x10800..=0x10fff | 0x1e800..=0x1efff);
        if right_to_left {
            return true;
        }
        if character.is_alphabetic() {
            return false;
        }
    }
    false
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn lengths_numbers_and_percentages() {
        assert_eq!(length("12px"), Some(12.0));
        assert_eq!(length("0.5px"), Some(0.5));
        assert_eq!(length("auto"), None);
        assert_eq!(length("10%"), None);
        assert_eq!(number("0.25"), Some(0.25));
        assert_eq!(percentage("87.5%"), Some(87.5));
    }

    #[test]
    fn legacy_colours() {
        assert_eq!(color("rgb(0, 128, 0)"), Some(Color::rgb(0, 128, 0)));
        assert_eq!(color("rgba(255, 0, 0, 0.5)"), Some(Color::rgba(255, 0, 0, 128)));
        assert_eq!(color("rgba(0, 0, 0, 0)"), Some(Color::TRANSPARENT));
        assert_eq!(color("none"), None);
        assert_eq!(color("rgb(1, 2)"), None);
    }

    #[test]
    fn colours_in_other_spaces_are_converted_to_srgb() {
        assert_eq!(color("color(srgb 1 0.5 0)"), Some(Color::rgb(255, 128, 0)));
        assert_eq!(color("color(srgb 0 0 1 / 0.5)"), Some(Color::rgba(0, 0, 255, 128)));
        // The most saturated red of Display P3 is outside sRGB; it is clipped to sRGB's red.
        assert_eq!(color("color(display-p3 1 0 0)"), Some(Color::rgb(255, 0, 0)));
        // Lab's white point is white.
        assert_eq!(color("lab(100 0 0)"), Some(Color::rgb(255, 255, 255)));
        assert_eq!(color("color(unknown-space 1 0 0)"), None);
    }

    #[test]
    fn keywords() {
        assert_eq!(border_style("dashed"), BorderStyle::Dashed);
        assert_eq!(border_style("hidden"), BorderStyle::None);
        assert_eq!(background_clip("border-box, padding-box"), BackgroundClip::PaddingBox);
        assert_eq!(background_clip("content-box"), BackgroundClip::ContentBox);
    }

    #[test]
    fn font_family_lists() {
        assert_eq!(
            font_families("Poppins, \"Noto Sans, Display\", serif, \"serif\", -webkit-standard"),
            [
                Family::Named("Poppins".into()),
                Family::Named("Noto Sans, Display".into()),
                Family::Generic("-webkit-serif".into()),
                // A quoted name is a name, even when it spells a generic family.
                Family::Named("serif".into()),
                Family::Generic("-webkit-standard".into()),
            ]
        );
        assert_eq!(font_families("Ahem"), [Family::Named("Ahem".into())]);
        assert_eq!(font_families("\"A \\\"quoted\\\" name\""), [Family::Named("A \"quoted\" name".into())]);
    }

    #[test]
    fn direction_of_a_run() {
        assert!(!is_right_to_left("hello"));
        assert!(is_right_to_left("\u{5d0}\u{5d1}"));
        assert!(is_right_to_left(" (\u{627}\u{644}"));
        assert!(!is_right_to_left("123 "));
        assert!(!is_right_to_left(""));
    }
}
