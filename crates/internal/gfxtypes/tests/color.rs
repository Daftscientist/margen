//! Colours computed by the engine: serialization, conversion between colour spaces against the CSS Color 4
//! reference values, luminance and contrast, compositing, interpolation, and the canvas operator names.

use gfxtypes::color::color_space_is_known;
use gfxtypes::{parse_composite_operation, Color, ColorSpace, Interpolation};

fn assert_close(actual: [f32; 4], expected: [f32; 4], tolerance: f32) {
    for (i, (a, e)) in actual.iter().zip(expected.iter()).enumerate() {
        assert!((a - e).abs() <= tolerance, "component {i}: {actual:?} is not within {tolerance} of {expected:?}");
    }
}

#[test]
fn css_serialization() {
    assert_eq!(Color::rgba(255, 0, 0, 255).to_css(), "rgb(255, 0, 0)");
    assert_eq!(Color::rgba(0, 0, 255, 128).to_css(), "rgba(0, 0, 255, 0.5)");
    assert_eq!(Color::TRANSPARENT.to_css(), "rgba(0, 0, 0, 0)");
    assert_eq!(Color::new(ColorSpace::DisplayP3, [1.0, 0.0, 0.0, 1.0]).to_css(), "color(display-p3 1 0 0)");
    assert_eq!(Color::new(ColorSpace::DisplayP3, [0.0, 1.0, 0.0, 0.5]).to_css(), "color(display-p3 0 1 0 / 0.5)");
    assert_eq!(Color::new(ColorSpace::Oklab, [0.5, 0.1, -0.1, 1.0]).to_css(), "oklab(0.5 0.1 -0.1)");
}

#[test]
fn html_and_dump_serialization() {
    assert_eq!(Color::rgba(255, 0, 0, 255).to_html(), "#ff0000");
    assert_eq!(Color::rgba(0, 0, 255, 128).to_html(), "rgba(0, 0, 255, 0.5)");
    // Render tree dumps print upper-case hex, with the alpha byte when the colour is not opaque.
    assert_eq!(Color::rgba(255, 0, 0, 255).dump(), "#FF0000");
    assert_eq!(Color::rgba(0, 0, 255, 128).dump(), "#0000FF80");
}

#[test]
fn srgb_bytes_round_trip() {
    let color = Color::rgba(12, 34, 56, 78);
    assert_eq!(color.with_alpha(78.0 / 255.0), color);
    assert_eq!(color.with_alpha(1.0), Color::rgba(12, 34, 56, 255));
    let srgb = color.to_space(ColorSpace::Srgb);
    assert_close(srgb, [12.0 / 255.0, 34.0 / 255.0, 56.0 / 255.0, 78.0 / 255.0], 1e-6);
}

#[test]
fn conversion_to_reference_values() {
    let red = Color::rgba(255, 0, 0, 255);
    // CSS Color 4 sample code: sRGB red in XYZ D50, Lab (D50) and OKLab.
    assert_close(red.to_space(ColorSpace::XyzD50), [0.436066, 0.222493, 0.013924, 1.0], 1e-3);
    assert_close(red.to_space(ColorSpace::Lab), [54.2905, 80.8049, 69.8910, 1.0], 0.05);
    assert_close(red.to_space(ColorSpace::Oklab), [0.627955, 0.224863, 0.125846, 1.0], 1e-3);
    let lch = red.to_space(ColorSpace::Lch);
    assert!(
        (lch[0] - 54.29).abs() < 0.05 && (lch[1] - 106.84).abs() < 0.05 && (lch[2] - 40.85).abs() < 0.05,
        "{lch:?}"
    );

    let white = Color::WHITE;
    assert_close(white.to_space(ColorSpace::Lab), [100.0, 0.0, 0.0, 1.0], 0.05);
    assert_close(white.to_space(ColorSpace::Oklab), [1.0, 0.0, 0.0, 1.0], 1e-3);
    assert_close(white.to_space(ColorSpace::LinearSrgb), [1.0, 1.0, 1.0, 1.0], 1e-6);

    // sRGB 0.5 is 0.214 in linear light.
    let gray = Color::new(ColorSpace::Srgb, [0.5, 0.5, 0.5, 1.0]);
    assert_close(gray.to_space(ColorSpace::LinearSrgb), [0.214041, 0.214041, 0.214041, 1.0], 1e-5);

    // Display P3 red is outside sRGB: the extended (unbounded) sRGB space shows it with components beyond 0..1,
    // while the bounded sRGB space maps it into the gamut.
    let p3_red = Color::new(ColorSpace::DisplayP3, [1.0, 0.0, 0.0, 1.0]);
    let extended = p3_red.to_space(ColorSpace::ExtendedSrgb);
    assert!(extended[0] > 1.0 && extended[1] < 0.0 && extended[2] < 0.0, "{extended:?}");
    let bounded = p3_red.to_space(ColorSpace::Srgb);
    assert!(bounded.iter().all(|c| (0.0..=1.0).contains(c)), "{bounded:?}");
    assert_close(bounded, [1.0, 0.0, 0.0, 1.0], 1e-4);
}

#[test]
fn luminance_and_contrast() {
    assert!((Color::BLACK.contrast_ratio(Color::WHITE) - 21.0).abs() < 1e-9);
    assert!((Color::WHITE.contrast_ratio(Color::WHITE) - 1.0).abs() < 1e-9);
    assert!((Color::WHITE.luminance() - 1.0).abs() < 1e-6);
    assert!(Color::BLACK.luminance().abs() < 1e-6);
    // WCAG: sRGB red has relative luminance 0.2126.
    assert!((Color::rgba(255, 0, 0, 255).luminance() - 0.2126).abs() < 1e-4);
}

#[test]
fn source_over_compositing() {
    let half_red = Color::rgba(255, 0, 0, 128);
    assert_eq!(half_red.over(Color::WHITE), Color::rgba(255, 127, 127, 255));
    assert_eq!(Color::rgba(0, 0, 255, 255).over(Color::WHITE), Color::rgba(0, 0, 255, 255), "an opaque source wins");
    assert_eq!(Color::TRANSPARENT.over(Color::WHITE), Color::WHITE, "an invisible source leaves the backdrop");
}

#[test]
fn interpolation_midpoints() {
    let mid = Color::BLACK.interpolate(Color::WHITE, Interpolation::Srgb, 0.5);
    assert_close(mid.to_space(ColorSpace::Srgb), [0.5, 0.5, 0.5, 1.0], 1e-6);

    // Halfway in OKLab is perceptual mid-grey: L 0.5, which is sRGB 0.3886.
    let mid = Color::BLACK.interpolate(Color::WHITE, Interpolation::Oklab, 0.5);
    assert_close(mid.to_space(ColorSpace::Oklab), [0.5, 0.0, 0.0, 1.0], 1e-4);
    assert_close(mid.to_space(ColorSpace::Srgb), [0.38857, 0.38857, 0.38857, 1.0], 1e-3);

    // Halfway in linear light is brighter than halfway in sRGB.
    let mid = Color::BLACK.interpolate(Color::WHITE, Interpolation::LinearSrgb, 0.5);
    assert_close(mid.to_space(ColorSpace::LinearSrgb), [0.5, 0.5, 0.5, 1.0], 1e-6);

    // Premultiplied: mixing opaque red with transparent black does not darken the colour, only its alpha.
    let fade = Color::rgba(255, 0, 0, 255).interpolate(Color::TRANSPARENT, Interpolation::Srgb, 0.5);
    assert_close(fade.to_space(ColorSpace::Srgb), [1.0, 0.0, 0.0, 0.5], 1e-6);
}

#[test]
fn color_space_numbering_matches_the_engine() {
    for space in ColorSpace::ALL {
        assert!(color_space_is_known(space as u8), "{space:?}");
    }
    assert!(!color_space_is_known(ColorSpace::ALL.len() as u8), "the engine has more colour spaces than the Rust enum");
    assert_eq!(ColorSpace::Srgb.name(), "srgb");
    assert_eq!(ColorSpace::DisplayP3.name(), "display-p3");
    assert_eq!(ColorSpace::Oklab.name(), "oklab");
    assert_eq!(ColorSpace::XyzD50.name(), "xyz-d50");
    assert_eq!(ColorSpace::LinearSrgb.name(), "srgb-linear");
}

#[test]
fn canvas_composite_operations_parse() {
    let over = parse_composite_operation("source-over").unwrap();
    assert_eq!(over.names, "source-over normal");
    let xor = parse_composite_operation("xor").unwrap();
    assert_eq!(xor.names, "xor normal");
    // A blend mode name composites source-over with that blend mode.
    let multiply = parse_composite_operation("multiply").unwrap();
    assert_eq!(multiply.operator, over.operator);
    assert_eq!(multiply.names, "source-over multiply");
    assert!(parse_composite_operation("Source-Over").is_none(), "names are case-sensitive");
    assert!(parse_composite_operation("sparkle").is_none());
}
