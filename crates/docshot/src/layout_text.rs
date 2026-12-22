//! The layout text view: the box tree as indented text, in the style of WebKit's classic render
//! tree dumps. Character for character what the engine's C++ `toLayoutText` writes.
//!
//! ```text
//! RenderView (anonymous) at (0,0) size 800x600
//!   RenderBlock {HTML} at (0,0) size 800x34
//!     RenderBody {BODY} at (8,8) size 784x18
//!       RenderText {#text} at (0,0) size 39x18
//!         text run at (0,0) width 39: "Hello"
//! ```
//!
//! Each box prints its class name, then ` (anonymous)` or the node (`{#text}` for text, else the
//! element name in upper case), then its local box. Below a box come its text runs, positioned
//! relative to the box's border box. Numbers within 0.005 of an integer print as integers,
//! others with two decimals. Images are not listed.

use alloc::{borrow::ToOwned, format, string::String, vec, vec::Vec};
use crate::model::{Rect, Snapshot};

fn num(v: f32) -> String {
    let rounded = round(v);
    if (v - rounded).abs() < 0.005 {
        format!("{}", rounded as i32)
    } else {
        format!("{:.2}", v as f64)
    }
}

/// `v` rounded to the nearest integer, halfway cases away from zero: `f32::round`, which needs `std`. From 2^23 up
/// every `f32` is an integer already (and infinities and NaN stay as they are).
fn round(v: f32) -> f32 {
    if v.abs() < 8_388_608.0 {
        let half = if v >= 0.0 { 0.5 } else { -0.5 };
        // Exact in f64; the cast truncates toward zero.
        ((v as f64 + half) as i64) as f32
    } else {
        v
    }
}

pub(crate) fn to_layout_text(s: &Snapshot) -> String {
    let string = |index: u32| s.string(index).unwrap_or("");
    let box_count = s.boxes.len();
    let mut out = String::new();
    let mut depth = vec![0usize; box_count];
    // Text runs grouped by box, in snapshot (visual) order.
    let mut runs_of: Vec<Vec<usize>> = vec![Vec::new(); box_count];
    for (run, &b) in s.fragments.text_box.iter().enumerate() {
        if let Some(runs) = runs_of.get_mut(b as usize) {
            runs.push(run);
        }
    }

    for i in 0..box_count {
        let x = &s.boxes;
        let parent = x.parent[i];
        depth[i] = if parent < 0 { 0 } else { depth.get(parent as usize).map_or(0, |d| d + 1) };
        let indent = " ".repeat(depth[i] * 2);
        let class_name = x.class_name.get(i).map_or("", |&c| string(c));
        let node = x.node.get(i).copied().unwrap_or(-1);
        let label = if x.anonymous.get(i).copied().unwrap_or(false) {
            " (anonymous)".to_owned()
        } else {
            match usize::try_from(node).ok().and_then(|n| s.nodes.kind.get(n).map(|k| (n, k))) {
                Some((_, crate::NodeKind::Text)) => " {#text}".to_owned(),
                Some((n, _)) => format!(" {{{}}}", s.nodes.name.get(n).map_or("", |&name| string(name)).to_ascii_uppercase()),
                None => String::new(),
            }
        };
        let r = x.local_box.get(i).copied().unwrap_or_default();
        out += &format!("{indent}{class_name}{label} at ({},{}) size {}x{}\n", num(r.x), num(r.y), num(r.width), num(r.height));
        let origin: Rect = x.border_box.get(i).copied().unwrap_or_default();
        for &run in &runs_of[i] {
            let fr = s.fragments.rect.get(run).copied().unwrap_or_default();
            let text = s.fragments.text.get(run).map_or("", |&t| string(t));
            out += &format!(
                "{indent}  text run at ({},{}) width {}: \"{text}\"\n",
                num(fr.x - origin.x),
                num(fr.y - origin.y),
                num(fr.width)
            );
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::num;

    #[test]
    fn numbers_print_like_the_engine() {
        assert_eq!(num(0.0), "0");
        assert_eq!(num(8.004), "8");
        assert_eq!(num(-3.0), "-3");
        assert_eq!(num(17.5), "17.50");
        assert_eq!(num(0.125), "0.12");
        assert_eq!(num(-0.25), "-0.25");
        assert_eq!(num(2.996), "3");
    }
}
