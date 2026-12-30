//! The markers of a list show the numbers a new document gives them. A marker gets its text in layout, so the trees here are laid
//! out by `boxlayout`, the crate above, as in `tests/scrolling.rs`.

use boxlayout::TreeLayout;
use domtree::{Document, Node};

fn page(body: &str) -> Document {
    textshape::install();
    let doc = Document::new("http://example.test/");
    cssstyle::set_viewport(&doc, 800, 600);
    markdom::parse_html_document(&doc, &format!("<!DOCTYPE html><body>{body}")).unwrap();
    doc
}

fn find(doc: &Document, selector: &str) -> Node {
    doc.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no {selector}"))
}

/// The text of every marker in the dump of a tree: `RenderListMarker {...} at (...) size ...: "3"`.
fn markers(layout: &TreeLayout) -> String {
    let dump = layout.dump();
    let lines = dump.lines().filter(|line| line.contains("RenderListMarker"));
    lines.map(|line| line.rsplit('"').nth(1).unwrap_or("none")).collect::<Vec<_>>().join(" ")
}

/// Changes a document that is laid out, and one that is not yet. Both must show the expected markers.
#[track_caller]
fn check(body: &str, change: impl Fn(&Document), expected: &str) {
    let kept = page(body);
    let mut layout = TreeLayout::build(&kept).unwrap();
    change(&kept);
    layout.update().unwrap();
    let new = page(body);
    change(&new);
    let new = TreeLayout::build(&new).unwrap();
    assert_eq!(markers(&new), expected, "{body}: a new document");
    assert_eq!(markers(&layout), expected, "{body}: the updated tree");
    assert_eq!(layout.dump(), new.dump(), "{body}");
}

/// A new element that counts by `step` and shows no number.
fn insert_step(doc: &Document, before: Option<&str>, step: &str) {
    let new = doc.create_element("p").unwrap();
    new.set_attribute("style", &format!("counter-increment: list-item {step}")).unwrap();
    find(doc, "#l").insert_before(&new, before.map(|before| find(doc, before)).as_ref()).unwrap();
}

fn remove(doc: &Document, selector: &str) {
    let node = find(doc, selector);
    node.parent().unwrap().remove_child(&node).unwrap();
}

#[test]
fn the_markers_of_a_reversed_list_follow_what_comes_after_them() {
    let list = "<ol id=l reversed><li id=a>a<li id=b>b<li id=c>c</ol>";
    check(list, |_| {}, "3 2 1");
    check(list, |doc| remove(doc, "#c"), "2 1");
    check(list, |doc| remove(doc, "#b"), "2 1");
    check(list, |doc| insert_step(doc, None, "-1"), "4 3 2");
    check(list, |doc| insert_step(doc, Some("#b"), "-2"), "5 2 1");
    check(list, |doc| find(doc, "#c").set_attribute("style", "counter-increment: list-item -3").unwrap(), "7 6 3");
    check("<ol id=l reversed><li>a<li>b<p id=p style='counter-increment: list-item -1'>c</p></ol>", |doc| remove(doc, "#p"), "2 1");
}

#[test]
fn the_markers_of_a_list_follow_what_counts_before_them() {
    let list = "<ol id=l><li id=a>a<li id=b>b<li id=c>c</ol>";
    check(list, |doc| insert_step(doc, Some("#a"), "1"), "2 3 4");
    check(list, |doc| insert_step(doc, Some("#b"), "5"), "1 7 8");
    check(list, |doc| remove(doc, "#a"), "1 2");
    // A start of its own does not depend on what follows.
    check("<ol id=l reversed start=9><li>a<li id=b>b</ol>", |doc| insert_step(doc, None, "-1"), "9 8");
}
