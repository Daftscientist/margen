// Size probe (see compare/size.sh): the smallest program that uses the whole `fonts` feature.
use webleaf::fonts::*;
fn main() {
    let data = std::fs::read(std::env::args().nth(1).unwrap()).unwrap();
    let font = Font::new(&data, 0).unwrap();
    let v = font.variation(&[("wght", 700.0)]);
    let glyph = font.glyph_for_char('a').unwrap();
    println!(
        "{} {:?} {:?} {:?}",
        font.units_per_em(),
        font.advance(glyph, &v),
        font.outline(glyph, &v).len(),
        font.axes().len()
    );
}
