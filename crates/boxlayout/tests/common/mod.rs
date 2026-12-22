//! Shared by the layout tests: documents parsed from HTML in a viewport, laid out with the Ahem test font.

#![allow(dead_code)]

use boxlayout::{BoxGeometry, Fragment, Layout, Rect};
use domtree::{Document, Node};
use std::path::PathBuf;
use std::sync::OnceLock;

/// Install the Skia font backend, as a host does, and point fontconfig at a configuration that lists only the Ahem font
/// of tests/data, before the first font lookup of the test process (the font cache reads the configuration once, when
/// it is created). Ahem's glyphs are boxes one em wide with an ascent of 0.8em and a descent of 0.2em, so text widths
/// and line heights are exact.
fn private_fonts() {
    textshape::install();
    static CONFIG: OnceLock<PathBuf> = OnceLock::new();
    CONFIG.get_or_init(|| {
        let fonts = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests/data");
        let dir = std::env::temp_dir().join(format!("boxlayout-fonts-{}", std::process::id()));
        std::fs::create_dir_all(&dir).expect("create the fontconfig directory");
        let config = dir.join("fonts.conf");
        let text = format!(
            "<?xml version=\"1.0\"?>\n<!DOCTYPE fontconfig SYSTEM \"fonts.dtd\">\n<fontconfig>\n  <dir>{}</dir>\n  <cachedir>{}</cachedir>\n</fontconfig>\n",
            fonts.display(),
            dir.join("cache").display()
        );
        std::fs::write(&config, text).expect("write fonts.conf");
        std::env::set_var("FONTCONFIG_FILE", &config);
        config
    });
}

/// A document parsed from `markup` with a viewport of `width` x `height` CSS pixels.
pub fn document(markup: &str, width: u32, height: u32) -> Document {
    private_fonts();
    let doc = Document::new("http://example.test/");
    // Gives the viewport first, which also registers the style layer before the parser inserts the style sheets.
    cssstyle::set_viewport(&doc, width, height);
    markdom::parse_html_document(&doc, markup).unwrap();
    doc
}

/// `markup` laid out in an 800 x 600 viewport, after a style sheet that removes the body's margin and sets the text in
/// Ahem at 10px with 10px lines (each character is a 10px square, each line 10px tall).
pub fn laid_out(markup: &str) -> (Document, Layout) {
    let doc = document(&format!("<!DOCTYPE html><style>body {{ margin: 0; font: 10px/10px Ahem }}</style>{markup}"), 800, 600);
    let layout = boxlayout::layout(&doc).unwrap();
    (doc, layout)
}

pub fn element(doc: &Document, selector: &str) -> Node {
    doc.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

pub fn geometry(doc: &Document, layout: &Layout, selector: &str) -> BoxGeometry {
    layout.box_geometry(&element(doc, selector)).unwrap_or_else(|| panic!("{selector} has no box"))
}

/// The border box of the element `selector` as (x, y, width, height).
pub fn border_box(doc: &Document, layout: &Layout, selector: &str) -> (f32, f32, f32, f32) {
    let r = geometry(doc, layout, selector).border_box;
    (r.x, r.y, r.width, r.height)
}

/// `value` at the precision of layout (LayoutUnit, 1/64 of a CSS pixel). Text advances come from the font in floating
/// point, so ten Ahem characters at 10px measure 99.99985px, not 100px; at layout precision they are 100px.
pub fn px(value: f32) -> f32 {
    (value * 64.0).round() / 64.0
}

/// A rectangle as (x, y, width, height), at layout precision.
pub fn rect(r: Rect) -> (f32, f32, f32, f32) {
    (px(r.x), px(r.y), px(r.width), px(r.height))
}

/// The fragments of the first child (a text node) of the element `selector`, as (x, y, width, height) and the text
/// range.
pub fn text_fragments(doc: &Document, layout: &Layout, selector: &str) -> Vec<((f32, f32, f32, f32), (u32, u32))> {
    let text = element(doc, selector).first_child().expect("the element has a child");
    layout.fragments(&text).into_iter().map(|f: Fragment| (rect(f.rect), (f.start, f.end))).collect()
}

/// The line boxes of the element `selector` as (x, y, width, height).
pub fn lines(doc: &Document, layout: &Layout, selector: &str) -> Vec<(f32, f32, f32, f32)> {
    layout.lines(&element(doc, selector)).into_iter().map(rect).collect()
}
