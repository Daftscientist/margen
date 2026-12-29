//! The real documentation sources of this checkout: docs/reference, the guides and theme in docs/site, the brand pack
//! and the WebIDL under webkit/.
//!
//! The other tests check the generator on a small fixture; these check that what is published is right: every
//! description matches the API, the common interfaces are described in full, the checked-in editor files are current,
//! every link leads somewhere, every language has its guides, and no page speaks of another language.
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
        site::build(common::checkout(), &theme, Some(&root.join("docs/assets/brand")), &site::Options::default()).expect("the site builds").into_iter().collect()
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
        "HTMLCollection", "Style", "Layout", "Animations", "Load", "boxlayout", "paintlist", "pixpaint", "fonts",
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
fn the_window_by_the_rules() {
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
fn what_works_and_what_is_planned() {
    let docs = common::checkout();
    let built = |lang: Lang, interface: &str, member: &str| docs.surface.built(lang, interface, member).is_some();
    for lang in Lang::ALL {
        for member in ["constructor", "document", "innerWidth", "innerHeight", "devicePixelRatio", "getComputedStyle", "advance", "loaded"] {
            assert!(built(lang, "Window", member), "{} has Window.{member}", lang.title());
        }
        for engine in ["Style", "Layout", "Animations", "Load"] {
            assert!(built(lang, engine, "constructor"), "{} has {engine}", lang.title());
        }
    }
    assert!(!built(Lang::Bun, "Window", "batch") && built(Lang::Python, "Window", "batch"));
}

/// `margen.hpp`, the stubs and the declarations name every member, and the comment of each says whether a program can use it.
#[test]
fn the_editor_files_say_what_is_not_built() {
    use margen_docgen::editor::{member_doc, NOT_YET};
    let docs = common::checkout();
    let mut planned = 0;
    for interface in docs.api.interfaces.values() {
        for member in interface.members.iter().filter(|m| !matches!(m.availability, Availability::Skipped { .. })) {
            let have = |lang: Lang| !interface.margen_only || docs.surface.built(lang, &interface.name, &member.name).is_some();
            for lang in Lang::ALL {
                let doc = member_doc(docs, lang, interface, member);
                let status = doc.status.unwrap_or_default();
                let what = format!("{}.{} in {}: {status:?}", interface.name, member.name, lang.title());
                assert!(!doc.notes.iter().any(|n| n.to_lowercase().contains("not implemented")), "{what} says it a second time");
                if have(lang) {
                    // A constructor that works may name settings that do not.
                    assert!(status.is_empty() || (member.name == "constructor" && status.starts_with("Settings not implemented yet: ")), "{what}");
                } else if Lang::ALL.into_iter().any(have) {
                    assert_eq!(status, format!("Not available in {}.", lang.title()), "{what}");
                } else {
                    planned += 1;
                    assert_eq!(status, NOT_YET, "{what}");
                }
            }
        }
    }
    assert!(planned > 0, "when nothing is planned any more, this test and the words for it can go");
}

/// The C file declares only what the real headers declare, in the same words.
#[test]
fn the_c_window_is_the_real_one() {
    let squash = |s: &str| s.split_whitespace().collect::<Vec<_>>().join(" ").replace("struct ", "");
    let headers: Vec<String> = ["crates/margen/include/margen", "crates/internal/margen-abi/include/margen"].iter().map(|dir| squash(&common::read_dir_text(dir, "h"))).collect();
    let ours = margen_docgen::editor::c_window(common::checkout());
    let declared: Vec<String> = ours.split("\nMARGEN_API ").skip(1).map(|rest| format!("MARGEN_API {};", squash(rest.split(';').next().unwrap()))).collect();
    assert!(declared.len() > 10, "{declared:?}");
    for declaration in &declared {
        assert!(headers.iter().any(|text| text.contains(declaration)), "no header has {declaration}");
    }
    let planned = ours.split("*/").next().unwrap();
    assert!(planned.contains("Window.pointer") && !planned.contains("Window.advance"), "{planned}");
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
    common::assert_every_page_has_a_markdown_twin(files());
    for l in Lang::ALL {
        // The tasks every language section covers.
        for page in ["index", "install", "quickstart", "find", "change", "style", "events", "errors", "files", "cookbook", "from-the-browser", "reference/index", "reference/Element", "reference/Window"] {
            assert!(files().contains_key(&format!("{}/{page}.md", l.slug())), "{}/{page}.md is built", l.slug());
        }
    }
    for page in ["index", "status", "learn/index", "learn/pipeline", "learn/windows", "learn/threads", "learn/loading", "learn/determinism"] {
        assert!(files().contains_key(&format!("{page}.md")), "{page}.md is built");
    }
}

#[test]
fn every_link_leads_somewhere() {
    common::assert_links_lead_somewhere(files());
}

#[test]
fn no_id_is_on_a_page_twice() {
    // A theme's own ids must not meet those of members such as `content` and `search`.
    let files: Vec<site::File> = files().clone().into_iter().collect();
    assert_eq!(site::double_ids(&files), Vec::<String>::new());
}

#[test]
fn a_member_stands_with_the_task_it_does_on_that_object() {
    // `remove` takes a class away in one interface and an element in another.
    let group = |interface: &str| margen_docgen::refpages::members(common::checkout(), Lang::Rust, interface).into_iter().find(|m| m.web == "remove").unwrap().group;
    assert_eq!(group("Element"), "Change the tree");
    assert_eq!(group("CharacterData"), "Change the tree");
    assert_eq!(group("DOMTokenList"), "Attributes and classes");
}

#[test]
fn an_article_fits_the_name_as_the_language_has_it() {
    let (c, rust) = (text("c/reference/Document.md"), text("rust/reference/Document.md"));
    assert!(c.contains("Makes a `margen_attr` node") && !c.contains("an `margen_"), "{c}");
    assert!(rust.contains("Makes an `Attr` node"), "{rust}");
}

#[test]
fn the_c_reference_has_its_strings_and_errors() {
    let page = text("c/reference/strings-and-errors.md");
    for part in ["margen_str margen_str_from_cstr(const char* s);", "typedef struct margen_string {", "margen_string margen_last_error_message(void);", "| `MARGEN_SYNTAX_ERR` | 12 |"] {
        assert!(page.contains(part), "{part:?} is on the page: {page}");
    }
    let search = text("c/search.json");
    for name in ["margen_str", "margen_string_free", "margen_status", "MARGEN_SYNTAX_ERR"] {
        assert!(search.contains(&format!("[\"{name}\",\"c/reference/strings-and-errors.html#")), "{name} is found");
    }
}

#[test]
fn search_finds_types_errors_and_what_is_not_there_yet() {
    let python = text("python/search.json");
    assert!(python.contains("[\"requestAnimationFrame\",\"status.html#what-works-in-each-language\",\"Not in Python yet\",\"\",\"\"]"));
    assert!(!python.contains("[\"querySelector\",\"status.html") && !python.contains("[\"offsetWidth\",\"status.html"));
    assert!(python.contains("ModuleNotFoundError"), "the words of an error lead to its guide");
    let rust = text("rust/search.json");
    assert!(rust.contains("[\"EventInit\",\"rust/reference/") && rust.contains("downcast"));
    assert!(!rust.contains("[\"querySelector\",\"status.html"));
    assert!(rust.contains("[\"set_text_content\",\"rust/reference/Node.html#textContent\""), "the call that sets a value is found by its own name");
    assert!(python.contains("\"python/errors.html#InvalidCharacterError\""), "an error leads to its line in the guide");
}

#[test]
fn every_language_has_the_same_calls() {
    // bindings/parity/check.py counts the bindings themselves; this is what a reader finds.
    let surface = &common::checkout().surface;
    // A plain function is a listener in Python and Bun, and only they close a window. The window itself takes listeners there, and
    // an event loop awaits it (`loaded_async()`, a promise) where Rust, C and C++ have `event_target()` and `poll_loaded()`.
    let own = |interface: &str, member: &str| {
        interface == "EventListener" || matches!((interface, member), ("Window", "close" | "closed" | "batch" | "eventTarget" | "pollLoaded"))
    };
    for lang in Lang::ALL {
        for interface in surface.interfaces(Lang::C) {
            for member in surface.members(Lang::C, interface).unwrap().keys().filter(|m| !own(interface, m)) {
                assert!(surface.has(lang, interface, member), "{interface}.{member} is not in the {} reference", lang.title());
            }
        }
        assert!(!text(&format!("{}/index.html", lang.slug())).contains(">Early version<"), "{}", lang.title());
    }
}

#[test]
fn a_cookbook_has_six_programs() {
    for l in Lang::ALL {
        let cookbook = text(&format!("{}/cookbook.md", l.slug()));
        let programs = cookbook.matches(&format!("```{}\n", l.code())).count();
        assert!(programs >= 6, "the {} cookbook has {programs} programs", l.title());
    }
}

/// The names a reader would take for another language's: its name, its package tools and how it writes a common call.
const SPEAKS_OF: &[(Lang, &[&str])] = &[
    (Lang::Python, &["Python", "asyncio", "pip install", "python3"]),
    (Lang::Bun, &["Bun", "JavaScript", "TypeScript", "Promise", "bun install", "npm"]),
    (Lang::Rust, &["Rust", "Cargo", "cargo add", "rustc"]),
    (Lang::Cpp, &["C++", "std::string", "std::optional", "std::vector"]),
    (Lang::C, &["margen_element_", "margen_status", " C API", "In C "]),
];

#[test]
fn no_page_speaks_of_another_language() {
    let mut found = Vec::new();
    for l in Lang::ALL {
        let prefix = format!("{}/", l.slug());
        for (path, bytes) in files().iter().filter(|(p, _)| p.starts_with(&prefix) && p.ends_with(".md")) {
            // Building Margen takes Rust whatever the language, and the table for web developers names the browser's words.
            if path.ends_with("/install.md") || path.ends_with("/from-the-browser.md") {
                continue;
            }
            let page = String::from_utf8_lossy(bytes);
            for (other, words) in SPEAKS_OF.iter().filter(|(o, _)| *o != l) {
                for word in words.iter().filter(|w| page.contains(**w)) {
                    found.push(format!("{path}: {word:?} ({})", other.title()));
                }
            }
        }
    }
    assert!(found.is_empty(), "{} pages speak of another language: {:#?}", found.len(), &found[..found.len().min(30)]);
}

#[test]
fn nearly_every_member_that_works_has_an_example_that_ran() {
    let docs = common::checkout();
    for l in Lang::ALL {
        let without: Vec<String> = margen_docgen::refpages::interfaces(docs, l)
            .into_iter()
            .flat_map(|(_, i, _)| margen_docgen::refpages::members(docs, l, i).into_iter().filter(|m| m.works() && m.group != "Constants" && m.example.is_none()).map(move |m| format!("{i}.{}", m.web)))
            .collect();
        assert!(without.is_empty(), "{}: no example of {without:?}", l.title());
    }
}

#[test]
fn the_theme_has_search_light_and_dark_and_its_fonts() {
    let page = text("rust/reference/Element.html");
    assert!(page.contains("id=\"site-search\""), "the search");
    assert!(page.contains("prefers-color-scheme") || text("assets/site.css").contains("prefers-color-scheme: dark"), "the page follows the system's theme");
    assert!(text("assets/site.js").contains("search.json"), "the script loads the search index");
    assert!(text("assets/site.css").contains("[data-theme=dark]"), "a dark theme can be chosen");
    assert!(files().contains_key("assets/fonts/instrument-sans.woff2") && files().contains_key("assets/fonts/OFL.txt"), "the font and its licence are copied");
}

#[test]
fn the_c_guides_say_the_rules_of_memory_plainly() {
    let guide = text("c/ownership.md");
    assert!(guide.lines().take(4).any(|l| l.contains("What a function gives you is yours")), "the rule comes first: {guide}");
    for needle in ["margen_string_free", "`_release`", "borrowed", "Do not release it twice", "```c"] {
        assert!(guide.contains(needle), "the guide says {needle:?}: {guide}");
    }
    assert!(text("c/errors.md").contains("MARGEN_OK"), "every status must be checked");
    assert!(text("c/sanitizers.md").contains("-fsanitize=address"), "how to find a mistake");
    assert!(text("llms-full-c.txt").contains("Page: c/ownership.md"), "the memory rules are in the C file");
    assert!(!text("llms-full-python.txt").contains("c/ownership"), "and only there");
}

/// Every call in a piece of code: its name, and the text after its `(`.
fn calls(code: &str) -> Vec<(&str, &str)> {
    let is_name = |c: char| c.is_alphanumeric() || c == '_';
    code.match_indices('(').map(|(at, _)| (code[..at].rsplit(|c| !is_name(c)).next().unwrap(), &code[at + 1..])).filter(|(name, _)| !name.is_empty()).collect()
}

/// How many arguments a call passes, from the text after its `(`.
fn arguments(after: &str) -> usize {
    // A comma counts when something follows it: the last one in a call over several lines ends nothing.
    let (mut depth, mut commas, mut any, mut quote) = (0, 0, false, None);
    let mut open = false;
    for c in after.chars() {
        if open && !c.is_whitespace() && c != ')' {
            (commas, open) = (commas + 1, false);
        }
        match (quote, c) {
            (Some(q), _) => {
                if c == q {
                    quote = None;
                }
            }
            (None, ')') if depth == 0 => break,
            (None, '"' | '\'' | '`') => (quote, any) = (Some(c), true),
            (None, '(' | '[' | '{') => (depth, any) = (depth + 1, true),
            (None, ')' | ']' | '}') => depth -= 1,
            (None, ',') if depth == 0 => open = true,
            _ => any |= !c.is_whitespace(),
        }
    }
    if any { commas + 1 } else { 0 }
}

#[test]
fn every_call_a_program_shows_is_found_by_its_name() {
    // A reader copies a name out of an example into the search.
    let docs = common::checkout();
    let mut lost = Vec::new();
    for lang in Lang::ALL {
        let search = text(&format!("{}/search.json", lang.slug()));
        let names: std::collections::BTreeSet<String> = docs.surface.names_with_arguments(lang).into_values().flatten().map(|(_, _, name)| name).collect();
        for program in docs.programs.names(lang).filter(|p| *p != "reference") {
            for (name, _) in calls(&docs.programs.get(lang, program).unwrap().code) {
                if names.contains(name) && !search.contains(&format!("[\"{name}\",")) {
                    lost.push(format!("{}: {name} in {program}", lang.slug()));
                }
            }
        }
    }
    assert_eq!(lost, Vec::<String>::new());
}

#[test]
fn an_example_passes_no_more_than_its_signature_takes() {
    let docs = common::checkout();
    let (mut seen, mut wrong) = (0, Vec::new());
    for lang in [Lang::Python, Lang::Bun] {
        let known = docs.surface.names_with_arguments(lang);
        for (member, code) in &docs.programs.get(lang, "reference").unwrap().examples {
            let (interface, web) = member.split_once('.').unwrap();
            let Some(declarations) = known.get(&(interface.to_string(), web.to_string())) else { continue };
            // `add(*tokens: str)` and `add(...tokens: string[])` take any number, but not `f(a, *, b)`.
            if docs.surface.declarations(lang, interface, web).is_some_and(|all| all.iter().any(|d| d.signature.contains("...") || d.signature.split("*").skip(1).any(|after| after.starts_with(char::is_alphabetic)))) {
                continue;
            }
            for (name, after) in calls(code) {
                let Some(most) = declarations.iter().filter(|d| d.2 == name || (web == "constructor" && name == interface)).map(|d| d.1).max() else { continue };
                seen += 1;
                if arguments(after) > most {
                    wrong.push(format!("{} {member} takes {most}: {code}", lang.slug()));
                }
            }
        }
    }
    assert!(seen > 20, "only {seen} calls were looked at");
    assert_eq!(wrong, Vec::<String>::new());
}
