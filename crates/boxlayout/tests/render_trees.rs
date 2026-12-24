//! The layout of render trees, compared with the whole engine: pages of WebKit's LayoutTests with flexible boxes, grids, tables,
//! columns and replaced elements, and the render tree and geometry the whole engine gives them (tests/data/render-trees).

mod common;

use boxlayout::TreeLayout;
use common::{all_nodes, document};
use domtree::{Document, Node};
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
            text += &format!("    line {}\n      expected: {want}\n      here:     {have}\n", index + 1);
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

/// The changes that are made to every page, one after the other, with the names `margen_treedump --changes yes` gives them.
const CHANGES: [(&str, fn(&Document)); 5] = [
    ("narrow", |doc| cssstyle::set_viewport(doc, 500, 400)),
    ("wide", |doc| cssstyle::set_viewport(doc, 800, 600)),
    // The last element with a style attribute gets a size.
    ("resized", |doc| {
        if let Some(last) = all_nodes(doc).into_iter().rev().find(|node| node.attribute("style").is_some()) {
            last.set_attribute("style", "width: 37px; height: 23px").unwrap();
        }
    }),
    // A box comes before the content of the body, and goes.
    ("grown", |doc| {
        let added = doc.create_element("div").unwrap();
        added.set_attribute("style", "height: 11px").unwrap();
        let body = body(doc);
        body.insert_before(&added, body.first_child().as_ref()).unwrap();
    }),
    ("shrunk", |doc| {
        let body = body(doc);
        body.remove_child(&body.first_child().unwrap()).unwrap();
    }),
];

fn body(doc: &Document) -> Node {
    doc.node().query_selector("body").unwrap().unwrap()
}

/// After every change, a layout that is brought up to date is the one a new layout of the changed document gives.
///
/// In a few pages WebKit's layout depends on the layout before it (a percentage height that is resolved in one and not in the
/// other, for example). For them, listed in changes.txt, the updated layout is compared with what the whole engine has after
/// the same changes.
#[test]
fn an_update_gives_the_layout_of_the_changed_document() {
    let root = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests/data/render-trees");
    let mut failures = String::new();
    for directory in ["fast/flexbox/", "fast/css-grid-layout/", "fast/table/", "fast/multicol/", "fast/replaced/"] {
        for page in pages(directory) {
            let doc = document(&page.html, 800, 600);
            let mut layout = TreeLayout::build(&doc).unwrap();
            for (index, (name, change)) in CHANGES.iter().enumerate() {
                change(&doc);
                layout.update().unwrap();
                let engine = root.join(format!("{}-{name}-expected.txt", page.name.strip_suffix(".html").unwrap()));
                let expected = std::fs::read_to_string(engine).unwrap_or_else(|_| {
                    let changed = document(&page.html, 800, 600);
                    CHANGES[..=index].iter().for_each(|(_, change)| change(&changed));
                    TreeLayout::build(&changed).unwrap().dump()
                });
                let problem = difference(&expected, &layout.dump());
                if !problem.is_empty() {
                    failures += &format!("  {}, {name}:\n{problem}", page.name);
                }
            }
        }
    }
    assert!(failures.is_empty(), "layouts after an update that differ from the expected ones:\n{failures}");
}
