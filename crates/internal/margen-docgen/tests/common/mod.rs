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
    DOCS.get_or_init(|| margen_docgen::load(&Inputs::for_checkout(&root())).expect("the documentation sources load"))
}

/// Every file with the extension in a directory of the checkout, joined.
pub fn read_dir_text(dir: &str, ext: &str) -> String {
    let mut paths: Vec<PathBuf> = std::fs::read_dir(root().join(dir)).expect(dir).flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|e| e == ext)).collect();
    paths.sort();
    paths.iter().map(|p| std::fs::read_to_string(p).unwrap()).collect::<Vec<_>>().join("\n")
}
