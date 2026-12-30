// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! Documents made at random from the boxes `boxlayout::layout()` knows, and the ways they are put inside each other. The same number
//! always gives the same document.

/// A small generator of numbers (xorshift64*), so that a failing document can be made again from its number.
pub struct Random(u64);

impl Random {
    pub fn new(seed: u64) -> Self {
        Random(seed.wrapping_mul(0x9E37_79B9_7F4A_7C15) | 1)
    }

    fn next(&mut self) -> u64 {
        self.0 ^= self.0 >> 12;
        self.0 ^= self.0 << 25;
        self.0 ^= self.0 >> 27;
        self.0.wrapping_mul(0x2545_F491_4F6C_DD1D) >> 16
    }

    /// Below `limit`.
    fn below(&mut self, limit: usize) -> usize {
        (self.next() % limit as u64) as usize
    }

    /// True `times` times in ten.
    fn often(&mut self, times: usize) -> bool {
        self.below(10) < times
    }

    fn one<'a>(&mut self, of: &[&'a str]) -> &'a str {
        of[self.below(of.len())]
    }
}

const SIZES: &[&str] = &[
    "0", "7px", "30px", "120px", "900px", "50%", "100%", "150%", "min-content", "max-content", "fit-content", "auto", "calc(10% + 5px)", "3em",
];
const LENGTHS: &[&str] = &["0", "3px", "-4px", "20px", "10%", "-15%", "auto", "1em"];

/// One declaration block. `is_table_part` leaves out what a table part cannot have and keep its place in the table.
fn style(random: &mut Random, is_table_part: bool) -> String {
    let mut declarations = String::new();
    let mut add = |property: &str, value: &str| {
        declarations.push_str(property);
        declarations.push(':');
        declarations.push_str(value);
        declarations.push(';');
    };
    for property in ["width", "height", "min-width", "max-width", "min-height", "max-height"] {
        let chance = if property == "width" || property == "height" { 3 } else { 1 };
        if random.often(chance) {
            let value = random.one(SIZES);
            add(property, if value == "auto" && property.starts_with("max") { "none" } else { value });
        }
    }
    for property in ["margin", "margin-top", "margin-left", "margin-bottom"] {
        if random.often(1) {
            add(property, random.one(LENGTHS));
        }
    }
    if random.often(2) {
        add("padding", random.one(&["0", "3px", "5%", "1em 0", "0 0 8px"]));
    }
    if random.often(2) {
        add("border", random.one(&["1px solid", "5px solid", "0", "2px dotted"]));
    }
    if random.often(1) {
        add("box-sizing", "border-box");
    }
    if random.often(2) {
        add("position", random.one(&["relative", "absolute", "fixed", "relative"]));
        for side in ["top", "right", "bottom", "left"] {
            if random.often(4) {
                add(side, random.one(LENGTHS));
            }
        }
    }
    if !is_table_part {
        if random.often(2) {
            add("float", random.one(&["left", "right"]));
        }
        if random.often(4) {
            add("display", random.one(&["block", "inline-block", "flow-root", "list-item", "inline", "contents", "table", "table-cell", "table-row", "none"]));
        }
    }
    for (chance, property, values) in [
        (1, "clear", &["left", "right", "both"][..]),
        (1, "overflow", &["hidden", "auto", "scroll", "clip"][..]),
        (1, "contain", &["layout", "paint", "size", "strict", "content", "inline-size"][..]),
        (1, "transform", &["translate(3px)", "scale(2)"][..]),
        (1, "text-align", &["center", "right", "justify"][..]),
        (1, "vertical-align", &["top", "middle", "bottom", "-3px", "50%", "super"][..]),
        (1, "white-space", &["nowrap", "pre", "pre-wrap"][..]),
        (1, "border-collapse", &["collapse", "separate"][..]),
        (1, "border-spacing", &["0", "7px 3px"][..]),
        (1, "table-layout", &["fixed"][..]),
        (1, "direction", &["rtl"][..]),
        (1, "aspect-ratio", &["2", "1 / 3", "auto 2 / 1"][..]),
        (1, "text-indent", &["1em", "-20px", "10%"][..]),
        (1, "font-size", &["0", "5px", "30px"][..]),
    ] {
        // A tenth of the elements would be too many for this many properties.
        if random.often(chance) && random.often(4) {
            add(property, random.one(values));
        }
    }
    declarations
}

fn text(random: &mut Random) -> &'static str {
    random.one(&["x", "xx xxx", " ", "\n  ", "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", "x x x x x x x x x x x", "\u{5d0}\u{5d1} x", "x\u{ad}xx&nbsp;x", "\t x"])
}

fn table(random: &mut Random, depth: usize, out: &mut String) {
    out.push_str(&format!("<table style='{}'>", style(random, false)));
    if random.often(2) {
        for _ in 0..=random.below(3) {
            out.push_str(&format!("<col span={} style='width:{}'>", 1 + random.below(3), random.one(SIZES)));
        }
    }
    for _ in 0..random.below(3) {
        let group = random.one(&["tbody", "thead", "tfoot", "tbody"]);
        out.push_str(&format!("<{group} style='{}'>", if random.often(2) { style(random, true) } else { String::new() }));
        for _ in 0..random.below(5) {
            out.push_str(&format!("<tr style='{}'>", if random.often(2) { style(random, true) } else { String::new() }));
            for _ in 0..random.below(4) {
                let mut spans = String::new();
                if random.often(3) {
                    spans.push_str(&format!(" colspan={}", 1 + random.below(4)));
                }
                if random.often(3) {
                    spans.push_str(&format!(" rowspan={}", random.below(5)));
                }
                out.push_str(&format!("<td{spans} style='{}'>", if random.often(4) { style(random, true) } else { String::new() }));
                content(random, depth + 1, out);
                out.push_str("</td>");
            }
            out.push_str("</tr>");
        }
        out.push_str(&format!("</{group}>"));
    }
    out.push_str("</table>");
}

fn content(random: &mut Random, depth: usize, out: &mut String) {
    let count = if depth > 5 { 0 } else { random.below(5) };
    for _ in 0..count {
        match random.below(14) {
            0..=3 => out.push_str(text(random)),
            4 => table(random, depth, out),
            5 => {
                let tag = random.one(&["canvas", "iframe", "br", "wbr"]);
                out.push_str(&format!("<{tag} style='{}'>", style(random, false)));
                if !tag.ends_with("br") {
                    out.push_str(&format!("</{tag}>"));
                }
            }
            6 => out.push_str(&format!("<img style='{};width:20px;height:10px'>", style(random, false))),
            7..=9 => {
                out.push_str(&format!("<span style='{}'>", style(random, false)));
                content(random, depth + 1, out);
                out.push_str("</span>");
            }
            _ => {
                out.push_str(&format!("<div style='{}'>", style(random, false)));
                content(random, depth + 1, out);
                out.push_str("</div>");
            }
        }
    }
}

/// The document with this number.
pub fn markup(number: u64) -> String {
    let random = &mut Random::new(number + 1);
    let mut out = String::from(if random.often(7) { "<!DOCTYPE html>" } else { "" });
    out.push_str("<style>body { font: 10px/10px Ahem }</style>");
    if random.often(2) {
        out.push_str(&format!("<html style='{}'>", style(random, false)));
    }
    if random.often(4) {
        out.push_str(&format!("<body style='{}'>", style(random, false)));
    }
    content(random, 0, &mut out);
    out
}
