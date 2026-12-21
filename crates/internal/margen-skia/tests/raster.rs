//! Skia's CPU raster path: a surface is drawn into and its pixels are read back.

use margen_skia::probe::{fill_rect, Rect, Rgba};

const WHITE: Rgba = Rgba(255, 255, 255, 255);
const RED: Rgba = Rgba(255, 0, 0, 255);

#[test]
fn a_filled_rectangle_covers_exactly_its_pixels() {
    let pixels = fill_rect(16, 12, WHITE, Rect { left: 4.0, top: 3.0, right: 12.0, bottom: 9.0 }, RED).expect("raster surface");
    assert_eq!((pixels.width, pixels.height, pixels.data.len()), (16, 12, 192));
    for y in 0..12 {
        for x in 0..16 {
            let inside = (4..12).contains(&x) && (3..9).contains(&y);
            assert_eq!(pixels.at(x, y), if inside { RED } else { WHITE }, "pixel ({x}, {y})");
        }
    }
}

#[test]
fn fractional_edges_cover_the_pixels_whose_centres_are_inside() {
    // Without anti-aliasing a pixel is painted when its centre (x + 0.5) lies inside: 1.4 to 3.6 covers columns 1 to 3.
    let pixels = fill_rect(6, 1, WHITE, Rect { left: 1.4, top: 0.0, right: 3.6, bottom: 1.0 }, RED).expect("raster surface");
    let row: Vec<Rgba> = (0..6).map(|x| pixels.at(x, 0)).collect();
    assert_eq!(row, vec![WHITE, RED, RED, RED, WHITE, WHITE]);
}

#[test]
fn a_translucent_fill_blends_source_over() {
    // Half-transparent blue over white: each channel is blue * 128/255 + white * 127/255.
    let pixels = fill_rect(2, 2, WHITE, Rect { left: 0.0, top: 0.0, right: 2.0, bottom: 2.0 }, Rgba(0, 0, 255, 128)).expect("raster surface");
    let Rgba(r, g, b, a) = pixels.at(1, 1);
    assert_eq!(a, 255);
    assert_eq!(b, 255);
    for channel in [r, g] {
        assert!((126..=128).contains(&channel), "red and green should be about 127, got {:?}", pixels.at(1, 1));
    }
}

#[test]
fn an_impossible_surface_is_refused() {
    assert_eq!(fill_rect(0, 10, WHITE, Rect { left: 0.0, top: 0.0, right: 1.0, bottom: 1.0 }, RED), None);
}
