//! The real documentation sources of this checkout: docs/reference, the guides and theme in docs/site, the brand pack
//! and the WebIDL under webkit/.
//!
//! The other tests check the generator on a small fixture; these check that what is published is right: every
//! description matches the API, the common interfaces are described in full, the checked-in editor files are current,
//! and the real site has its theme, fonts, search and the C memory guide as specified.
//!
//! The remote builder of scripts/margen-build receives only `crates/`, so this file is built only with
//! `--features checkout`, which the docs workflow passes:
//!
//! ```sh
//! cargo test -p margen-docgen --features checkout
//! ```

mod common;

use margen_docgen::api::Availability;
use margen_docgen::lang::{self, Lang};
use margen_docgen::site;
use std::collections::BTreeMap;
use std::sync::OnceLock;

/// The real site, built once.
fn files() -> &'static BTreeMap<String, Vec<u8>> {
    static FILES: OnceLock<BTreeMap<String, Vec<u8>>> = OnceLock::new();
    FILES.get_or_init(|| {
        let root = common::root();
        let theme = site::Theme::load(&root.join("docs/site/theme")).expect("the theme loads");
        site::build(common::checkout(), &theme, Some(&root.join("docs/assets/brand"))).expect("the site builds").into_iter().collect()
    })
}

fn text(path: &str) -> String {
    String::from_utf8(files().get(path).unwrap_or_else(|| panic!("{path} is built")).clone()).unwrap()
}

#[test]
fn the_sources_are_consistent() {
    // Loading runs margen_docgen::check, which fails on a description of a member that does not exist and on an
    // example or guide that does not render. common::checkout() loading at all is the test; also make sure the common
    // interfaces are described in full.
    let docs = common::checkout();
    assert!(margen_docgen::check(docs).is_empty());
    for iface in [
        "Window", "Document", "Node", "Element", "HTMLElement", "CSSStyleDeclaration", "DOMTokenList", "Event", "EventTarget", "DOMRect", "DOMRectReadOnly", "NodeList",
        "HTMLCollection", "Style", "Layout", "Load", "boxlayout", "paintlist", "pixpaint", "fonts",
    ] {
        // Every member Margen exposes or designs; the ones the engine does not have are listed as not available.
        let i = &docs.api.interfaces[iface];
        let page = &docs.reference.pages[iface];
        let missing: Vec<&str> = i.members.iter().filter(|m| !matches!(m.availability, Availability::Skipped { .. }) && page.member(&m.name).is_none()).map(|m| m.name.as_str()).collect();
        assert!(missing.is_empty(), "{iface}: not described: {missing:?}");
    }
}

#[test]
fn every_member_links_its_specification() {
    common::assert_every_member_links_its_specification(common::checkout());
}

#[test]
fn the_designed_window() {
    let sigs = |iface: &str, member: &str, lang: Lang| {
        let docs = common::checkout();
        let (owner, m) = docs.api.find_member(iface, member).unwrap_or_else(|| panic!("{iface}.{member} exists"));
        lang::signatures(&docs.api, lang, owner, m)
    };
    assert_eq!(sigs("Window", "constructor", Lang::C), ["margen_status margen_window_new(const margen_window_init* init, margen_window** result);"]);
    // Python takes the init as keyword arguments, with the defaults of the dictionary; fonts are optional (Margen's
    // bundled fonts when left out, docs/DECISIONS.md), engines an empty list.
    let py = sigs("Window", "constructor", Lang::Python).join("\n");
    assert!(py.starts_with("def __init__(self, *, html: str | None = None, url: str | None = None, content_type: str = \"text/html\""), "{py}");
    assert!(py.contains("fonts: Sequence[FontSource] | None = None"), "{py}");
    assert!(py.contains("engines: Sequence[Engine] = ()"), "{py}");
    assert_eq!(sigs("pixpaint", "rasterize", Lang::Bun).len(), 1);
}

#[test]
fn the_generated_editor_files_are_up_to_date() {
    // generated/editor is checked in for the bindings to consume; `margen-docgen editor` must have been run.
    let dir = common::crate_dir().join("generated/editor");
    for (path, text) in margen_docgen::editor::files(common::checkout()) {
        let on_disk = std::fs::read_to_string(dir.join(&path)).unwrap_or_default();
        assert!(on_disk == text, "generated/editor/{path} is stale: run `cargo run -p margen-docgen -- editor`");
    }
}

#[test]
fn the_site_has_every_page_in_every_language() {
    let html = files().keys().filter(|p| p.ends_with(".html") && *p != "404.html").count();
    assert!(html > 900, "only {html} pages");
    for l in Lang::ALL {
        for page in ["index", "reference/index", "reference/coverage", "reference/Element", "reference/Window", "guides/getting-started", "guides/dom", "guides/errors"] {
            for ext in ["html", "md"] {
                assert!(files().contains_key(&format!("{}/{page}.{ext}", l.slug())), "{}/{page}.{ext} is built", l.slug());
            }
        }
    }
    let token_list = text("python/reference/DOMTokenList.md");
    assert!(token_list.contains("| Available | 9 of 9 members |"), "{token_list}");
    assert!(text("c/reference/Window.md").contains("designed, not implemented yet"), "the Window page says it is designed only");
}

#[test]
fn the_theme_has_search_light_and_dark_and_the_brand_fonts() {
    let page = text("rust/reference/Element.html");
    assert!(page.contains("id=\"search-input\""), "the search box");
    assert!(page.contains("Links to MDN are links only"), "the footer says MDN is linked, not copied");
    assert!(text("assets/site.js").contains("search.json"), "the script loads the search index");
    let css = text("assets/site.css");
    assert!(css.contains("[data-theme=\"dark\"]") || css.contains("[data-theme=dark]"), "a dark theme");
    assert!(text("index.html").contains("prefers-color-scheme: dark"), "the page follows the system theme before it paints");
    assert!(files().contains_key("assets/fonts/Inter-Regular.ttf"), "the brand fonts are copied");
}

#[test]
fn the_dom_guide_is_in_every_language_with_its_own_code() {
    let python = text("python/guides/dom.md");
    let c = text("c/guides/dom.md");
    assert!(python.contains("```python") && !python.contains("```c\n"), "the Python page has only Python code");
    assert!(c.contains("margen_event_listener_new") && !c.contains("```python"), "the C page has only C code");
    assert!(python.contains("classes = element.class_list"), "{python}");
    assert!(text("bun/guides/dom.md").contains("const classes = element.classList;"));
    assert!(c.contains("margen_element_class_list(element)"));
}

#[test]
fn the_c_memory_guide_says_it_plainly_first() {
    let guide = text("c/guides/c-memory.md");
    let top: String = guide.lines().take(30).collect::<Vec<_>>().join("\n");
    for needle in ["C is the hard one", "margen_string_free", "must check", "your bug", "C++"] {
        assert!(top.contains(needle), "the top of the C memory guide says {needle:?}");
    }
    for needle in ["## The rules", "## The checklist", "## A complete example", "AddressSanitizer", "valgrind --leak-check=full"] {
        assert!(guide.contains(needle), "the C memory guide has {needle:?}");
    }
    assert!(text("llms-full-c.txt").contains("Page: c/guides/c-memory.md"), "the C memory guide is in the C file");
    assert!(!text("llms-full-python.txt").contains("c-memory"), "and only there");
}
