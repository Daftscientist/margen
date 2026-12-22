//! The site, the files for agents and the editor files, built from this checkout's sources.

mod common;

use margen_docgen::lang::Lang;
use margen_docgen::site;
use std::collections::BTreeMap;
use std::sync::OnceLock;

/// The whole site, built once.
fn files() -> &'static BTreeMap<String, Vec<u8>> {
    static FILES: OnceLock<BTreeMap<String, Vec<u8>>> = OnceLock::new();
    FILES.get_or_init(|| {
        let root = common::root();
        let theme = site::Theme::load(&root.join("docs/site/theme")).expect("the theme loads");
        site::build(common::docs(), &theme, Some(&root.join("docs/assets/brand"))).expect("the site builds").into_iter().collect()
    })
}

fn text(path: &str) -> String {
    String::from_utf8(files().get(path).unwrap_or_else(|| panic!("{path} is built")).clone()).unwrap()
}

#[test]
fn every_page_is_html_and_markdown_at_the_same_path() {
    let html: Vec<&String> = files().keys().filter(|p| p.ends_with(".html") && *p != "404.html").collect();
    assert!(html.len() > 900, "only {} pages", html.len());
    for p in html {
        let md = p.replace(".html", ".md");
        assert!(files().contains_key(&md), "{p} has no Markdown twin {md}");
        // Each page names its Markdown twin, for agents and for copying.
        let page = text(p);
        let leaf = md.rsplit('/').next().unwrap();
        assert!(page.contains(&format!("type=\"text/markdown\" href=\"{leaf}\"")), "{p} does not link {leaf}");
    }
}

#[test]
fn every_language_has_the_same_pages() {
    let paths = |l: Lang| -> Vec<String> {
        let prefix = format!("{}/", l.slug());
        files().keys().filter_map(|p| p.strip_prefix(&prefix)).filter(|p| p.ends_with(".md") && !p.starts_with("guides/")).map(String::from).collect()
    };
    let rust = paths(Lang::Rust);
    for l in Lang::ALL {
        assert_eq!(paths(l), rust, "{} has different reference pages from Rust", l.title());
    }
}

#[test]
fn reference_pages_have_the_same_structure_in_every_language() {
    // The second-level headings of a page are the same in every language, so a reader (or an agent) who knows where
    // something is on one page knows where it is on all of them.
    let headings = |l: Lang, iface: &str| -> Vec<String> { text(&format!("{}/reference/{iface}.md", l.slug())).lines().filter(|x| x.starts_with("## ")).map(String::from).collect() };
    for iface in ["Element", "DOMTokenList", "Window", "Document", "CSSStyleDeclaration"] {
        let rust = headings(Lang::Rust, iface);
        assert!(rust.iter().any(|h| h == "## Members"), "{iface}: {rust:?}");
        for l in Lang::ALL {
            assert_eq!(headings(l, iface), rust, "{iface} in {}", l.title());
        }
    }
}

#[test]
fn pages_say_what_works_today() {
    let token_list = text("python/reference/DOMTokenList.md");
    assert!(token_list.contains("| Available | 9 of 9 members |"), "{token_list}");
    let window = text("c/reference/Window.md");
    assert!(window.contains("designed, not implemented yet"), "the Window page says it is designed only");
    let coverage = text("rust/reference/coverage.md");
    assert!(coverage.contains("DOMTokenList"));
}

#[test]
fn members_link_the_specification_and_mdn_without_copying_it() {
    let page = text("bun/reference/Element.md");
    assert!(page.contains("[Specification](https://dom.spec.whatwg.org/#dom-element-getattribute)"), "the spec anchor of getAttribute");
    assert!(page.contains("[MDN](https://developer.mozilla.org/en-US/docs/Web/API/Element/getAttribute)"));
    let footer = text("bun/reference/Element.html");
    assert!(footer.contains("Links to MDN are links only"));
}

#[test]
fn the_language_switcher_and_search_are_on_every_language_page() {
    for l in Lang::ALL {
        let page = text(&format!("{}/reference/Element.html", l.slug()));
        // The switcher offers every language, and the script keeps the reader's place when switching.
        for other in Lang::ALL {
            assert!(page.contains(other.title()), "{} page lists {}", l.title(), other.title());
        }
        assert!(page.contains("id=\"search-input\""));
        let index = text(&format!("{}/search.json", l.slug()));
        assert!(index.contains("\"u\":\"reference/Element.html\""), "{} search index has Element", l.title());
    }
    let js = text("assets/site.js");
    assert!(js.contains("search.json"), "the script loads the search index");
}

#[test]
fn light_and_dark_themes() {
    let css = text("assets/site.css");
    assert!(css.contains("[data-theme=\"dark\"]") || css.contains("[data-theme=dark]"), "a dark theme");
    let page = text("index.html");
    assert!(page.contains("prefers-color-scheme: dark"), "the page follows the system theme before it paints");
    assert!(files().contains_key("assets/fonts/Inter-Regular.ttf"), "the brand fonts are copied");
}

#[test]
fn files_for_agents() {
    let index = text("llms.txt");
    assert!(index.starts_with("# Margen\n"));
    for l in Lang::ALL {
        assert!(index.contains(&format!("llms-full-{}.txt", l.slug())), "llms.txt links the full {} file", l.title());
        let full = text(&format!("llms-full-{}.txt", l.slug()));
        assert!(full.contains(&format!("Page: {}/reference/Element.md", l.slug())));
        assert!(full.contains(&format!("Page: {}/guides/getting-started.md", l.slug())));
    }
    assert!(text("llms-full-c.txt").contains("Page: c/guides/c-memory.md"), "the C memory guide is in the C file");
    assert!(!text("llms-full-python.txt").contains("c-memory"), "and only there");
}

#[test]
fn guides_are_in_every_language_with_its_own_code() {
    let python = text("python/guides/dom.md");
    let c = text("c/guides/dom.md");
    assert!(python.contains("```python") && !python.contains("```c\n"), "the Python page has only Python code");
    assert!(c.contains("margen_event_listener_new") && !c.contains("```python"), "the C page has only C code");
    // An `example` block, rendered with the language's names.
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
}

#[test]
fn editor_files_for_every_language() {
    let files = margen_docgen::editor::files(common::docs());
    let get = |suffix: &str| files.iter().find(|(p, _)| p.ends_with(suffix)).map(|(_, t)| t.clone()).unwrap_or_else(|| panic!("{suffix} is generated"));
    let docs_json = get("docs.json");
    assert!(docs_json.contains("\"margen_dom_token_list_add\""), "docs.json is keyed by C function, for rustdoc");
    let pyi = get("python/margen/__init__.pyi");
    assert!(pyi.contains("def add(self, *tokens: str) -> None:"));
    assert!(pyi.contains("\"\"\"Adds one or more tokens"), "the descriptions are docstrings");
    let ts = get("typescript/margen.d.ts");
    assert!(ts.contains("add(...tokens: string[]): void;"));
    assert!(ts.contains("@see https://dom.spec.whatwg.org/#dom-domtokenlist-add"), "JSDoc links the spec");
    let c = get("c/margen/dom.doxygen.h");
    assert!(c.contains("@brief") || c.contains("Adds one or more tokens"), "Doxygen comments in the C declarations");
    let cpp = get("cpp/margen/margen.hpp");
    assert!(cpp.contains("void add(std::initializer_list<std::string_view> tokens = {});"));
}

#[test]
fn the_generated_editor_files_are_up_to_date() {
    // generated/editor is checked in for the bindings to consume; `margen-docgen editor` must have been run.
    let dir = common::root().join("crates/internal/margen-docgen/generated/editor");
    for (path, text) in margen_docgen::editor::files(common::docs()) {
        let on_disk = std::fs::read_to_string(dir.join(&path)).unwrap_or_default();
        assert!(on_disk == text, "generated/editor/{path} is stale: run `cargo run -p margen-docgen -- editor`");
    }
}
