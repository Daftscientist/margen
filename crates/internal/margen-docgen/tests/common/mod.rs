//! What the tests share: the documentation of this checkout, loaded once.

#![allow(dead_code)]

use margen_docgen::{Docs, Inputs};
use std::path::{Path, PathBuf};
use std::sync::OnceLock;

/// The repository root.
pub fn root() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("../../..")
}

/// The WebIDL, docs/reference and the guides of this checkout, read and checked once for all the tests.
pub fn docs() -> &'static Docs {
    static DOCS: OnceLock<Docs> = OnceLock::new();
    DOCS.get_or_init(|| {
        // The tests read the whole checkout: docs/reference, docs/site, docs/assets/brand and the WebIDL under webkit/.
        // scripts/margen-build sends only Cargo files, crates/ and examples/ to its builder, so there they cannot run;
        // they run with `cargo test -p margen-docgen` in a checkout and in the docs workflow.
        let inputs = Inputs::for_checkout(&root());
        for dir in [&inputs.reference, &inputs.site, &inputs.brand, &inputs.webcore[0]] {
            assert!(dir.is_dir(), "{} is missing: these tests need a full checkout (see tests/common/mod.rs)", dir.display());
        }
        margen_docgen::load(&inputs).expect("the documentation sources load")
    })
}

/// Every file with the extension in a directory of the checkout, joined.
pub fn read_dir_text(dir: &str, ext: &str) -> String {
    let mut paths: Vec<PathBuf> = std::fs::read_dir(root().join(dir)).expect(dir).flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|e| e == ext)).collect();
    paths.sort();
    paths.iter().map(|p| std::fs::read_to_string(p).unwrap()).collect::<Vec<_>>().join("\n")
}
