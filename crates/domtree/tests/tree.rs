//! The DOM tree on its own: build, mutate, query and serialise a document with nothing above it, and the text-control path.
use domtree::{Document, NodeKind, ShadowRootMode};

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

/// `.foo-*` matches an element with a class name such as `foo-bar`, among several class names too. The separator is the
/// whole run of hyphens and something has to follow it: `foo`, `foo-`, `foo--` and `foo--bar` do not match.
#[test]
fn class_prefix_selector_matches_the_start_of_a_class_name() {
    let (doc, root) = page();
    for class in ["foo-bar", "baz foo-b", "foo", "xfoo-y", "FOO-upper", "foo--", "foo-", "foo--bar"] {
        let e = doc.create_element("p").unwrap();
        e.set_attribute("class", class).unwrap();
        root.append_child(&e).unwrap();
    }
    // foo-bar and "baz foo-b"; the class names are case-sensitive in a document in standards mode
    assert_eq!(root.query_selector_all_count(".foo-*").unwrap(), 2);
    assert_eq!(root.query_selector_all_count(".foo--*").unwrap(), 1);
    assert_eq!(root.query_selector_all_count("p:not(.foo-*)").unwrap(), 6);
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

#[test]
fn query_selector_all_returns_the_elements_in_document_order() {
    let (doc, root) = page();
    for (name, class) in [("p", "x"), ("i", "y"), ("b", "x")] {
        let e = doc.create_element(name).unwrap();
        e.set_attribute("class", class).unwrap();
        root.append_child(&e).unwrap();
    }
    let names = |selectors: &str| root.query_selector_all(selectors).unwrap().iter().map(|e| e.node_name()).collect::<Vec<_>>();
    assert_eq!(names(".x"), ["P", "B"]);
    assert_eq!(names("b, p, i"), ["P", "I", "B"]);
    assert!(names(".z").is_empty());
    assert_eq!(root.query_selector_all("p[").unwrap_err().0, 12);
    // A text node has no elements under it.
    assert_eq!(doc.create_text("x").query_selector_all("p").unwrap_err().0, -1);
    // The list is a snapshot: removing an element leaves the handles as they are.
    let all = root.query_selector_all("*").unwrap();
    root.remove_child(&all[0]).unwrap();
    assert_eq!(all.len(), 3);
    assert_eq!(names("*"), ["I", "B"]);
}

/// The document keeps the result of a simple selector to answer the same question again. The result must not keep the
/// document.
#[test]
fn a_searched_document_is_freed() {
    let (doc, root) = page();
    root.append_child(&doc.create_element("p").unwrap()).unwrap();
    let weak = doc.downgrade();
    assert_eq!(doc.node().query_selector_all_count("p").unwrap(), 1);
    let found = root.query_selector_all("p").unwrap();
    assert_eq!(doc.node().query_selector_all("#root").unwrap().len(), 1);
    drop((doc, root));
    // A node keeps its document.
    assert!(weak.is_alive());
    drop(found);
    assert!(!weak.is_alive());
}

#[test]
fn shadow_roots() {
    let (doc, root) = page();
    assert!(root.shadow_root().is_none());
    let shadow = root.attach_shadow(ShadowRootMode::Open).unwrap();
    let inner = doc.create_element("p").unwrap();
    shadow.append_child(&inner).unwrap();
    assert_eq!(shadow.kind(), NodeKind::Other(11));
    assert_eq!(root.shadow_root().unwrap().serialize_children(), "<p></p>");
    // The document's selectors do not see into the shadow tree; the tree's own do.
    assert_eq!(doc.node().query_selector_all_count("p").unwrap(), 0);
    assert_eq!(shadow.query_selector_all_count("p").unwrap(), 1);
    assert!(inner.matches(":host > p").unwrap());
    // One element, one shadow root; and not every element can have one: NotSupportedError.
    assert_eq!(root.attach_shadow(ShadowRootMode::Open).unwrap_err().0, 9);
    let link = doc.create_element("a").unwrap();
    assert_eq!(link.attach_shadow(ShadowRootMode::Open).unwrap_err().0, 9);
    let closed = doc.create_element("div").unwrap();
    closed.attach_shadow(ShadowRootMode::Closed).unwrap();
    assert!(closed.shadow_root().is_some());
    // The engine's own shadow tree is not the page's.
    let area = doc.create_textarea();
    area.set_inner_text_value("text");
    assert!(area.shadow_root().is_none());
}

/// `:has-slotted` matches a slot that nodes are assigned to.
#[test]
fn has_slotted_matches_a_slot_with_assigned_nodes() {
    let (doc, host) = page();
    let shadow = host.attach_shadow(ShadowRootMode::Open).unwrap();
    let slot = doc.create_element("slot").unwrap();
    shadow.append_child(&slot).unwrap();
    assert!(!slot.matches(":has-slotted").unwrap());
    host.append_child(&doc.create_element("i").unwrap()).unwrap();
    assert!(slot.matches(":has-slotted").unwrap());
    assert!(slot.matches(":has-slotted(i)").unwrap());
    assert!(!slot.matches(":has-slotted(b)").unwrap());
}

/// A language tag has subtags of at most eight characters: `:lang()` does not match what is not a language tag.
#[test]
fn lang_does_not_match_an_overlong_subtag() {
    let (doc, root) = page();
    for lang in ["en", "en-overlongsubtag"] {
        let e = doc.create_element("p").unwrap();
        e.set_attribute("lang", lang).unwrap();
        root.append_child(&e).unwrap();
    }
    assert_eq!(root.query_selector_all_count(":lang(en)").unwrap(), 1);
}

/// A slot has the direction of what it is in, and `dir=auto` on a slot looks at the nodes assigned to it, through every shadow
/// tree on the way.
#[test]
fn direction_goes_through_slots() {
    let (doc, host) = page();
    host.set_attribute("dir", "rtl").unwrap();
    let shadow = host.attach_shadow(ShadowRootMode::Open).unwrap();
    let element = |name: &str| doc.create_element(name).unwrap();
    let (outer, middle, wrapper, slot) = (element("div"), element("div"), element("div"), element("slot"));
    shadow.append_child(&outer).unwrap();
    outer.append_child(&middle).unwrap();
    middle.append_child(&wrapper).unwrap();
    wrapper.append_child(&slot).unwrap();
    assert!(slot.matches(":dir(rtl)").unwrap());

    // `outer` and `middle` show their children through slots of their own, which find `slot` inside what is assigned to them,
    // and take the direction of its host.
    let auto_slot = |of: &domtree::Node| {
        let auto_slot = element("slot");
        auto_slot.set_attribute("dir", "auto").unwrap();
        of.attach_shadow(ShadowRootMode::Open).unwrap().append_child(&auto_slot).unwrap();
        auto_slot
    };
    let (slot_of_outer, slot_of_middle) = (auto_slot(&outer), auto_slot(&middle));
    assert!(slot_of_outer.matches(":dir(rtl)").unwrap());
    assert!(slot_of_middle.matches(":dir(rtl)").unwrap());

    // Without it nothing says rtl any more, in either of them.
    wrapper.remove_child(&slot).unwrap();
    assert!(slot_of_middle.matches(":dir(ltr)").unwrap());
    assert!(slot_of_outer.matches(":dir(ltr)").unwrap());
}
