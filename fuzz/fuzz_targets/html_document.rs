//! The HTML tree builder (`markdom`): a whole document, then the same text as a fragment inside several context
//! elements (`innerHTML`), then the serialization of what was built. The first NUL byte of the input, if any,
//! separates the document from the fragment, so that each can be mutated apart.
#![no_main]

use domtree::Document;
use libfuzzer_sys::fuzz_target;

/// A page that holds, parsed by the HTML parser, one of each context element the fragment algorithm treats differently
/// (raw text, tables, templates, selects, foreign content). The elements come from the parser and not from
/// `Document::create_element` so that each is the class WebCore's code expects for its name; see docs/FUZZING.md,
/// "Open findings", for what `create_element("template")` does.
const CONTEXT_PAGE: &str = "<!DOCTYPE html><html><body><div id=c0></div><table id=c1><tr id=c2><td id=c3></td></tr></table>\
<select id=c4></select><template id=c5></template><textarea id=c6></textarea><script id=c7></script><style id=c8></style>\
<title id=c9></title><svg id=c10></svg><math id=c11></math><noscript id=c12></noscript><span id=c13></span><plaintext id=c14>";
const CONTEXTS: usize = 15;

fuzz_target!(|data: &[u8]| {
    let (document_text, fragment_text) = margen_fuzz::split_nul(data);
    let fragment_text = fragment_text.unwrap_or_else(|| document_text.clone());

    let doc = Document::new("http://fuzz.test/");
    if markdom::parse_html_document(&doc, &document_text).is_ok() {
        // Serializing walks the whole tree the parser built, which finds trees that are not well formed.
        let _ = doc.node().serialize_children();
    }

    // The context is chosen from the content, so that it is stable for one input.
    let pick = fragment_text.bytes().fold(0usize, |h, b| h.wrapping_mul(31).wrapping_add(b as usize)) % CONTEXTS;
    let contexts = Document::new("http://fuzz.test/");
    if markdom::parse_html_document(&contexts, CONTEXT_PAGE).is_ok() {
        for index in [pick, 0] {
            if let Ok(Some(element)) = contexts.node().query_selector(&format!("#c{index}")) {
                if markdom::set_inner_html(&element, &fragment_text).is_ok() {
                    let _ = element.serialize_children();
                    let _ = element.text_content();
                }
            }
        }
    }
    drop(doc);
    drop(contexts);
    margen_fuzz::settle();
});
