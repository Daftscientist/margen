//! What an update costs: a change restyles and rebuilds what it touched, and nothing else. Every check counts.

use domtree::{Document, Node};
use rendertree::{BuildError, RenderKind, RenderTree, Renderer};
use stylecompose::{Composer, Work};

/// A document with an 800x600 viewport.
fn page(html: &str) -> Document {
    let doc = Document::new("http://example.test/");
    cssstyle::set_viewport(&doc, 800, 600);
    markdom::parse_html_document(&doc, &format!("<!DOCTYPE html>{html}")).unwrap();
    doc
}

fn find(doc: &Document, selector: &str) -> Node {
    doc.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no {selector}"))
}

/// One pass that resolved `elements_resolved` styles and made `renderers_created` renderers.
fn work(elements_resolved: u32, renderers_created: u32) -> Work {
    Work { passes: 1, elements_resolved, renderers_created }
}

const ITEMS: usize = 200;

/// A list of 200 items, composed, with the renderer each item got.
struct List {
    doc: Document,
    composer: Composer,
    items: Vec<Node>,
    renderers: Vec<Renderer>,
}

impl List {
    fn new() -> List {
        let mut html = String::from(
            "<style>.tall { height: 9px } .gone { display: none } .noted::before { content: 'x' } \
             .highlight .marked { height: 6px } #items.many > div { height: 3px }</style><div id=items>",
        );
        for i in 0..ITEMS {
            let class = if i % 100 == 5 { " class=marked" } else { "" };
            html += &format!("<div id=item{i}{class}>{i}</div>");
        }
        let doc = page(&html);
        let composer = Composer::attach(&doc).unwrap();
        let items: Vec<Node> = (0..ITEMS).map(|i| find(&doc, &format!("#item{i}"))).collect();
        let renderers = items.iter().map(|item| composer.renderer(item).unwrap()).collect();
        List { doc, composer, items, renderers }
    }

    /// Checks that every item but `changed` still has the renderer it was built with.
    fn check_kept_except(&self, changed: Option<usize>) {
        for (i, item) in self.items.iter().enumerate().filter(|(i, _)| Some(*i) != changed) {
            assert!(self.renderers[i].exists(), "the renderer of item {i} is gone");
            assert_eq!(self.composer.renderer(item).as_ref(), Some(&self.renderers[i]), "item {i} has another renderer");
        }
    }
}

#[test]
fn attaching_builds_everything_and_an_unchanged_document_costs_nothing() {
    let list = List::new();
    let initial = list.composer.initial_work();
    // Every item, and html, head, style, body and #items around them; a renderer for each item and for its text.
    assert!(initial.elements_resolved as usize >= ITEMS + 3, "{initial:?}");
    assert!(initial.renderers_created as usize >= 2 * ITEMS + 3, "{initial:?}");
    assert_eq!(list.composer.update(), Work::default());
    list.check_kept_except(None);
}

#[test]
fn one_changed_element_is_restyled_alone_and_in_place() {
    let list = List::new();
    list.items[70].set_attribute("class", "tall").unwrap();
    assert_eq!(list.composer.update(), work(1, 0));
    assert_eq!(list.renderers[70].style("height").unwrap(), "9px");
    assert_eq!(list.renderers[71].style("height").unwrap(), "auto");
    list.check_kept_except(None);

    // The style attribute is the same.
    list.items[71].set_attribute("style", "height: 4px").unwrap();
    assert_eq!(list.composer.update(), work(1, 0));
    assert_eq!(list.renderers[71].style("height").unwrap(), "4px");
    list.check_kept_except(None);
}

#[test]
fn a_change_no_rule_reads_starts_no_pass() {
    let list = List::new();
    list.items[10].set_attribute("class", "unused-by-any-rule").unwrap();
    list.items[11].set_attribute("data-unused", "1").unwrap();
    assert_eq!(list.composer.update(), Work::default());
    list.check_kept_except(None);
}

#[test]
fn hiding_and_showing_an_element_touches_its_renderers_only() {
    let list = List::new();
    list.items[20].set_attribute("class", "gone").unwrap();
    assert_eq!(list.composer.update(), work(1, 0));
    assert!(!list.renderers[20].exists());
    assert!(list.composer.renderer(&list.items[20]).is_none());
    list.check_kept_except(Some(20));

    // Shown again: a renderer for the element and one for its text.
    list.items[20].remove_attribute("class").unwrap();
    assert_eq!(list.composer.update(), work(1, 2));
    assert_eq!(list.composer.renderer(&list.items[20]).unwrap().children()[0].text().unwrap(), "20");
    list.check_kept_except(Some(20));
}

#[test]
fn a_descendant_selector_restyles_its_matches() {
    let list = List::new();
    let items = find(&list.doc, "#items");
    // `.highlight .marked` can match the two marked items; the class is on their container.
    items.set_attribute("class", "highlight").unwrap();
    let done = list.composer.update();
    assert!((2..=3).contains(&done.elements_resolved), "{done:?}");
    assert_eq!((done.passes, done.renderers_created), (1, 0));
    assert_eq!(list.renderers[5].style("height").unwrap(), "6px");
    assert_eq!(list.renderers[105].style("height").unwrap(), "6px");
    assert_eq!(list.renderers[6].style("height").unwrap(), "auto");
    list.check_kept_except(None);
}

#[test]
fn an_inherited_property_reaches_every_descendant_in_place() {
    let list = List::new();
    find(&list.doc, "#items").set_attribute("style", "color: green").unwrap();
    assert_eq!(list.composer.update(), work(ITEMS as u32 + 1, 0));
    assert_eq!(list.renderers[0].style("color").unwrap(), "rgb(0, 128, 0)");
    list.check_kept_except(None);

    // A property that is not inherited stays on the container.
    find(&list.doc, "#items").set_attribute("style", "color: green; width: 100px").unwrap();
    assert_eq!(list.composer.update(), work(1, 0));
}

#[test]
fn text_changes_in_place_without_resolving_style() {
    let list = List::new();
    let text = list.items[30].first_child().unwrap();
    let renderer = list.composer.renderer(&text).unwrap();
    text.set_text_content("thirty").unwrap();
    let done = list.composer.update();
    assert_eq!((done.elements_resolved, done.renderers_created), (0, 0));
    assert!(renderer.exists());
    assert_eq!(renderer.text().unwrap(), "thirty");
    list.check_kept_except(None);
}

#[test]
fn a_new_element_is_built_and_a_removed_one_goes_at_once() {
    let list = List::new();
    let items = find(&list.doc, "#items");
    let added = list.doc.create_element("div").unwrap();
    added.append_child(&list.doc.create_text("new")).unwrap();
    items.append_child(&added).unwrap();
    // Nothing is built until the update.
    assert!(list.composer.renderer(&added).is_none());
    assert_eq!(list.composer.update(), work(1, 2));
    let renderer = list.composer.renderer(&added).unwrap();
    assert_eq!(renderer.kind(), Some(RenderKind::BlockFlow));
    list.check_kept_except(None);

    // A node that leaves the document takes its renderers with it, before any update.
    items.remove_child(&added).unwrap();
    assert!(!renderer.exists());
    let done = list.composer.update();
    assert_eq!((done.elements_resolved, done.renderers_created), (0, 0));
    list.check_kept_except(None);
}

#[test]
fn generated_content_arrives_and_leaves_with_a_class() {
    let list = List::new();
    list.items[40].set_attribute("class", "noted").unwrap();
    let done = list.composer.update();
    assert_eq!((done.passes, done.elements_resolved), (1, 1));
    let first = &list.renderers[40].children()[0];
    assert_eq!(first.pseudo_element().as_deref(), Some("::before"));
    list.check_kept_except(None);

    list.items[40].set_attribute("class", "").unwrap();
    assert_eq!(list.composer.update(), work(1, 0));
    assert!(!first.exists());
    list.check_kept_except(None);
}

/// A marker sits in the first line of its item, which can be in a box further down. When that box goes, the marker of the
/// item must not go with it.
#[test]
fn a_list_item_keeps_its_marker_when_the_box_around_it_goes() {
    for hide in [false, true] {
        let doc = page("<ul><li><div id=first>one</div><div>two</div></li></ul>");
        let composer = Composer::attach(&doc).unwrap();
        let has_marker = || composer.outline().contains("ListMarker");
        assert!(has_marker());
        let first = find(&doc, "#first");
        if hide {
            first.set_attribute("style", "display:none").unwrap();
        } else {
            first.parent().unwrap().remove_child(&first).unwrap();
        }
        composer.update();
        assert!(has_marker(), "hide={hide}\n{}", composer.outline());
    }
}

#[test]
fn a_space_after_generated_content_is_kept() {
    let doc = page("<style>p::before{content:'x'}</style><p>y</p>");
    let composer = Composer::attach(&doc).unwrap();
    let p = find(&doc, "p");
    p.insert_before(&doc.create_text(" "), p.first_child().as_ref()).unwrap();
    composer.update();
    assert!(composer.outline().contains("Text \" \""), "{}", composer.outline());
}

/// The boxes of a ruby are rebuilt from the styles their elements already have, which includes those of `::before`.
#[test]
fn a_rebuilt_ruby_keeps_its_generated_content() {
    let doc = page("<style>ruby::before{content:'x'}</style><ruby>base<rt id=rt>text</rt></ruby>");
    let composer = Composer::attach(&doc).unwrap();
    assert!(composer.outline().contains("ruby::before"));
    let rt = find(&doc, "#rt");
    rt.parent().unwrap().remove_child(&rt).unwrap();
    composer.update();
    assert!(composer.outline().contains("ruby::before"), "{}", composer.outline());
}

#[test]
fn a_new_style_sheet_restyles_what_its_rules_match() {
    let list = List::new();
    let style = list.doc.create_element("style").unwrap();
    style.append_child(&list.doc.create_text("#item3 { height: 33px }")).unwrap();
    find(&list.doc, "body").append_child(&style).unwrap();
    // The item, and the new <style> element itself.
    assert_eq!(list.composer.update(), work(2, 0));
    assert_eq!(list.renderers[3].style("height").unwrap(), "33px");
    list.check_kept_except(None);
}

/// WebKit compares lists of style sheets, not rules: a sheet whose rules changed restyles the document. No renderer is
/// rebuilt for it.
#[test]
fn a_rule_added_to_a_sheet_restyles_everything_in_place() {
    let list = List::new();
    let sheet = cssstyle::cssom::StyleSheet::of(&find(&list.doc, "style")).unwrap();
    for (add, height) in [(true, "33px"), (false, "auto")] {
        if add {
            sheet.insert_rule("#item3 { height: 33px }", 0).unwrap();
        } else {
            sheet.delete_rule(0).unwrap();
        }
        let done = list.composer.update();
        assert!(done.elements_resolved as usize >= ITEMS, "{done:?}");
        assert_eq!(done.renderers_created, 0);
        assert_eq!(list.renderers[3].style("height").unwrap(), height);
    }
    list.check_kept_except(None);
}

#[test]
fn a_new_viewport_restyles_in_place() {
    let doc = page("<style>p { width: 10vw } @media (max-width: 500px) { p { color: green } }</style><p>x");
    let composer = Composer::attach(&doc).unwrap();
    let p = composer.renderer(&find(&doc, "p")).unwrap();
    assert_eq!(p.style("width").unwrap(), "80px");
    cssstyle::set_viewport(&doc, 400, 300);
    let done = composer.update();
    assert!(done.elements_resolved > 0);
    assert_eq!(done.renderers_created, 0);
    assert!(p.exists());
    assert_eq!(p.style("width").unwrap(), "40px");
    assert_eq!(p.style("color").unwrap(), "rgb(0, 128, 0)");
    assert_eq!(composer.update(), Work::default());
}

#[test]
fn a_document_has_one_tree_and_needs_a_viewport() {
    let doc = Document::new("http://example.test/");
    assert_eq!(Composer::attach(&doc).err(), Some(BuildError::NoViewport));
    cssstyle::set_viewport(&doc, 800, 600);
    let composer = Composer::attach(&doc).unwrap();
    assert_eq!(composer.outline(), "View\n");
    assert_eq!(Composer::attach(&doc).err(), Some(BuildError::HasRenderTree));
    assert_eq!(RenderTree::build(&doc).err(), Some(BuildError::HasRenderTree));
    // Content that arrives later is composed.
    markdom::parse_html_document(&doc, "<!DOCTYPE html><p>x").unwrap();
    assert!(composer.update().renderers_created >= 4);
    drop(composer);
    let tree = RenderTree::build(&doc).unwrap();
    assert_eq!(Composer::attach(&doc).err(), Some(BuildError::HasRenderTree));
    drop(tree);
    Composer::attach(&doc).unwrap();
}

#[test]
fn the_composer_keeps_its_document_and_knows_its_nodes() {
    let doc = page("<p>x");
    let p = find(&doc, "p");
    let composer = Composer::attach(&doc).unwrap();
    let other = page("<p>y");
    let _other_tree = RenderTree::build(&other).unwrap();
    assert!(composer.renderer(&find(&other, "p")).is_none());
    drop(doc);
    assert_eq!(composer.renderer(&p).unwrap().parent().unwrap().parent().unwrap().parent(), Some(composer.root()));
}

#[test]
fn documents_without_a_composer_resolve_their_styles_as_before() {
    let html = "<style>p { color: green } .x { color: blue }</style><p>x";
    let (composed, plain) = (page(html), page(html));
    let composer = Composer::attach(&composed).unwrap();
    for doc in [&composed, &plain] {
        let p = find(doc, "p");
        assert_eq!(cssstyle::computed_value(&p, "color").unwrap(), "rgb(0, 128, 0)");
        p.set_attribute("class", "x").unwrap();
        assert_eq!(cssstyle::computed_value(&p, "color").unwrap(), "rgb(0, 0, 255)");
    }
    // Once its composer is gone, a document resolves on demand again.
    drop(composer);
    let p = find(&composed, "p");
    p.set_attribute("class", "").unwrap();
    assert_eq!(cssstyle::computed_value(&p, "color").unwrap(), "rgb(0, 128, 0)");
}

/// Styles that were read, and so kept, before a composer came are not used after it.
#[test]
fn a_composer_does_not_use_styles_read_before_it() {
    let doc = page("<style>p { color: green } .x { color: blue }</style><div style='display:none'><p>x</p></div>");
    let p = find(&doc, "p");
    assert_eq!(cssstyle::computed_value(&p, "color").unwrap(), "rgb(0, 128, 0)");
    p.set_attribute("class", "x").unwrap();
    let composer = Composer::attach(&doc).unwrap();
    assert!(composer.renderer(&p).is_none());
    assert_eq!(cssstyle::computed_value(&p, "color").unwrap(), "rgb(0, 0, 255)");
}

/// The renderers follow the document's clock, which the host moves (`animtimeline::advance`).
#[test]
fn running_transitions_and_animations_reach_the_renderers() {
    let doc = page(
        "<style>#t { margin-left: 0px; transition: margin-left 1s linear } #t.moved { margin-left: 200px } \
         @keyframes fade { from { opacity: 0 } to { opacity: 1 } } #a { animation: fade 1s linear }</style><div id=t>t</div><div id=a>a</div>",
    );
    let composer = Composer::attach(&doc).unwrap();
    let (moved, faded) = (composer.renderer(&find(&doc, "#t")).unwrap(), composer.renderer(&find(&doc, "#a")).unwrap());
    animtimeline::update(&doc, 0.0);
    find(&doc, "#t").set_attribute("class", "moved").unwrap();
    composer.update();
    animtimeline::update(&doc, 0.0);
    animtimeline::advance(&doc, 500.0);
    composer.update();
    assert_eq!(moved.style("margin-left").unwrap(), "100px");
    assert_eq!(faded.style("opacity").unwrap(), "0.5");
    animtimeline::advance(&doc, 500.0);
    composer.update();
    assert_eq!(moved.style("margin-left").unwrap(), "200px");
    assert_eq!(faded.style("opacity").unwrap(), "1");
    // Both were restyled in place.
    assert_eq!(composer.renderer(&find(&doc, "#t")), Some(moved));
    assert_eq!(composer.renderer(&find(&doc, "#a")), Some(faded));
}
