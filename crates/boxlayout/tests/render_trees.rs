//! The layout of render trees, compared with the whole engine: pages of WebKit's LayoutTests with flexible boxes, grids, tables,
//! columns and replaced elements, and the render tree and geometry the whole engine gives them (tests/data/render-trees).

mod common;

use boxlayout::TreeLayout;
use common::{all_nodes, document};
use std::path::PathBuf;

struct Page {
    name: String,
    html: String,
    expected: String,
}

fn pages(directory: &str) -> Vec<Page> {
    let root = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests/data/render-trees");
    let read = |name: &str| std::fs::read_to_string(root.join(name)).unwrap_or_else(|error| panic!("{name}: {error}"));
    let pages: Vec<Page> = read("tests.txt")
        .lines()
        .filter(|line| line.starts_with(directory))
        .map(|name| Page {
            name: name.to_owned(),
            html: read(name),
            expected: read(&format!("{}-expected.txt", name.strip_suffix(".html").unwrap())),
        })
        .collect();
    assert!(!pages.is_empty(), "no pages in {directory}");
    pages
}

/// The lines in which two dumps differ.
fn difference(expected: &str, actual: &str) -> String {
    let (expected, actual): (Vec<_>, Vec<_>) = (expected.lines().collect(), actual.lines().collect());
    let mut text = String::new();
    for index in 0..expected.len().max(actual.len()) {
        let (want, have) = (expected.get(index).unwrap_or(&""), actual.get(index).unwrap_or(&""));
        if want != have {
            text += &format!("    line {}\n      engine: {want}\n      here:   {have}\n", index + 1);
        }
    }
    text
}

fn check(directory: &str) {
    let mut failures = String::new();
    let pages = pages(directory);
    let mut failed = 0;
    for page in &pages {
        let doc = document(&page.html, 800, 600);
        let problem = match TreeLayout::build(&doc) {
            Ok(layout) => difference(&page.expected, &layout.dump()),
            Err(error) => format!("    {error}\n"),
        };
        if !problem.is_empty() {
            failed += 1;
            failures += &format!("  {}\n{problem}", page.name);
        }
    }
    assert!(failures.is_empty(), "{failed} of {} pages differ from the whole engine:\n{failures}", pages.len());
}

#[test]
fn flexible_boxes() {
    check("fast/flexbox/");
}

#[test]
fn grids() {
    check("fast/css-grid-layout/");
}

#[test]
fn tables() {
    check("fast/table/");
}

#[test]
fn columns() {
    check("fast/multicol/");
}

#[test]
fn replaced_elements() {
    check("fast/replaced/");
}

/// A layout that is brought up to date gives what a new layout of the changed document gives: after the viewport changes and
/// changes back, which lays out everything again, and after boxes change size, come and go.
#[test]
fn an_update_gives_the_layout_of_the_changed_document() {
    let mut failures = String::new();
    for directory in ["fast/flexbox/", "fast/css-grid-layout/", "fast/table/", "fast/multicol/", "fast/replaced/"] {
        for page in pages(directory) {
            let doc = document(&page.html, 800, 600);
            let mut layout = TreeLayout::build(&doc).unwrap();
            let mut update = |change: &str| {
                layout.update().unwrap();
                layout.dump().lines().map(|line| line.to_owned() + "\n").collect::<String>() + change
            };
            cssstyle::set_viewport(&doc, 500, 400);
            let narrow = update("the viewport shrinks");
            cssstyle::set_viewport(&doc, 800, 600);
            let wide = update("the viewport grows back");
            // The last element of the body gets a size, then a box comes before it, then it goes.
            let body = doc.node().query_selector("body").unwrap().unwrap();
            let last = all_nodes(&doc).into_iter().rev().find(|node| node.attribute("style").is_some());
            if let Some(last) = &last {
                last.set_attribute("style", "width: 37px; height: 23px").unwrap();
            }
            let resized = update("an element changes size");
            let added = doc.create_element("div").unwrap();
            added.set_attribute("style", "height: 11px").unwrap();
            body.insert_before(&added, body.first_child().as_ref()).unwrap();
            let grown = update("an element is added");
            body.remove_child(&added).unwrap();
            let shrunk = update("the element is removed");
            drop(layout);

            let mut expect = |change: &str, actual: &str, prepare: &dyn Fn()| {
                prepare();
                let fresh = TreeLayout::build(&doc).unwrap().dump() + change;
                let problem = difference(&fresh, actual);
                if !problem.is_empty() {
                    failures += &format!("  {}: {change}\n{problem}", page.name);
                }
            };
            expect("the element is removed", &shrunk, &|| ());
            expect("an element changes size", &resized, &|| ());
            expect("an element is added", &grown, &|| body.insert_before(&added, body.first_child().as_ref()).unwrap());
            let original = document(&page.html, 800, 600);
            let fresh = TreeLayout::build(&original).unwrap().dump();
            failures += &difference(&(fresh + "the viewport grows back"), &wide);
            cssstyle::set_viewport(&original, 500, 400);
            let fresh = TreeLayout::build(&original).unwrap().dump();
            failures += &difference(&(fresh + "the viewport shrinks"), &narrow);
        }
    }
    assert!(failures.is_empty(), "layouts after an update that differ from a new one:\n{failures}");
}
