//! What the style composer adds to a `TreeLayout`: styles that depend on the layout (size container queries, anchor positioning),
//! and updates that redo only what a change touched. Every character is a 10px square (`common::laid_out_render_tree`).

mod common;

use boxlayout::TreeLayout;
use common::{element, laid_out_render_tree, rect};
use domtree::Document;

fn border_box(doc: &Document, layout: &TreeLayout, selector: &str) -> (f32, f32, f32, f32) {
    rect(layout.box_geometry(&element(doc, selector)).unwrap().border_box)
}

const CARDS: &str = "<style>\
     #box { container-type: inline-size; width: 400px }\
     .card { height: 10px; width: 50cqw }\
     @container (min-width: 300px) { .card { height: 30px } }\
     </style><div id=box><div class=card id=card></div></div><div id=after style='height: 5px'></div>";

#[test]
fn a_container_query_reads_the_size_that_layout_gave_the_container() {
    let (doc, mut layout) = laid_out_render_tree(CARDS);
    assert_eq!(border_box(&doc, &layout, "#card"), (0.0, 0.0, 200.0, 30.0));
    assert_eq!(border_box(&doc, &layout, "#after").1, 30.0);

    // A narrower container: the rule does not apply any more, and what comes after moves up.
    element(&doc, "#box").set_attribute("style", "width: 200px").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#card"), (0.0, 0.0, 100.0, 10.0));
    assert_eq!(border_box(&doc, &layout, "#after").1, 10.0);

    // A container as wide as the page follows the viewport, although no style of its own changed.
    element(&doc, "#box").set_attribute("style", "width: 50%").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#card"), (0.0, 0.0, 200.0, 30.0));
    cssstyle::set_viewport(&doc, 500, 600);
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#card"), (0.0, 0.0, 125.0, 10.0));
}

#[test]
fn a_container_in_a_container_is_asked_after_the_outer_one_is_laid_out() {
    let (doc, mut layout) = laid_out_render_tree(
        "<style>.outer, .inner { container-type: size } .outer { width: 600px; height: 100px } .inner { width: 100px; height: 50px }\
         @container (width > 500px) { .inner { width: 300px } } @container (width = 300px) { p { height: 7px } } p { margin: 0 }\
         </style><div class=outer><div class=inner><p id=p></p></div></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#p"), (0.0, 0.0, 300.0, 7.0));
    element(&doc, ".outer").set_attribute("style", "width: 400px").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#p"), (0.0, 0.0, 100.0, 0.0));
}

#[test]
fn a_box_is_placed_at_its_anchor_and_follows_it() {
    let (doc, mut layout) = laid_out_render_tree(
        "<style>#button { anchor-name: --button; margin-left: 50px; width: 40px; height: 20px }\
         #menu { position: absolute; left: anchor(--button left); top: anchor(--button bottom); width: anchor-size(--button width); height: 5px }\
         </style><div id=before></div><div id=button></div><div id=menu></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#menu"), (50.0, 20.0, 40.0, 5.0));

    element(&doc, "#button").set_attribute("style", "margin-left: 80px; width: 60px").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#menu"), (80.0, 20.0, 60.0, 5.0));

    // The anchor is moved by a box before it: neither the anchor nor the menu has a new style.
    element(&doc, "#before").set_attribute("style", "height: 33px").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#button"), (80.0, 33.0, 60.0, 20.0));
    assert_eq!(border_box(&doc, &layout, "#menu"), (80.0, 53.0, 60.0, 5.0));
}

#[test]
fn a_box_whose_anchor_goes_looks_for_another_one() {
    let (doc, mut layout) = laid_out_render_tree(
        "<style>.anchor { anchor-name: --a; width: 40px; height: 20px } #second { margin-left: 100px }\
         #menu { position: absolute; left: anchor(--a left, 7px); top: 0; width: 10px; height: 5px }\
         </style><div class=anchor id=first></div><div class=anchor id=second></div><div id=menu></div>",
    );
    // Of two anchors with one name the last one counts.
    assert_eq!(border_box(&doc, &layout, "#menu").0, 100.0);
    element(&doc, "#second").set_attribute("style", "display: none").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#menu").0, 0.0);
    element(&doc, "#second").remove_attribute("style").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#menu").0, 100.0);

    for (selector, left) in [("#second", 0.0), ("#first", 7.0)] {
        let anchor = element(&doc, selector);
        anchor.parent().unwrap().remove_child(&anchor).unwrap();
        layout.update().unwrap();
        assert_eq!(border_box(&doc, &layout, "#menu").0, left, "without {selector}");
    }
    // The loss is dealt with once: a later layout finds nothing left to do.
    element(&doc, "#menu").set_attribute("style", "height: 6px").unwrap();
    layout.update().unwrap();
    assert_eq!(layout.composer().update(), stylecompose::Work::default());
}

#[test]
fn a_box_without_room_at_its_anchor_takes_the_other_side() {
    let (doc, mut layout) = laid_out_render_tree(
        "<style>#button { position: absolute; left: 100px; top: 300px; width: 40px; height: 20px; anchor-name: --button }\
         #menu { position: absolute; position-anchor: --button; position-area: bottom center; width: 40px; height: 100px; margin: 0;\
         position-try-fallbacks: flip-block }</style><div id=button></div><div id=menu></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#menu"), (100.0, 320.0, 40.0, 100.0));
    // 20 pixels are left below the button now.
    element(&doc, "#button").set_attribute("style", "top: 560px").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#menu"), (100.0, 460.0, 40.0, 100.0));
}

#[test]
fn a_transition_ends_at_once_where_nothing_moves_the_time() {
    let (doc, mut layout) = laid_out_render_tree(
        "<style>@keyframes grow { from { height: 1px } to { height: 2px } }\
         #a { height: 10px; transition: height 1s } #a.tall { height: 90px } #b { height: 20px; animation: grow 1s }\
         </style><div id=a></div><div id=b></div>",
    );
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 10.0, 800.0, 20.0));
    element(&doc, "#a").set_attribute("class", "tall").unwrap();
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#b"), (0.0, 90.0, 800.0, 20.0));
}

/// A page with one of everything, and changes of every kind to it.
const PAGE: &str = "<style id=sheet>\
     nav { display: flex; gap: 10px } nav a { flex: 1 1 auto } nav a.on { flex-grow: 3 }\
     main { display: grid; grid-template-columns: 100px 1fr 2fr; container-type: inline-size } main p { margin: 0 } main .tall { height: 44px }\
     @container (min-width: 700px) { main p { padding: 3px } }\
     article { columns: 3; column-gap: 20px } caption { height: 12px } input:checked + label { padding-left: 30px }\
     #menu { position: absolute; top: anchor(--first bottom); left: anchor(--first left) } #first { anchor-name: --first }\
     </style><nav><a>one</a><a id=first>two</a><a>three</a></nav>\
     <main><p id=p1>aa bb</p><p id=p2>cc</p><p>dd ee ff</p><p>gg</p></main>\
     <article id=text>some words that fill three columns of text with enough to break many times over and over</article>\
     <table><caption>title</caption><tr><td id=cell>x</td><td>yy</td></tr></table>\
     <form><input type=checkbox id=check><label>check</label><input id=field value=text><select><option>first<option>second</select>\
     <textarea rows=2 cols=5></textarea><button>push</button><progress value=0.5></progress></form>\
     <span style='display: inline-table' id=inline><span style='display: table-cell'>cell</span></span><div id=menu>menu</div>";

/// The changes, each with the name a failure shows.
const CHANGES: [(&str, fn(&Document)); 16] = [
    ("a flex item grows more", |doc| set(doc, "#first", "class", "on")),
    ("a grid item gets taller", |doc| set(doc, "#p2", "class", "tall")),
    ("text changes", |doc| element(doc, "#p1").set_text_content("aa bb cc dd ee ff gg hh").unwrap()),
    ("a style attribute", |doc| set(doc, "#text", "style", "columns: 2; padding: 5px")),
    ("a table cell gets longer", |doc| element(doc, "#cell").set_text_content("a longer cell").unwrap()),
    ("the viewport narrows, and the container query fails", |doc| cssstyle::set_viewport(doc, 640, 480)),
    ("an element is added", |doc| {
        let added = doc.create_element("p").unwrap();
        added.set_text_content("new").unwrap();
        element(doc, "main").insert_before(&added, Some(&element(doc, "#p2"))).unwrap();
    }),
    ("an element is removed", |doc| {
        let p1 = element(doc, "#p1");
        p1.parent().unwrap().remove_child(&p1).unwrap();
    }),
    ("a flex container becomes a block", |doc| set(doc, "nav", "style", "display: block")),
    ("and a grid", |doc| set(doc, "nav", "style", "display: grid; grid-template-columns: 1fr 1fr")),
    ("an element is hidden", |doc| set(doc, "table", "style", "display: none")),
    ("and shown", |doc| element(doc, "table").remove_attribute("style").unwrap()),
    ("the style sheet changes", |doc| {
        let sheet = element(doc, "#sheet");
        let text = sheet.text_content() + " main { grid-template-columns: 1fr } #first { height: 60px }";
        sheet.set_text_content(&text).unwrap();
    }),
    ("a wide viewport", |doc| cssstyle::set_viewport(doc, 1000, 700)),
    ("the text box has another size", |doc| set(doc, "#field", "size", "5")),
    ("the anchor goes", |doc| {
        let first = element(doc, "#first");
        first.parent().unwrap().remove_child(&first).unwrap();
    }),
];

fn set(doc: &Document, selector: &str, name: &str, value: &str) {
    element(doc, selector).set_attribute(name, value).unwrap();
}

#[test]
fn after_any_change_the_layout_is_that_of_a_new_document_with_the_change() {
    let (doc, mut layout) = laid_out_render_tree(PAGE);
    for (index, (name, change)) in CHANGES.iter().enumerate() {
        change(&doc);
        layout.update().unwrap();
        let changed = common::ahem_document(PAGE);
        CHANGES[..=index].iter().for_each(|(_, change)| change(&changed));
        assert_eq!(layout.dump(), TreeLayout::build(&changed).unwrap().dump(), "{name}");
    }
}

#[test]
fn an_update_styles_only_what_changed() {
    let rows: String = (0..500).map(|i| format!("<div class=row id=r{i}><b>x</b></div>")).collect();
    let doc = common::ahem_document(&format!("<style>.row {{ height: 10px }} .tall {{ height: 25px }}</style>{rows}"));
    let mut layout = TreeLayout::attach(&doc).unwrap();
    assert_eq!(layout.box_geometry(&element(&doc, "#r0")), None);
    // The first update makes the whole tree.
    let first = layout.composer().update();
    assert!(first.elements_resolved >= 1000 && first.renderers_created >= 1500, "{first:?}");
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#r499").1, 499.0 * 10.0);
    set(&doc, "#r100", "class", "row tall");
    // The update of the layout finds the styles done.
    assert_eq!(layout.composer().update(), stylecompose::Work { passes: 1, elements_resolved: 1, renderers_created: 0 });
    layout.update().unwrap();
    assert_eq!(border_box(&doc, &layout, "#r499").1, 499.0 * 10.0 + 15.0);
    layout.update().unwrap();
    assert_eq!(layout.composer().update(), stylecompose::Work::default());
}
