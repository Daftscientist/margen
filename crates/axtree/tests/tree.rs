//! The accessibility tree of documents that no page shows, through the crate's Rust interface.
//!
//! Nothing here lays the document out, because layout is in no crate below this one. So bounds are not tested here but on
//! the whole engine, in native/Source/Margen/axtree_plumbing.cpp.

use axtree::{AccessibilityTree, BuildError, Object, State};
use domtree::{Document, Node};
use rendertree::RenderTree;

/// A document with its render tree and accessibility tree.
struct Page {
    // Dropped in this order: the accessibility tree describes the render tree.
    tree: AccessibilityTree,
    render: RenderTree,
    document: Document,
}

impl Page {
    fn new(html: &str) -> Page {
        let document = document(html);
        let render = RenderTree::build(&document).unwrap();
        let tree = AccessibilityTree::build(&document).unwrap();
        Page { tree, render, document }
    }

    fn node(&self, selector: &str) -> Node {
        self.document.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no {selector}"))
    }

    fn object(&self, selector: &str) -> Object {
        self.tree.object(&self.node(selector)).unwrap_or_else(|| panic!("{selector} has no object"))
    }

    fn update(&self) {
        self.render.update();
        self.tree.update();
    }
}

fn document(html: &str) -> Document {
    let document = Document::new("http://example.test/");
    cssstyle::set_viewport(&document, 800, 600);
    markdom::parse_html_document(&document, html).unwrap();
    document
}

/// The states of an object, without those that every visible, enabled element has.
fn states(object: &Object) -> Vec<State> {
    let common = [State::Enabled, State::Sensitive, State::Visible, State::Showing, State::Focusable, State::SelectableText];
    object.states().iter().filter(|state| !common.contains(state)).collect()
}

#[test]
fn what_a_tree_is_built_from() {
    let document = document("<!DOCTYPE html><p>One");
    assert_eq!(AccessibilityTree::build(&document).err(), Some(BuildError::NoRenderTree));

    let _render = RenderTree::build(&document).unwrap();
    let tree = AccessibilityTree::build(&document).unwrap();
    assert_eq!(AccessibilityTree::build(&document).err(), Some(BuildError::HasTree));

    // Once the first tree is gone the document can have another. Objects of the first one say that they are gone.
    let root = tree.root().unwrap();
    assert!(root.exists());
    drop(tree);
    assert!(!root.exists());
    assert_eq!((root.role(), root.kind(), root.children().len()), (String::new(), String::new(), 0));
    assert!(root.node().is_none() && root.parent().is_none() && root.bounds().is_none());
    AccessibilityTree::build(&document).unwrap();
}

#[test]
fn roles_names_and_descriptions() {
    let page = Page::new(
        r#"<!DOCTYPE html><title>Shop</title>
        <nav aria-label="Main"><a href="/">Home</a></nav>
        <main><h2>Fruit</h2><p>Fresh <b>today</b></p>
        <ul><li>Apple</li><li>Pear</li></ul>
        <img id="pear" alt="A pear" width="10" height="10"><img id="line" alt="" width="10" height="10">
        <button title="Puts it in the basket">Buy</button>
        <label for="count">Count</label><input id="count" type="number" value="3">
        <div role="tab" aria-labelledby="part-1 part-2">x</div><i id="part-1">First</i><i id="part-2">second</i></main>"#,
    );
    let expect = |selector: &str, role: &str, name: &str| {
        let object = page.object(selector);
        assert_eq!((object.role().as_str(), object.name().as_str()), (role, name), "{selector}");
    };
    expect("nav", "navigation", "Main");
    expect("a", "link", "Home");
    expect("main", "main", "");
    expect("h2", "heading", "Fruit");
    expect("ul", "list", "");
    expect("li", "listitem", "Apple");
    expect("#pear", "image", "A pear");
    expect("button", "button", "Buy");
    expect("#count", "textbox", "Count");
    expect("[role=tab]", "tab", "First second");

    assert_eq!(page.object("h2").heading_level(), Some(2));
    assert_eq!(page.object("a").heading_level(), None);
    assert_eq!(page.object("button").description(), "Puts it in the basket");
    assert_eq!((page.object("#count").value().as_str(), page.object("#count").text().as_str()), ("3", "3"));
    assert_eq!((page.object("p").name().as_str(), page.object("p").text().as_str()), ("", "Fresh today"));

    let root = page.tree.root().unwrap();
    assert_eq!((root.kind().as_str(), root.name().as_str()), ("WebArea", "Shop"));
}

#[test]
fn what_has_no_object() {
    let page = Page::new(
        r#"<!DOCTYPE html><button id="shown">a</button><button id="hidden" hidden>b</button>
        <button id="silent" aria-hidden="true">c</button><img id="decoration" alt="" width="10" height="10">"#,
    );
    assert!(page.tree.object(&page.node("#shown")).is_some());
    for selector in ["#hidden", "#silent", "#decoration"] {
        assert!(page.tree.object(&page.node(selector)).is_none(), "{selector}");
    }
}

#[test]
fn walking_the_tree() {
    let page = Page::new("<!DOCTYPE html><title>T</title><main><h1>Title</h1><ul><li>a<li>b</ul><button style='display: block'>Go</button></main>");
    assert_eq!(
        page.tree.outline(),
        "WebArea \"T\"\n  LandmarkMain\n    Heading \"Title\"\n    List\n      ListItem \"a\"\n        ListMarker\n      \
         ListItem \"b\"\n        ListMarker\n    Button \"Go\"\n"
    );

    let main = page.object("main");
    let children = main.children();
    assert_eq!(children.iter().map(Object::role).collect::<Vec<_>>(), ["heading", "list", "button"]);
    assert_eq!(children[2], page.object("button"));
    assert_ne!(children[0], children[1]);
    assert_eq!(children[1].parent().unwrap(), main);
    assert_eq!(children[0].node().unwrap().text_content(), "Title");
    assert_eq!(main.parent().unwrap(), page.tree.root().unwrap());
    assert!(page.tree.root().unwrap().parent().is_none());

    // The marker of a list item stands for no node.
    let marker = &page.object("li").children()[0];
    assert_eq!(marker.kind(), "ListMarker");
    assert!(marker.node().is_none());
}

#[test]
fn states_of_controls() {
    let page = Page::new(
        r#"<!DOCTYPE html><input id="on" type="checkbox" checked><input id="off" type="checkbox">
        <div id="mixed" role="checkbox" aria-checked="mixed">m</div><button id="pressed" aria-pressed="true">p</button>
        <button id="closed" aria-expanded="false">c</button><button id="open" aria-expanded="true">o</button>
        <button id="menu" aria-haspopup="menu">m</button><button id="dead" disabled>d</button>
        <input id="fixed" readonly><input id="needed" required><textarea></textarea>
        <input id="range" type="range" min="1" max="5" value="2">"#,
    );
    let of = |selector: &str| states(&page.object(selector));
    assert_eq!(of("#on"), [State::Checkable, State::Checked]);
    assert_eq!(of("#off"), [State::Checkable]);
    assert_eq!(of("#mixed"), [State::Checkable, State::Indeterminate]);
    assert_eq!(of("#pressed"), [State::Pressed]);
    assert_eq!(of("#closed"), [State::Expandable]);
    assert_eq!(of("#open"), [State::Expandable, State::Expanded]);
    assert_eq!(of("#menu"), [State::HasPopup]);
    assert_eq!(of("#fixed"), [State::ReadOnly, State::SingleLine]);
    assert_eq!(of("#needed"), [State::Editable, State::Required, State::SingleLine, State::InvalidEntry]);
    assert_eq!(of("textarea"), [State::Editable, State::MultiLine]);

    let dead = page.object("#dead").states();
    assert!(!dead.contains(State::Enabled) && !dead.contains(State::Focusable));
    assert!(page.object("#on").states().contains(State::Enabled));

    let range = page.object("#range").range().unwrap();
    assert_eq!((range.current, range.minimum, range.maximum), (2.0, 1.0, 5.0));
    assert_eq!(page.object("#on").range(), None);
}

#[test]
fn the_tree_follows_the_document() {
    let page = Page::new(
        r#"<!DOCTYPE html><style>button, a { display: block }</style><main><h1>One</h1><button id="gone">Gone</button><button id="toggle" aria-pressed="false">t</button>
        <div id="later" hidden role="note" aria-label="Later">x</div></main>"#,
    );
    let roles = || page.object("main").children().iter().map(Object::role).collect::<Vec<_>>();
    assert_eq!(roles(), ["heading", "button", "button"]);
    let (title, gone) = (page.object("h1"), page.object("#gone"));

    // Text, an attribute, a removed element, one that appears and a new one.
    page.node("h1").set_text_content("Two").unwrap();
    page.node("#toggle").set_attribute("aria-pressed", "true").unwrap();
    page.node("main").remove_child(&page.node("#gone")).unwrap();
    page.node("#later").remove_attribute("hidden").unwrap();
    let link = page.document.create_element("a").unwrap();
    link.set_attribute("href", "/more").unwrap();
    link.set_text_content("More").unwrap();
    page.node("main").append_child(&link).unwrap();
    page.update();

    assert_eq!(roles(), ["heading", "button", "note", "link"]);
    assert_eq!((title.name().as_str(), title == page.object("h1")), ("Two", true));
    assert!(!gone.exists());
    assert!(page.object("#toggle").states().contains(State::Pressed));
    assert_eq!(page.object("#later").name(), "Later");
    assert_eq!(page.object("a").name(), "More");

    // Hidden from assistive technology, and back.
    page.node("#later").set_attribute("aria-hidden", "true").unwrap();
    page.update();
    assert_eq!(roles(), ["heading", "button", "link"]);
    page.node("#later").remove_attribute("aria-hidden").unwrap();
    page.update();
    assert_eq!(roles(), ["heading", "button", "note", "link"]);

    // A role given later makes another kind of object of the same element.
    page.node("#toggle").set_attribute("role", "switch").unwrap();
    page.update();
    assert_eq!(page.object("#toggle").role(), "switch");
}

/// The page and the tree of the test on the whole engine, where the page is laid out
/// (native/Source/Margen/axtree_plumbing.cpp). Without a layout only the text of the list markers is missing.
#[test]
fn the_tree_a_layout_gives() {
    let page = Page::new(
        r#"<!doctype html><title>Shop</title>
      <nav aria-label="Main"><a id="home" href="/">Home</a></nav>
      <main><h1 id="title">Fruit</h1><p id="text">Fresh <b>today</b></p>
      <ul id="list"><li>Apple</li><li>Pear</li></ul>
      <img id="picture" alt="A pear" width="10" height="10"><img alt="" width="10" height="10">
      <button id="buy" title="Puts it in the basket">Buy</button>
      <label for="count">Count</label><input id="count" type="number" value="3">
      <div id="hidden" hidden>Not shown</div><div id="silent" aria-hidden="true">Not said</div>
      <table id="table"><tr><th>Kind</th></tr><tr><td>Conference</td></tr></table></main>"#,
    );
    let expected = r#"WebArea "Shop"
  LandmarkNavigation "Main"
    Link "Home"
  LandmarkMain
    Heading "Fruit"
    Paragraph
    List
      ListItem "Apple"
        ListMarker
      ListItem "Pear"
        ListMarker
    TextGroup
      Image "A pear"
      Button "Buy"
      Label
      TextField "Count"
        SpinButtonPart
        SpinButtonPart
    Table
      Row
        Cell
      Row
        Cell
"#;
    assert_eq!(page.tree.outline(), expected);

    // The halves of the number field's spin button have no node, and are in the tree while the field is.
    let field = page.object("#count");
    let halves = field.children();
    assert_eq!(halves.len(), 2);
    for half in &halves {
        assert!(half.exists() && half.node().is_none());
        assert_eq!(half.parent().unwrap(), field);
    }
    page.node("#count").set_attribute("hidden", "").unwrap();
    page.update();
    assert!(!field.exists() && halves.iter().all(|half| !half.exists()));
}

/// A block of text is an object, and one that shows nothing is not. A browser asks the lines of the block; without a layout
/// there are none.
#[test]
fn blocks_of_text() {
    let page = Page::new(
        r#"<!DOCTYPE html><p>Fresh <b>today</b></p><div id="plain">Plain</div><div id="inside"><i><b>x</b></i></div>
        <div id="empty"></div><div id="spaces"> <i> </i> </div><pre id="kept">  </pre>
        <div id="break"><br></div><div id="picture"><img alt="A pear" src="pear.png"></div>
        <img id="bare" src="pear.png">"#,
    );
    assert_eq!(page.object("p").role(), "paragraph");
    for (selector, text) in [("p", "Fresh today"), ("#plain", "Plain"), ("#inside", "x")] {
        assert_eq!(page.object(selector).text(), text);
    }
    assert_eq!(page.object("#picture").children(), [page.object("#picture img")]);
    assert_eq!(page.object("#bare").kind(), "Image");
    for selector in ["#kept", "#break"] {
        assert!(page.object(selector).exists(), "{selector}");
    }
    for selector in ["#empty", "#spaces"] {
        assert!(page.tree.object(&page.node(selector)).is_none(), "{selector}");
    }

    page.node("#empty").set_text_content("Not any more").unwrap();
    page.node("#plain").set_text_content("").unwrap();
    page.update();
    assert_eq!(page.object("#empty").text(), "Not any more");
    assert!(page.tree.object(&page.node("#plain")).is_none());
    // The updated tree is the one that a new document with this content gets.
    let fresh = Page::new(&format!("<!DOCTYPE html>{}", page.node("body").serialize_children()));
    assert_eq!(page.tree.outline(), fresh.tree.outline());
}

/// An element that is hidden leaves the tree, and its object is back when it is shown again.
#[test]
fn hidden_and_shown() {
    let page = Page::new(r#"<!DOCTYPE html><main><h1>One</h1><p id="text">Some <b>text</b></p></main>"#);
    let whole = page.tree.outline();
    let (title, text) = (page.object("h1"), page.object("#text"));

    page.node("h1").set_attribute("hidden", "").unwrap();
    page.node("#text").set_attribute("style", "visibility: hidden").unwrap();
    page.update();
    assert!(!title.exists() && !text.exists());
    assert_eq!((title.role(), title.node().is_none()), (String::new(), true));
    assert!(page.object("main").children().is_empty());

    page.node("h1").remove_attribute("hidden").unwrap();
    page.node("#text").remove_attribute("style").unwrap();
    page.update();
    assert_eq!((title.role().as_str(), title.name().as_str()), ("heading", "One"));
    assert_eq!(text.text(), "Some text");
    assert_eq!(page.tree.outline(), whole);
}

/// A document can get a new render tree while it has an accessibility tree, which then describes the new one.
#[test]
fn a_new_render_tree() {
    let document = document("<!DOCTYPE html><title>T</title><main><h1>One</h1><p>Text</p><ul><li>a</ul></main>");
    let render = RenderTree::build(&document).unwrap();
    let tree = AccessibilityTree::build(&document).unwrap();
    let whole = tree.outline();
    drop(render);
    let _render = RenderTree::build(&document).unwrap();
    tree.update();
    assert_eq!(tree.outline(), whole);
}

/// What a field holds is read from the field, so it is new even without an update.
#[test]
fn the_value_of_a_field() {
    let page = Page::new(r#"<!DOCTYPE html><input value="one"><input id="level" type="range" min="0" max="10" value="4">"#);
    assert_eq!(page.object("input").value(), "one");
    page.node("input").set_attribute("value", "two").unwrap();
    page.node("#level").set_attribute("value", "9").unwrap();
    page.update();
    assert_eq!(page.object("input").value(), "two");
    assert_eq!(page.object("#level").range().unwrap().current, 9.0);
}

/// Nothing says in which order the two trees are dropped. Objects of what is no longer displayed are gone.
#[test]
fn the_render_tree_goes_first() {
    let document = document("<!DOCTYPE html><title>T</title><main><button>b</button></main>");
    let render = RenderTree::build(&document).unwrap();
    let tree = AccessibilityTree::build(&document).unwrap();
    let button = tree.object(&document.node().query_selector("button").unwrap().unwrap()).unwrap();
    drop(render);
    assert!(!button.exists());
    assert_eq!((button.name(), button.children().len()), (String::new(), 0));
    tree.update();
    assert!(tree.root().is_none());
    assert_eq!(tree.outline(), "");
    drop(tree);

    // The document can start over.
    let _render = RenderTree::build(&document).unwrap();
    assert_eq!(AccessibilityTree::build(&document).unwrap().outline(), "WebArea \"T\"\n  LandmarkMain\n    Button \"b\"\n");
}

/// The tree keeps the document alive, and objects keep themselves.
#[test]
fn the_document_goes_first() {
    let document = document("<!DOCTYPE html><h1>Title</h1>");
    let render = RenderTree::build(&document).unwrap();
    let tree = AccessibilityTree::build(&document).unwrap();
    let title = tree.root().unwrap().children().remove(0);
    drop(document);
    assert_eq!(title.name(), "Title");
    drop(tree);
    drop(render);
    assert!(!title.exists());
}

/// Bounds come from layout. Without it the answer is that there are none, not a rectangle of zeros.
#[test]
fn no_bounds_without_layout() {
    let page = Page::new("<!DOCTYPE html><button style='width: 100px; height: 20px'>b</button>");
    assert_eq!(page.object("button").bounds(), None);
}

#[test]
fn from_any_thread() {
    let page = Page::new("<!DOCTYPE html><h1>Title</h1>");
    let name = std::thread::scope(|scope| scope.spawn(|| page.object("h1").name()).join().unwrap());
    assert_eq!(name, "Title");
}
