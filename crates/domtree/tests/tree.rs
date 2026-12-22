//! The DOM tree on its own: build, mutate, query and serialise a document with nothing above it, and the text-control path.
use domtree::{Document, NodeKind};

fn page() -> (Document, domtree::Node) {
    let doc = Document::new("http://example.test/");
    let root = doc.create_element("div").unwrap();
    root.set_attribute("id", "root").unwrap();
    doc.node().append_child(&root).unwrap();
    (doc, root)
}

#[test]
fn builds_and_serialises() {
    let (doc, root) = page();
    let p = doc.create_element("p").unwrap();
    p.set_attribute("class", "a b").unwrap();
    p.append_child(&doc.create_text("a < b & c")).unwrap();
    root.append_child(&p).unwrap();
    assert_eq!(root.serialize_children(), "<p class=\"a b\">a &lt; b &amp; c</p>");
    assert_eq!(root.serialize_node(), "<div id=\"root\"><p class=\"a b\">a &lt; b &amp; c</p></div>");
    assert_eq!(root.text_content(), "a < b & c");
    assert_eq!(p.node_name(), "P");
    assert_eq!(p.kind(), NodeKind::Element);
    assert_eq!(doc.node().kind(), NodeKind::Document);
    assert_eq!(p.parent().unwrap().attribute("id").as_deref(), Some("root"));
}

#[test]
fn mutation_and_identity() {
    let (doc, root) = page();
    let a = doc.create_element("span").unwrap();
    let b = doc.create_element("em").unwrap();
    let c = doc.create_element("b").unwrap();
    root.append_child(&a).unwrap();
    root.insert_before(&b, Some(&a)).unwrap();
    assert_eq!(root.serialize_children(), "<em></em><span></span>");
    root.replace_child(&c, &a).unwrap();
    assert_eq!(root.serialize_children(), "<em></em><b></b>");
    root.remove_child(&b).unwrap();
    assert_eq!(root.serialize_children(), "<b></b>");
    assert!(b.parent().is_none());
    // a node cannot be its own ancestor: HierarchyRequestError (3)
    assert_eq!(c.append_child(&root).unwrap_err().0, 3);
    // removing a node that is not a child: NotFoundError (8)
    assert_eq!(root.remove_child(&a).unwrap_err().0, 8);
    root.set_text_content("replaced").unwrap();
    assert_eq!(root.serialize_children(), "replaced");
    assert!(c.parent().is_none());
    // names with invalid characters: InvalidCharacterError
    assert!(doc.create_element("a b").is_err());
}

#[test]
fn attributes_and_clones() {
    let (doc, root) = page();
    let child = doc.create_element("i").unwrap();
    child.set_attribute("title", "t").unwrap();
    root.append_child(&child).unwrap();
    let shallow = root.clone_node(false).unwrap();
    let deep = root.clone_node(true).unwrap();
    assert_eq!(shallow.serialize_node(), "<div id=\"root\"></div>");
    assert_eq!(deep.serialize_node(), root.serialize_node());
    assert!(deep.parent().is_none());
    child.remove_attribute("title").unwrap();
    assert_eq!(child.attribute("title"), None);
    assert_eq!(deep.first_child().unwrap().attribute("title").as_deref(), Some("t"));
}

#[test]
fn selectors() {
    let (doc, root) = page();
    for (tag, class) in [("p", "x"), ("p", "y"), ("span", "x")] {
        let e = doc.create_element(tag).unwrap();
        e.set_attribute("class", class).unwrap();
        root.append_child(&e).unwrap();
    }
    assert_eq!(root.query_selector_all_count("p").unwrap(), 2);
    assert_eq!(root.query_selector_all_count(".x").unwrap(), 2);
    assert_eq!(root.query_selector_all_count("p.x, span").unwrap(), 2);
    assert_eq!(root.query_selector_all_count("#root > *:nth-child(2)").unwrap(), 1);
    let first = root.query_selector("span.x").unwrap().unwrap();
    assert_eq!(first.node_name(), "SPAN");
    assert!(first.matches("div > span").unwrap());
    assert!(!first.matches("p").unwrap());
    assert!(root.query_selector("p:not(.x)").unwrap().unwrap().matches(".y").unwrap());
    assert!(root.query_selector("em").unwrap().is_none());
    // a syntax error: SyntaxError (12)
    assert_eq!(root.query_selector("p[").unwrap_err().0, 12);
}

/// `.foo-*` matches an element with a class name that starts with `foo-`, among several class names too; a class name
/// that only contains `foo-` or is `foo` itself does not match.
#[test]
fn class_prefix_selector_matches_the_start_of_a_class_name() {
    let (doc, root) = page();
    for class in ["foo-bar", "baz foo-", "foo", "xfoo-y", "FOO-upper", "foo--"] {
        let e = doc.create_element("p").unwrap();
        e.set_attribute("class", class).unwrap();
        root.append_child(&e).unwrap();
    }
    // foo-bar, "baz foo-" and foo--; the class names are case-sensitive in a document in standards mode
    assert_eq!(root.query_selector_all_count(".foo-*").unwrap(), 3);
    assert_eq!(root.query_selector_all_count(".foo--*").unwrap(), 1);
    assert_eq!(root.query_selector_all_count("p:not(.foo-*)").unwrap(), 3);
    assert_eq!(root.query_selector_all_count(":is(.baz-*, .xfoo-*)").unwrap(), 1);
    assert!(root.matches("#root:has(> .foo--*)").unwrap());
    assert!(!root.matches("#root:has(> .zzz-*)").unwrap());
    let first = root.first_child().unwrap();
    assert!(first.matches(".foo-*").unwrap());
    assert!(!first.matches(".fo-*").unwrap());
    // not a class prefix: a descendant combinator followed by *, and a class followed by a bare *
    assert_eq!(root.query_selector_all_count(".foo- *").unwrap(), 0);
    assert_eq!(root.query_selector(".foo*").unwrap_err().0, 12);
}

/// The element that is the root has no parent element: `:nth-last-child(An+B of S)` still has to check the element
/// against S, and with S it does not match an element that S does not select (it used to match the root element).
#[test]
fn nth_last_child_of_applies_to_an_element_without_a_parent_element() {
    let (doc, root) = page();
    assert!(!root.matches(":nth-last-child(1 of .x)").unwrap());
    assert!(!root.matches(":nth-child(1 of .x)").unwrap());
    assert!(root.matches(":nth-last-child(1 of #root)").unwrap());
    assert!(root.matches(":nth-last-child(1 of#root)").unwrap());
    for class in ["x", "y", "x"] {
        let e = doc.create_element("p").unwrap();
        e.set_attribute("class", class).unwrap();
        root.append_child(&e).unwrap();
    }
    // counted from the end among the elements that match .x: the last .x is 1, the first .x is 2
    assert_eq!(root.query_selector_all_count(":nth-last-child(1 of .x)").unwrap(), 1);
    assert_eq!(root.query_selector_all_count(":nth-last-child(2 of .x)").unwrap(), 1);
    assert_eq!(root.query_selector_all_count(":nth-last-child(odd of .y)").unwrap(), 1);
}

/// The text-control path: setInnerTextValue builds the shadow subtree on demand and writes the text, under LayoutDisallowedScope. With
/// assertions enabled (a debug build) its ASSERTs and the scope's state checks run; no object of rendering/ is linked.
#[test]
fn text_control_inner_text() {
    let doc = Document::new("http://example.test/");
    let area = doc.create_textarea();
    area.set_inner_text_value("first");
    area.set_inner_text_value("second");
    area.set_control_value("third");
    assert_eq!(area.control_value().as_deref(), Some("third"));
    let other = doc.create_textarea();
    other.set_inner_text_value("typed");
    other.set_control_value("value");
    assert_eq!(other.control_value().as_deref(), Some("value"));
    let host = doc.create_element("div").unwrap();
    host.append_child(&area).unwrap();
    host.append_child(&other).unwrap();
    doc.node().append_child(&host).unwrap();
    area.set_control_value("in the tree");
    assert_eq!(area.control_value().as_deref(), Some("in the tree"));
}
