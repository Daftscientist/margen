//! The XML and XHTML parser (`markdom::XmlDocument`): hostile markup must produce a document, possibly an error
//! document, never a crash. The first input byte selects XML or XHTML.
#![no_main]

use libfuzzer_sys::fuzz_target;

fuzz_target!(|data: &[u8]| {
    let Some((&mode, rest)) = data.split_first() else { return };
    let doc = markdom::XmlDocument::new("http://fuzz.test/", mode & 1 == 1);
    if doc.parse(&margen_fuzz::text(rest)).is_ok() {
        let _ = doc.node().serialize_children();
    }
});
