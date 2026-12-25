//! Shared by the layout tests: documents parsed from HTML in a viewport, laid out with the Ahem test font.

#![allow(dead_code)]

use boxlayout::{BoxGeometry, Edges, ElementMetrics, Fragment, Layout, Rect, TreeLayout};
use domtree::{Document, Node};

/// Install the Skia font backend, as a host does. The tests rely on the bundled Ahem, picked by name: its glyphs are
/// boxes one em wide with an ascent of 0.8em and a descent of 0.2em, so text widths and line heights are exact.
fn private_fonts() {
    textshape::install();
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

/// `markup` laid out in an 800 x 600 viewport, after a style sheet that removes the body's margin and sets the text in Ahem at
/// 10px with 10px lines (each character is a 10px square, each line 10px tall). Checks that the document's render tree is laid
/// out the same.
pub fn laid_out(markup: &str) -> (Document, Layout) {
    let (doc, layout) = laid_out_without_render_tree(markup);
    assert_same_as_render_tree(&doc, &layout);
    (doc, layout)
}

/// As [`laid_out`], for content that the render tree is known to lay out differently. The test says why.
pub fn laid_out_without_render_tree(markup: &str) -> (Document, Layout) {
    let doc = ahem_document(markup);
    let layout = boxlayout::layout(&doc).unwrap();
    (doc, layout)
}

/// The render tree of the same document, laid out.
pub fn laid_out_render_tree(markup: &str) -> (Document, TreeLayout) {
    let doc = ahem_document(markup);
    let layout = TreeLayout::build(&doc).unwrap();
    (doc, layout)
}

pub fn ahem_document(markup: &str) -> Document {
    document(&format!("<!DOCTYPE html><style>body {{ margin: 0; font: 10px/10px Ahem }}</style>{markup}"), 800, 600)
}

/// Every node of a document, in document order.
pub fn all_nodes(doc: &Document) -> Vec<Node> {
    let mut nodes = Vec::new();
    let mut stack = vec![doc.node()];
    while let Some(node) = stack.pop() {
        stack.extend(node.next_sibling());
        stack.extend(node.first_child());
        nodes.push(node);
    }
    nodes
}

/// Checks that the render tree of `doc` is laid out like the document on its own (`layout`): for every node the same box, the same
/// pieces, the same lines, and for every element the same geometry for scripts. The document has no render tree afterwards.
///
/// Two things differ by design. The right margin: where a box and its margins do not fill the containing block, `layout()` gives the
/// margin that fills it (CSS 2 10.3.3), and the render tree the margin of the style. Table columns: they have a renderer, and
/// no box in `layout()`.
pub fn assert_same_as_render_tree(doc: &Document, layout: &Layout) {
    let tree = TreeLayout::build(doc).unwrap();
    for node in all_nodes(doc) {
        if matches!(node.node_name().as_str(), "COL" | "COLGROUP") {
            continue;
        }
        let what = describe(&node);
        assert_eq!(tree.box_geometry(&node).map(rounded_box), layout.box_geometry(&node).map(rounded_box), "the box of {what}");
        assert_eq!(rounded_pieces(tree.fragments(&node)), rounded_pieces(layout.fragments(&node)), "the pieces of {what}");
        assert_eq!(rounded(tree.lines(&node)), rounded(layout.lines(&node)), "the lines of {what}");
        assert_eq!(rounded(tree.client_rects(&node)), rounded(layout.client_rects(&node)), "the client rects of {what}");
        assert_eq!(tree.element_metrics(&node).map(metrics), layout.element_metrics(&node).map(metrics), "the metrics of {what}");
    }
}

fn describe(node: &Node) -> String {
    match node.attribute("id") {
        Some(id) => format!("{}#{id}", node.node_name()),
        None => format!("{} {:?}", node.node_name(), node.text_content().trim()),
    }
}

fn rounded(rects: Vec<Rect>) -> Vec<(f32, f32, f32, f32)> {
    rects.into_iter().map(rect).collect()
}

fn rounded_pieces(pieces: Vec<Fragment>) -> Vec<((f32, f32, f32, f32), u32, u32, usize)> {
    pieces.into_iter().map(|f| (rect(f.rect), f.start, f.end, f.line)).collect()
}

type BoxValues = ((f32, f32, f32, f32), [f32; 3], Edges, Edges);

fn rounded_box(b: BoxGeometry) -> BoxValues {
    (rect(b.border_box), [b.margin.top, b.margin.bottom, b.margin.left], b.border, b.padding)
}

/// The metrics as values that compare: the offset parent by its address.
fn metrics(m: ElementMetrics) -> ((f32, f32, f32, f32), usize, [i32; 12]) {
    let sizes = [
        m.offset_left, m.offset_top, m.offset_width, m.offset_height, m.client_left, m.client_top, m.client_width, m.client_height,
        m.scroll_width, m.scroll_height, m.scroll_left, m.scroll_top,
    ];
    (rect(m.bounding_client_rect), m.offset_parent.map_or(0, |node| node.as_ptr() as usize), sizes)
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
