//! Writes the test document of `tests/common` in every section variant as `<variant>.msnap` into
//! the directory given as the only argument. `tests/data/regenerate.sh` uses it to produce the
//! input of the C++ parity check; see `tests/data/README.md`.

#[path = "../tests/common/mod.rs"]
mod common;

fn main() {
    let dir = std::env::args().nth(1).expect("usage: write_test_documents <output directory>");
    std::fs::create_dir_all(&dir).expect("create the output directory");
    for &(name, sections) in common::VARIANTS {
        let bytes = common::document(sections).encode().expect("the test document is consistent");
        let path = std::path::Path::new(&dir).join(format!("{name}.msnap"));
        std::fs::write(&path, bytes).expect("write the snapshot");
        println!("{}", path.display());
    }
}
