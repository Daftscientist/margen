//! The JSON view of a snapshot.
//!
//! One object with the same table and column names as the schema; rectangles as
//! `[x, y, width, height]`, insets as `[top, right, bottom, left]`, enums and booleans as integers,
//! floats printed like C's `%.9g` (enough digits to read back the same 32-bit float; NaN and
//! infinities print as 0). Key order is fixed, so equal snapshots give equal text. The output is
//! character for character what the engine's C++ `toJSON` writes.

use alloc::{borrow::ToOwned, format, string::{String, ToString}, vec::Vec};
use crate::model::{Insets, Rect, Snapshot};
use crate::sections::Sections;
use crate::Version;

/// Format `v` like C's `printf("%.9g", v)` (after the usual promotion to double).
pub(crate) fn format_g9(v: f32) -> String {
    if !v.is_finite() {
        return "0".to_owned();
    }
    const PRECISION: i32 = 9;
    let v = v as f64;
    // The decimal exponent after rounding to 9 significant digits decides between the two styles.
    let scientific = format!("{:.*e}", (PRECISION - 1) as usize, v);
    let (mantissa, exponent) = scientific.split_once('e').expect("exponent in {:e} output");
    let exponent: i32 = exponent.parse().expect("integer exponent");
    if (-4..PRECISION).contains(&exponent) {
        let fixed = format!("{:.*}", (PRECISION - 1 - exponent) as usize, v);
        strip_fraction_zeros(&fixed).to_owned()
    } else {
        let mantissa = strip_fraction_zeros(mantissa);
        let sign = if exponent < 0 { '-' } else { '+' };
        format!("{mantissa}e{sign}{:02}", exponent.abs())
    }
}

/// Drop trailing zeros after a decimal point, and the point itself if nothing follows it.
fn strip_fraction_zeros(s: &str) -> &str {
    if !s.contains('.') {
        return s;
    }
    s.trim_end_matches('0').trim_end_matches('.')
}

struct Json {
    out: String,
}

impl Json {
    fn raw(&mut self, text: &str) {
        self.out.push_str(text);
    }

    fn string(&mut self, s: &str) {
        self.out.push('"');
        for c in s.chars() {
            match c {
                '"' => self.out.push_str("\\\""),
                '\\' => self.out.push_str("\\\\"),
                '\n' => self.out.push_str("\\n"),
                '\r' => self.out.push_str("\\r"),
                '\t' => self.out.push_str("\\t"),
                c if (c as u32) < 0x20 => self.out.push_str(&format!("\\u{:04x}", c as u32)),
                c => self.out.push(c),
            }
        }
        self.out.push('"');
    }

    fn number(&mut self, v: f32) {
        self.out.push_str(&format_g9(v));
    }

    fn field(&mut self, key: &str) {
        if !self.out.is_empty() && !self.out.ends_with('{') && !self.out.ends_with(',') {
            self.out.push(',');
        }
        self.out.push('"');
        self.out.push_str(key);
        self.out.push_str("\":");
    }

    fn list<T: Copy>(&mut self, key: &str, values: &[T], mut item: impl FnMut(&mut Json, T)) {
        self.field(key);
        self.out.push('[');
        for (i, &v) in values.iter().enumerate() {
            if i > 0 {
                self.out.push(',');
            }
            item(self, v);
        }
        self.out.push(']');
    }

    fn ints<T: Copy + Into<i64>>(&mut self, key: &str, values: &[T]) {
        self.list(key, values, |j, v| j.out.push_str(&v.into().to_string()));
    }

    fn bytes<T: Copy>(&mut self, key: &str, values: &[T], to_byte: fn(T) -> u8) {
        self.list(key, values, |j, v| j.out.push_str(&to_byte(v).to_string()));
    }

    fn floats(&mut self, key: &str, values: &[f32]) {
        self.list(key, values, |j, v| j.number(v));
    }

    fn quads<T: Copy>(&mut self, key: &str, values: &[T], parts: fn(T) -> [f32; 4]) {
        self.list(key, values, |j, v| {
            let [a, b, c, d] = parts(v);
            j.out.push('[');
            j.number(a);
            j.out.push(',');
            j.number(b);
            j.out.push(',');
            j.number(c);
            j.out.push(',');
            j.number(d);
            j.out.push(']');
        });
    }

    fn rects(&mut self, key: &str, values: &[Rect]) {
        self.quads(key, values, |r| [r.x, r.y, r.width, r.height]);
    }

    fn insets(&mut self, key: &str, values: &[Insets]) {
        self.quads(key, values, |i| [i.top, i.right, i.bottom, i.left]);
    }

    fn open(&mut self, key: &str) {
        self.field(key);
        self.out.push('{');
    }

    fn close(&mut self) {
        self.out.push('}');
    }
}

pub(crate) fn to_json(s: &Snapshot) -> String {
    let mut j = Json { out: String::new() };
    let version = Version::CURRENT;
    j.raw("{");
    j.field("version");
    j.raw(&format!("[{},{}]", version.major, version.minor));
    j.field("sections");
    j.raw(&s.sections.bits().to_string());
    j.field("viewport");
    j.raw("[");
    j.number(s.viewport.width);
    j.raw(",");
    j.number(s.viewport.height);
    j.raw("]");
    j.field("device_pixel_ratio");
    j.number(s.viewport.device_pixel_ratio);
    j.field("strings");
    j.raw("[");
    for (i, text) in s.strings.iter().enumerate() {
        if i > 0 {
            j.raw(",");
        }
        j.string(text);
    }
    j.raw("]");

    if s.sections.contains(Sections::TREE) {
        let n = &s.nodes;
        j.open("nodes");
        j.ints("parent", &n.parent);
        j.bytes("kind", &n.kind, |k| k.to_byte());
        j.ints("name", &n.name);
        j.ints("id_attr", &n.id_attr);
        j.ints("class_attr", &n.class_attr);
        j.ints("text", &n.text);
        j.ints("attr_first", &n.attr_first);
        j.ints("attr_count", &n.attr_count);
        j.ints("attr_name", &n.attr_name);
        j.ints("attr_value", &n.attr_value);
        j.ints("box", &n.principal_box);
        j.close();
    }
    if s.sections.contains(Sections::BOXES) {
        let x = &s.boxes;
        j.open("boxes");
        j.ints("parent", &x.parent);
        j.ints("node", &x.node);
        j.bytes("pseudo", &x.pseudo, |p| p.to_byte());
        j.ints("class_name", &x.class_name);
        j.bytes("anonymous", &x.anonymous, |b| b as u8);
        j.ints("style", &x.style);
        j.rects("border_box", &x.border_box);
        j.rects("local_box", &x.local_box);
        j.rects("bounding", &x.bounding);
        j.insets("padding", &x.padding);
        j.insets("border", &x.border);
        j.insets("margin", &x.margin);
        j.ints("transform", &x.transform);
        j.ints("clip", &x.clip);
        j.ints("scroll_width", &x.scroll_width);
        j.ints("scroll_height", &x.scroll_height);
        j.close();
        let l = &s.lines;
        j.open("lines");
        j.ints("owner_box", &l.owner_box);
        j.rects("rect", &l.rect);
        j.floats("baseline", &l.baseline);
        j.close();
        let flat: Vec<f32> = s.transforms.iter().flatten().copied().collect();
        j.floats("transforms", &flat);
        j.rects("clips", &s.clips);
    }
    if s.sections.contains(Sections::STYLES) {
        let st = &s.styles;
        j.open("styles");
        j.ints("first", &st.first);
        j.ints("count", &st.count);
        j.ints("prop", &st.prop);
        j.ints("value", &st.value);
        j.bytes("used", &st.used, |b| b as u8);
        j.close();
    }
    if s.sections.contains(Sections::FRAGMENTS) {
        let f = &s.fragments;
        j.open("fragments");
        j.ints("box", &f.text_box);
        j.ints("line", &f.line);
        j.rects("rect", &f.rect);
        j.ints("text", &f.text);
        j.ints("start", &f.start);
        j.ints("end", &f.end);
        j.ints("font_family", &f.font_family);
        j.floats("font_size", &f.font_size);
        j.ints("font_weight", &f.font_weight);
        j.bytes("rtl", &f.rtl, |b| b as u8);
        j.close();
    }
    if s.sections.contains(Sections::IMAGES) {
        let im = &s.images;
        j.open("images");
        j.ints("owner_box", &im.owner_box);
        j.bytes("kind", &im.kind, |k| k.to_byte());
        j.rects("rect", &im.rect);
        j.ints("source", &im.source);
        j.floats("natural_width", &im.natural_width);
        j.floats("natural_height", &im.natural_height);
        j.close();
    }
    j.raw("}");
    j.out
}

#[cfg(test)]
mod tests {
    use super::format_g9;

    #[test]
    fn g9_matches_printf() {
        // Expected values are what glibc's printf("%.9g") prints for the same float.
        let cases: &[(f32, &str)] = &[
            (0.0, "0"),
            (-0.0, "-0"),
            (1.0, "1"),
            (-2.5, "-2.5"),
            (0.1, "0.100000001"),
            (1.0 / 3.0, "0.333333343"),
            (123456789.0, "123456792"),
            (1e9, "1e+09"),
            (1.5e10, "1.50000005e+10"),
            (0.0001, "9.99999975e-05"),
            (0.001, "0.00100000005"),
            (1e-5, "9.99999975e-06"),
            (3.4028235e38, "3.40282347e+38"),
            (1e-45, "1.40129846e-45"),
            (16.5, "16.5"),
            (800.0, "800"),
            (f32::NAN, "0"),
            (f32::INFINITY, "0"),
        ];
        for &(v, expected) in cases {
            assert_eq!(format_g9(v), expected, "format_g9({v:e})");
        }
    }

    #[test]
    fn g9_reads_back_the_same_float() {
        let mut x: u32 = 0x1234_5678;
        for _ in 0..20_000 {
            x ^= x << 13;
            x ^= x >> 17;
            x ^= x << 5;
            let v = f32::from_bits(x);
            if v.is_finite() {
                assert_eq!(format_g9(v).parse::<f32>().unwrap().to_bits(), v.to_bits(), "{v:e}");
            }
        }
    }
}
