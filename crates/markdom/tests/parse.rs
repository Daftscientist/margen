//! The HTML tree builder and the XML parser on their own, populating a domtree Document.
use domtree::Document;
use markdom::{declared_encoding, parse_html_bytes, parse_html_document, set_inner_html, XmlDocument};

#[test]
fn html_document_gets_its_implied_structure() {
    let doc = Document::new("http://example.test/");
    parse_html_document(&doc, "<!doctype html><title>t</title><p class=a>Hi<p>there").unwrap();
    let root = doc.node();
    assert_eq!(root.query_selector("html > head > title").unwrap().unwrap().text_content(), "t");
    let body = root.query_selector("html > body").unwrap().unwrap();
    // the second <p> closes the first (tree construction), the unclosed one is closed at the end of input
    assert_eq!(body.serialize_children(), "<p class=\"a\">Hi</p><p>there</p>");
    assert_eq!(root.query_selector_all_count("p").unwrap(), 2);
}

#[test]
fn html_error_recovery_follows_the_standard() {
    let doc = Document::new("http://example.test/");
    parse_html_document(&doc, "<!doctype html><table><tr><td>a<td>b</table><b><i>x</b>y</i>").unwrap();
    let body = doc.node().query_selector("body").unwrap().unwrap();
    // table sections are implied; misnested formatting elements are reconstructed by the adoption agency algorithm
    assert_eq!(body.serialize_children(), "<table><tbody><tr><td>a</td><td>b</td></tr></tbody></table><b><i>x</i></b><i>y</i>");
}

#[test]
fn inner_html_uses_the_context_element() {
    let doc = Document::new("http://example.test/");
    parse_html_document(&doc, "<!doctype html><body><div id=d></div><table id=t></table>").unwrap();
    let div = doc.node().query_selector("#d").unwrap().unwrap();
    set_inner_html(&div, "<p>a</p>b<!--c-->").unwrap();
    assert_eq!(div.serialize_children(), "<p>a</p>b<!--c-->");
    // in a table context a text/cell fragment is parsed with the table insertion modes
    let table = doc.node().query_selector("#t").unwrap().unwrap();
    set_inner_html(&table, "<tr><td>x</td></tr>").unwrap();
    assert_eq!(table.serialize_children(), "<tbody><tr><td>x</td></tr></tbody>");
    // replacing the content drops the old children
    set_inner_html(&div, "").unwrap();
    assert!(div.first_child().is_none());
}

#[test]
fn character_references_and_raw_text() {
    let doc = Document::new("http://example.test/");
    parse_html_document(&doc, "<!doctype html><body><p>&lt;&amp;&eacute;&#x41;</p><script>if (a < b) {}</script><textarea>&lt;x&gt;</textarea>").unwrap();
    let root = doc.node();
    assert_eq!(root.query_selector("p").unwrap().unwrap().text_content(), "<&éA");
    assert_eq!(root.query_selector("script").unwrap().unwrap().text_content(), "if (a < b) {}");
    assert_eq!(root.query_selector("textarea").unwrap().unwrap().text_content(), "<x>");
}

#[test]
fn xml_documents_keep_case_and_namespaces() {
    let xml = XmlDocument::new("http://example.test/a.xml", false);
    xml.parse("<Root xmlns:x=\"urn:x\"><Item x:id=\"1\">text</Item><Empty/></Root>").unwrap();
    let root = xml.node();
    let item = root.query_selector("Item").unwrap().unwrap();
    assert_eq!(item.text_content(), "text");
    assert_eq!(item.node_name(), "Item");
    assert_eq!(root.serialize_children(), "<Root xmlns:x=\"urn:x\"><Item x:id=\"1\">text</Item><Empty/></Root>");
}

#[test]
fn xhtml_documents_are_namespaced_html() {
    let xml = XmlDocument::new("http://example.test/a.xhtml", true);
    xml.parse("<html xmlns=\"http://www.w3.org/1999/xhtml\"><body><p>a<br/>b</p></body></html>").unwrap();
    let p = xml.node().query_selector("p").unwrap().unwrap();
    // An XML document serializes the children of an element with no namespace in scope (the XML serialization of the DOM Parsing
    // standard starts from a null context namespace, and WebKit's innerHTML does the same), so the XHTML child declares its namespace.
    assert_eq!(p.serialize_children(), "a<br xmlns=\"http://www.w3.org/1999/xhtml\" />b");
}

#[test]
fn inner_html_of_an_element_made_by_create_element_works_for_template() {
    // create_element must make the class WebCore's code casts an element of that name to: a plain HTMLElement named "template"
    // made innerHTML read past the end of the object (found by the html_document fuzz target, docs/FUZZING.md).
    let doc = Document::new("http://example.test/");
    for name in ["template", "select", "textarea", "script", "style", "title", "table", "tr", "td"] {
        let element = doc.create_element(name).unwrap();
        set_inner_html(&element, "<p>x</p><td>y").unwrap();
        let _ = element.serialize_children();
    }
}

#[test]
fn bytes_are_decoded_with_the_encoding_a_browser_would_find() {
    let parse = |bytes: &[u8], transport: Option<&str>| {
        let doc = Document::new("http://example.test/");
        let encoding = parse_html_bytes(&doc, bytes, transport).unwrap();
        (encoding, doc.node().query_selector("body").unwrap().unwrap().text_content())
    };
    let case = |encoding: &str, text: &str| (encoding.to_string(), text.to_string());
    // Nothing says what it is.
    assert_eq!(parse(b"caf\xe9", None), case("windows-1252", "caf\u{e9}"));
    // The document says it.
    assert_eq!(parse(b"<meta charset=utf-8>caf\xc3\xa9", None), case("UTF-8", "caf\u{e9}"));
    assert_eq!(parse(b"<meta http-equiv=content-type content='text/html; charset=shift_jis'>\x83\x65", None), case("Shift_JIS", "\u{30c6}"));
    // The transport is stronger than the document, and a label that does not exist says nothing.
    assert_eq!(parse(b"<meta charset=utf-8>caf\xe9", Some("latin1")), case("windows-1252", "caf\u{e9}"));
    assert_eq!(parse(b"<meta charset=utf-8>caf\xc3\xa9", Some("no-such-encoding")), case("UTF-8", "caf\u{e9}"));
    // A byte order mark is stronger than both, and is not text.
    assert_eq!(parse(b"\xef\xbb\xbfcaf\xc3\xa9", Some("latin1")), case("UTF-8", "caf\u{e9}"));
    assert_eq!(parse(b"\xff\xfeh\0i\0", None), case("UTF-16LE", "hi"));
    // Bytes that are wrong in the encoding.
    assert_eq!(parse(b"a\xffb", Some("utf-8")), case("UTF-8", "a\u{fffd}b"));
}

#[test]
fn declared_encoding_reads_the_first_kilobyte() {
    assert_eq!(declared_encoding(b"<!doctype html><meta charset=' UTF8 '>").as_deref(), Some("UTF-8"));
    assert_eq!(declared_encoding(b"<p>charset=utf-8"), None);
    let late = [" ".repeat(1024).as_bytes(), b"<meta charset=utf-8>"].concat();
    assert_eq!(declared_encoding(&late), None);
}

/// The document's title is reported later, by a task. The task must not keep the document alive when nothing runs it.
#[test]
fn a_document_with_a_title_is_freed() {
    let doc = Document::new("http://example.test/");
    parse_html_document(&doc, "<!doctype html><title>One</title><p>Hi").unwrap();
    let title = doc.node().query_selector("title").unwrap().unwrap();
    title.set_text_content("Two").unwrap();
    let weak = doc.downgrade();
    drop(doc);
    // A node keeps its document.
    assert!(weak.is_alive());
    drop(title);
    assert!(!weak.is_alive());
}

#[test]
fn a_document_has_the_form_controls_of_a_browser() {
    // The settings of every document are in SettingsProfile.cpp of the cssparse crate. An input whose type is off is a text
    // input, which has no range.
    let doc = Document::new("http://example.test/");
    markdom::parse_html_document(
        &doc,
        "<!DOCTYPE html><input id=date type=date min=2026-02-01 value=2026-01-01><input id=time type=time min=10:00 value=09:00>\
         <input id=week type=week min=2026-W10 value=2026-W09><input id=month type=month min=2026-02 value=2026-01>\
         <input id=local type=datetime-local min=2026-02-01T00:00 value=2026-01-01T00:00><input id=text min=5 value=4>",
    )
    .unwrap();
    let out_of_range = |id: &str| doc.node().query_selector(&format!("#{id}:out-of-range")).unwrap().is_some();
    for id in ["date", "time", "week", "month", "local"] {
        assert!(out_of_range(id), "{id}");
    }
    assert!(!out_of_range("text"));
}
