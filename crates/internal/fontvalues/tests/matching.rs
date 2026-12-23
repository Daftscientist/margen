//! Choosing a face from a family (CSS Fonts 4, section 5.2 "Matching font styles") and the relative weights.

use fontvalues::{bolder_weight, lighter_weight, needs_synthetic_oblique, select_face, FaceCapabilities, FontRequest, ITALIC_SLOPE, NORMAL_WIDTH};

fn weights(list: &[f32]) -> Vec<FaceCapabilities> {
    list.iter().map(|&w| FaceCapabilities::fixed(w, NORMAL_WIDTH, 0.0)).collect()
}

fn weight(w: f32) -> FontRequest {
    FontRequest { weight: w, ..FontRequest::default() }
}

#[test]
fn an_exact_weight_wins() {
    assert_eq!(select_face(weight(700.0), &weights(&[400.0, 700.0, 900.0])), Some(1));
}

#[test]
fn weights_from_400_to_500_look_up_to_500_then_down_then_up() {
    // 400 asks first for 400..=500 ascending, then below 400 descending, then above 500 ascending.
    assert_eq!(select_face(weight(400.0), &weights(&[300.0, 500.0, 700.0])), Some(1));
    assert_eq!(select_face(weight(400.0), &weights(&[300.0, 600.0])), Some(0));
    assert_eq!(select_face(weight(450.0), &weights(&[600.0, 700.0])), Some(0));
}

#[test]
fn light_weights_look_down_first() {
    assert_eq!(select_face(weight(300.0), &weights(&[100.0, 400.0])), Some(0));
    assert_eq!(select_face(weight(300.0), &weights(&[400.0, 600.0])), Some(0));
}

#[test]
fn heavy_weights_look_up_first() {
    assert_eq!(select_face(weight(700.0), &weights(&[500.0, 900.0])), Some(1));
    assert_eq!(select_face(weight(700.0), &weights(&[400.0, 600.0])), Some(1));
}

#[test]
fn a_variable_face_that_covers_the_weight_wins() {
    let faces = [
        FaceCapabilities::fixed(700.0, NORMAL_WIDTH, 0.0),
        FaceCapabilities { weight: (100.0, 900.0), width: (NORMAL_WIDTH, NORMAL_WIDTH), slope: (0.0, 0.0) },
    ];
    assert_eq!(select_face(weight(550.0), &faces), Some(1));
}

#[test]
fn width_is_matched_before_weight() {
    // A condensed request takes the narrower face even though the other face has the exact weight.
    let faces = [FaceCapabilities::fixed(700.0, 100.0, 0.0), FaceCapabilities::fixed(400.0, 75.0, 0.0)];
    let request = FontRequest { weight: 700.0, width: 75.0, slope: None };
    assert_eq!(select_face(request, &faces), Some(1));
    // Narrower widths are tried first for a narrow request, wider ones only when there is none.
    let faces = [FaceCapabilities::fixed(400.0, 50.0, 0.0), FaceCapabilities::fixed(400.0, 87.5, 0.0)];
    assert_eq!(select_face(FontRequest { width: 62.5, ..FontRequest::default() }, &faces), Some(0));
    let faces = [FaceCapabilities::fixed(400.0, 100.0, 0.0), FaceCapabilities::fixed(400.0, 87.5, 0.0)];
    assert_eq!(select_face(FontRequest { width: 62.5, ..FontRequest::default() }, &faces), Some(1));
}

#[test]
fn italic_text_takes_the_italic_face() {
    let faces = [FaceCapabilities::fixed(400.0, NORMAL_WIDTH, 0.0), FaceCapabilities::fixed(400.0, NORMAL_WIDTH, ITALIC_SLOPE)];
    let italic = FontRequest { slope: Some(ITALIC_SLOPE), ..FontRequest::default() };
    assert_eq!(select_face(italic, &faces), Some(1));
    assert_eq!(select_face(FontRequest::default(), &faces), Some(0));
    // Without an italic face, italic text uses the upright one (the browser synthesizes the slant later).
    assert_eq!(select_face(italic, &faces[..1]), Some(0));
}

#[test]
fn a_face_is_slanted_for_every_slope_it_does_not_have() {
    let upright = (0.0, 0.0);
    assert!(!needs_synthetic_oblique(0.0, upright));
    // Small and negative angles too, not only those that count as italic.
    for slope in [1.0, 10.0, ITALIC_SLOPE, 45.0, -1.0, -20.0] {
        assert!(needs_synthetic_oblique(slope, upright), "{slope}");
    }
    // An italic face is not slanted further, and a face that has the angle not at all.
    assert!(!needs_synthetic_oblique(45.0, (ITALIC_SLOPE, ITALIC_SLOPE)));
    assert!(!needs_synthetic_oblique(10.0, (0.0, 12.0)));
    // A face that leans right is not slanted to the left.
    assert!(!needs_synthetic_oblique(-10.0, (0.0, 10.0)));
    assert!(!needs_synthetic_oblique(-20.0, (ITALIC_SLOPE, ITALIC_SLOPE)));
}

#[test]
fn no_face_no_match() {
    assert_eq!(select_face(FontRequest::default(), &[]), None);
}

#[test]
fn bolder_and_lighter_follow_the_css_table() {
    // CSS Fonts 4, section 2.2: the weight `bolder` and `lighter` give for an inherited weight.
    for (inherited, bolder, lighter) in [
        (50.0, 400.0, 50.0),
        (100.0, 400.0, 100.0),
        (300.0, 400.0, 100.0),
        (400.0, 700.0, 100.0),
        (500.0, 700.0, 100.0),
        (600.0, 900.0, 400.0),
        (700.0, 900.0, 400.0),
        (800.0, 900.0, 700.0),
        (900.0, 900.0, 700.0),
        (950.0, 950.0, 700.0),
    ] {
        assert_eq!(bolder_weight(inherited), bolder, "bolder than {inherited}");
        assert_eq!(lighter_weight(inherited), lighter, "lighter than {inherited}");
    }
}
