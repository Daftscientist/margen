//! The text `compare/freetype_dump.cpp` prints for FreeType, produced from Fontations. Shared by the tests and the
//! `font_dump` example.

use webleaf::fonts::{Font, PathCommand};

fn fnv(s: &str, mut h: u64) -> u64 {
    for b in s.bytes() {
        h ^= b as u64;
        h = h.wrapping_mul(0x100000001b3);
    }
    h
}

/// FreeType's integer arithmetic puts the point halfway between two off-curve points a half unit toward zero.
fn int(v: f32) -> i64 {
    let r = v.round();
    if (v - v.trunc()).abs() == 0.5 {
        v.trunc() as i64
    } else {
        r as i64
    }
}

/// One `face` line and one line per glyph, as FreeType's dump prints them (see `compare/freetype_dump.cpp`).
pub fn dump(font: &Font<'_>, settings: &[(&str, f32)]) -> String {
    use std::fmt::Write;
    let variation = font.variation(settings);
    let mut out = String::new();
    let mut cmap_hash = 0xcbf29ce484222325u64;
    let pairs = font.character_map();
    for (c, g) in &pairs {
        cmap_hash = fnv(&format!("{c}:{g};"), cmap_hash);
    }
    let (asc, desc, gap) = font.horizontal_metrics().unwrap_or((0, 0, 0));
    writeln!(
        out,
        "face upem {} hhea {asc} {desc} {gap} glyphs {} cmap {} {cmap_hash:016x}",
        font.units_per_em(),
        font.glyph_count(),
        pairs.len()
    )
    .unwrap();
    for g in 0..font.glyph_count() {
        let advance = font.advance(g, &variation).map(|a| a.round() as i64).unwrap_or(0);
        let (mut cur, mut start) = ((0, 0), (0, 0));
        let (mut segments, mut contours): (Vec<String>, u32) = (vec![], 0);
        let pt = |p: (i64, i64)| format!("{} {}", p.0, p.1);
        for command in font.outline(g, &variation) {
            match command {
                PathCommand::MoveTo(x, y) => {
                    cur = (int(x), int(y));
                    start = cur;
                    contours += 1;
                }
                PathCommand::LineTo(x, y) => {
                    let to = (int(x), int(y));
                    if to != cur {
                        segments.push(format!("L {} {}", pt(cur), pt(to)));
                    }
                    cur = to;
                }
                PathCommand::QuadTo(cx, cy, x, y) => {
                    let (c, to) = ((int(cx), int(cy)), (int(x), int(y)));
                    segments.push(format!("Q {} {} {}", pt(cur), pt(c), pt(to)));
                    cur = to;
                }
                PathCommand::CurveTo(c1x, c1y, c2x, c2y, x, y) => {
                    let (c1, c2, to) = ((int(c1x), int(c1y)), (int(c2x), int(c2y)), (int(x), int(y)));
                    segments.push(format!("C {} {} {} {}", pt(cur), pt(c1), pt(c2), pt(to)));
                    cur = to;
                }
                PathCommand::Close => {
                    if cur != start {
                        segments.push(format!("L {} {}", pt(cur), pt(start)));
                    }
                    cur = start;
                }
            }
        }
        segments.sort();
        let mut h = 0xcbf29ce484222325u64;
        for s in &segments {
            h = fnv(&format!("{s}\n"), h);
        }
        writeln!(out, "{g} {advance} {contours} {} {h:016x}", segments.len()).unwrap();
    }
    out
}
