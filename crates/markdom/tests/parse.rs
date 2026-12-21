//! The HTML tree builder and the XML parser on their own, populating a domtree Document.
use domtree::Document;
use markdom::{parse_html_document, set_inner_html, XmlDocument};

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
