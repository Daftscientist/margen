mod common;
use common::*;

#[test]
fn test_document_is_consistent() {
    for &(name, sections) in VARIANTS {
        let s = document(sections);
        s.validate().unwrap_or_else(|e| panic!("{name}: {e}"));
    }
}
