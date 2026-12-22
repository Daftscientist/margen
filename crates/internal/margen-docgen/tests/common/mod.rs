//! What the tests share: the documentation sources they read, loaded once.
//!
//! Two sets of sources:
//!
//! - [`fixture`]: the small stand-in in `tests/fixture` (descriptions, guides and a page template) with the real WebIDL
//!   from margen-bindgen's test copy. Everything it reads is under `crates/`, so the tests that use it run anywhere,
//!   the remote builder of `scripts/margen-build` included, which receives only `crates/`.
//! - [`checkout`]: the real sources of this checkout (`docs/reference`, `docs/site`, `docs/assets/brand` and the WebIDL
//!   under `webkit/`). Only `tests/checkout.rs` uses it; it is built with `--features checkout`, which the docs
//!   workflow passes.

#![allow(dead_code)]

use margen_docgen::{Docs, Inputs};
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
