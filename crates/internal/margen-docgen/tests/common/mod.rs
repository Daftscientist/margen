//! What the tests share: the documentation sources they read, loaded once.
//!
//! Two sets of sources:
//!
//! - [`fixture`]: the small stand-in in `tests/fixture` (bindings, descriptions, guides, programs and a theme) with the real WebIDL
//!   from margen-bindgen's test copy. Everything it reads is under `crates/`, so the tests that use it run anywhere,
//!   the remote builder of `scripts/margen-build` included, which receives only `crates/`.
//! - [`checkout`]: the real sources of this checkout (`docs/reference`, `docs/site`, `docs/assets/brand` and the WebIDL
//!   under `webkit/`). Only `tests/checkout.rs` uses it; it is built with `--features checkout`, which the docs
//!   workflow passes.

#![allow(dead_code)]

use margen_docgen::{Docs, Inputs};
use std::collections::BTreeMap;
use std::path::{Path, PathBuf};
use std::sync::OnceLock;

/// The repository root.
pub fn root() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("../../..")
}

/// This crate's directory.
pub fn crate_dir() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR"))
}

/// The inputs of the fixture: `tests/fixture`, and the WebIDL margen-bindgen's own tests read.
pub fn fixture_inputs() -> Inputs {
    let fixture = crate_dir().join("tests/fixture");
    Inputs {
        webcore: vec![root().join("crates/internal/margen-bindgen/tests/webidl")],
        features: root().join("crates/internal/margen-wtf/native/config/cmakeconfig.h"),
        reference: fixture.join("reference"),
        site: fixture.join("site"),
        // The fixture has no brand pack: its site is built without fonts and logos.
        brand: fixture.join("brand"),
        root: fixture.join("checkout"),
    }
}

/// The fixture's documentation, read and checked once for all the tests.
pub fn fixture() -> &'static Docs {
    static DOCS: OnceLock<Docs> = OnceLock::new();
    DOCS.get_or_init(|| margen_docgen::load(&fixture_inputs()).expect("the fixture loads"))
}

/// The documentation of this checkout, read and checked once for all the tests.
pub fn checkout() -> &'static Docs {
    static DOCS: OnceLock<Docs> = OnceLock::new();
    DOCS.get_or_init(|| {
        let inputs = Inputs::for_checkout(&root());
        for dir in [&inputs.reference, &inputs.site, &inputs.brand, &inputs.webcore[0]] {
            assert!(dir.is_dir(), "{} is missing: tests/checkout.rs reads the whole checkout", dir.display());
        }
        margen_docgen::load(&inputs).expect("the documentation sources load")
    })
}

/// Every file with the extension in a directory of the repository, joined.
pub fn read_dir_text(dir: &str, ext: &str) -> String {
    let mut paths: Vec<PathBuf> = std::fs::read_dir(root().join(dir)).expect(dir).flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|e| e == ext)).collect();
    paths.sort();
    paths.iter().map(|p| std::fs::read_to_string(p).unwrap()).collect::<Vec<_>>().join("\n")
}

/// Every member of every interface has a specification link, from its description or found from its IDL file.
pub fn assert_every_member_links_its_specification(docs: &Docs) {
    for i in docs.api.interfaces.values() {
        let page = docs.reference.pages.get(&i.name);
        for m in &i.members {
            let link = margen_docgen::pages::member_spec(i, m, page.and_then(|p| p.members.iter().find(|(n, _)| *n == m.name).map(|(_, d)| d)));
            assert!(link.starts_with("https://"), "{}.{} has no specification link: {link:?}", i.name, m.name);
        }
    }
}

/// Every HTML page names its Markdown twin, for agents and for copying, and the twin is there.
pub fn assert_every_page_has_a_markdown_twin(files: &BTreeMap<String, Vec<u8>>) {
    let html: Vec<&String> = files.keys().filter(|p| p.ends_with(".html") && *p != "404.html").collect();
    assert!(!html.is_empty());
    for p in html {
        let md = p.replace(".html", ".md");
        assert!(files.contains_key(&md), "{p} has no Markdown twin {md}");
        let leaf = md.rsplit('/').next().unwrap();
        assert!(String::from_utf8_lossy(&files[p]).contains(&format!("type=\"text/markdown\" href=\"{leaf}\"")), "{p} does not link {leaf}");
    }
}

/// Every link between pages leads to a page that is there, and every link into a page to a place on it, in the HTML and in
/// the Markdown.
pub fn assert_links_lead_somewhere(files: &BTreeMap<String, Vec<u8>>) {
    let base = "/margen/";
    let mut broken = Vec::new();
    for (path, bytes) in files.iter().filter(|(p, _)| p.ends_with(".html") || (p.ends_with(".md") && !p.starts_with("llms"))) {
        let text = String::from_utf8_lossy(bytes);
        let links: Vec<&str> = if path.ends_with(".html") {
            // Only inside tags: a page may show HTML as text.
            let tags = text.split('<').filter_map(|t| t.split('>').next());
            tags.flat_map(|tag| [" href=\"", " src=\""].iter().filter_map(|a| tag.split(a).nth(1)?.split('"').next()).collect::<Vec<_>>()).collect()
        } else {
            text.split("](").skip(1).filter_map(|t| t.split(')').next()).filter(|l| !l.contains([' ', '\n'])).collect()
        };
        for link in links.into_iter().filter(|l| !l.contains("://") && !l.starts_with("data:") && !l.starts_with("mailto:")) {
            let (file, place) = link.split_once('#').unwrap_or((link, ""));
            let mut parts: Vec<&str> = if file.starts_with('/') { Vec::new() } else { path.split('/').collect() };
            let file = file.strip_prefix(base).unwrap_or(file);
            if !file.is_empty() || parts.is_empty() {
                parts.pop();
                for part in file.split('/') {
                    if part == ".." { parts.pop(); } else { parts.push(part); }
                }
            }
            let target = parts.join("/");
            let Some(found) = files.get(&target) else {
                // The tests' fixture has no logos and pictures.
                if !target.starts_with("assets/") || files.contains_key("assets/logos/c.svg") {
                    broken.push(format!("{path}: {link}"));
                }
                continue;
            };
            let found = String::from_utf8_lossy(found);
            let on_page = |id: &str| found.contains(&format!("id=\"{id}\"")) || (target.ends_with(".md") && (found.contains(&format!("{{#{id}}}")) || found.lines().any(|l| l.starts_with('#') && margen_docgen::markdown::slug(l.trim_start_matches(['#', ' '])) == id)));
            if !place.is_empty() && target.contains('.') && !target.ends_with(".svg") && !on_page(place) {
                broken.push(format!("{path}: {link} (no such place)"));
            }
        }
    }
    broken.sort();
    broken.dedup();
    assert!(broken.is_empty(), "{} links lead nowhere, first: {:#?}", broken.len(), &broken[..broken.len().min(20)]);
}
