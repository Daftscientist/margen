//! The Layout engine over the life of a window: after a change a window answers what a new window of the changed document
//! would, and windows, documents without one and `boxlayout::TreeLayout` do not disturb each other in one program.

use boxlayout::TreeLayout;
use margen::cssom::HtmlElementCssom;
use margen::cssom_view::{ElementCssomView, HtmlElementCssomView};
use margen::dom::{Document, Element};
use margen::html::{ElementHtml, HtmlElement, HtmlImageElement, HtmlInputElement, HtmlOptionElement, HtmlSelectElement};
use margen::web_animations::DocumentWebAnimations;
use margen::{Engine, Window, WindowInit};

const LAYOUT: &[Engine] = &[Engine::Style, Engine::Layout];

fn window(html: &str, engines: &[Engine]) -> Window {
    Window::new(WindowInit { html: Some(html.into()), width: 800, height: 600, engines: engines.to_vec(), ..Default::default() }).unwrap()
}

fn element(document: &Document, selector: &str) -> Element {
    document.query_selector(selector).unwrap().unwrap_or_else(|| panic!("no element matches {selector}"))
}

fn html_element(document: &Document, selector: &str) -> HtmlElement {
    HtmlElement::downcast(&element(document, selector)).unwrap()
}

/// Every element and what it reports about its geometry, one on each line.
fn geometry(document: &Document) -> String {
    let all = document.query_selector_all("*").unwrap();
    let mut text = String::new();
    for index in 0..all.length() {
        let element = Element::downcast(&all.item(index).unwrap().unwrap()).unwrap();
        let rect = element.get_bounding_client_rect().unwrap();
        text += &format!(
            "{index} <{}> at {},{} size {}x{}, {} pieces, client {:?}, scroll {:?}",
            element.local_name(),
            rect.x(),
            rect.y(),
            rect.width(),
            rect.height(),
            element.get_client_rects().unwrap().length(),
            (element.client_left().unwrap(), element.client_top().unwrap(), element.client_width().unwrap(), element.client_height().unwrap()),
            (element.scroll_width().unwrap(), element.scroll_height().unwrap()),
        );
        if let Some(element) = HtmlElement::downcast(&element) {
            text += &format!(
                ", offset {:?} in {:?}",
                (element.offset_left().unwrap(), element.offset_top().unwrap(), element.offset_width().unwrap(), element.offset_height().unwrap()),
                element.offset_parent().unwrap().map(|parent| parent.local_name()),
            );
        }
        text += "\n";
    }
    text
}

/// A page with one of everything.
const PAGE: &str = "<!doctype html><style id=sheet>\
    nav { display: flex; gap: 10px } nav a { flex: 1 1 auto } nav a.on { flex-grow: 3 }\
    main { display: grid; grid-template-columns: 100px 1fr 2fr; container-type: inline-size } main .tall { height: 44px }\
    @container (min-width: 700px) { main p { padding: 3px } }\
    article { columns: 3; column-gap: 20px } input:checked + label { padding-left: 30px }\
    #menu { position: absolute; top: anchor(--first bottom); left: anchor(--first left) } #first { anchor-name: --first }\
    </style><nav><a>one</a><a id=first>two</a><a>three</a></nav>\
    <main><p id=p1>aa bb</p><p id=p2>cc</p><p>dd ee ff</p><p>gg</p></main>\
    <article id=text>some words that fill three columns of text with enough to break many times over and over</article>\
    <table><caption>title</caption><tr><td id=cell>x</td><td>yy</td></tr></table>\
    <form><input type=checkbox id=check><label>check</label><input id=field value=text>\
    <select><option>first<option>second</select><textarea rows=2 cols=5></textarea><button>push</button></form>\
    <details><summary>more</summary><p>hidden until it is open</p></details>\
    <div id=host><p>in the light</p></div><div id=menu>menu</div>";

/// Changes of every kind a program can make, each with the name a failure shows.
const CHANGES: [(&str, fn(&Document)); 16] = [
    ("a class", |doc| element(doc, "#first").set_attribute("class", "on").unwrap()),
    ("a class in a grid", |doc| element(doc, "#p2").set_attribute("class", "tall").unwrap()),
    ("a style through the CSSOM", |doc| html_element(doc, "#text").style().set_property("columns", "2", None).unwrap()),
    ("a check box, with no attribute", |doc| HtmlInputElement::downcast(&element(doc, "#check")).unwrap().set_checked(true).unwrap()),
    ("the text of a text box, which has a tree of its own", |doc| {
        HtmlInputElement::downcast(&element(doc, "#field")).unwrap().set_value("a much longer text than the box is wide").unwrap()
    }),
    ("text", |doc| element(doc, "#p1").set_text_content(Some("aa bb cc dd ee ff gg hh")).unwrap()),
    ("markup", |doc| element(doc, "#cell").set_inner_html("<b>a longer</b><br>cell").unwrap()),
    ("an element that is added", |doc| {
        let added = doc.create_element("p", None).unwrap();
        added.set_text_content(Some("new")).unwrap();
        let next = element(doc, "#p2");
        next.parent_node().unwrap().insert_before(&added, Some(&next)).unwrap();
    }),
    ("an element that is removed", |doc| element(doc, "#p1").remove().unwrap()),
    ("a flexbox that becomes a grid", |doc| {
        element(doc, "nav").set_attribute("style", "display: grid; grid-template-columns: 1fr 1fr").unwrap()
    }),
    ("an element that is hidden", |doc| element(doc, "table").set_attribute("hidden", "").unwrap()),
    ("and shown", |doc| element(doc, "table").remove_attribute("hidden").unwrap()),
    ("a style sheet", |doc| {
        let sheet = element(doc, "#sheet");
        let text = sheet.text_content().unwrap() + " main { grid-template-columns: 1fr } #first { height: 60px }";
        sheet.set_text_content(Some(&text)).unwrap();
    }),
    ("details that open", |doc| element(doc, "details").set_attribute("open", "").unwrap()),
    ("an anchor that goes", |doc| element(doc, "#first").remove().unwrap()),
    ("the whole body", |doc| {
        element(doc, "body").set_inner_html("<div style='display: flex'><p>one</p><p style='flex: 1'>two</p></div>").unwrap()
    }),
];

#[test]
fn after_any_change_a_window_answers_what_a_new_window_would() {
    let kept = window(PAGE, LAYOUT);
    let new = window(PAGE, LAYOUT);
    assert_eq!(geometry(&kept.document()), geometry(&new.document()));
    for (index, (name, change)) in CHANGES.iter().enumerate() {
        change(&kept.document());
        let changed = window(PAGE, LAYOUT);
        CHANGES[..=index].iter().for_each(|(_, change)| change(&changed.document()));
        assert_eq!(geometry(&kept.document()), geometry(&changed.document()), "after the change of {name}");
    }
}

/// Styles are shared by elements that match the same declarations. `lh` in one is not the same length when the line height
/// comes from the parent and the parents differ.
#[test]
fn lh_is_the_line_height_of_each_parent() {
    let html = "<!doctype html><style>p { margin: 0 0 1lh; height: 1lh; width: calc(2lh + 1px) }</style>\
        <div id=a style='line-height: 50px'><p></p></div><div id=b style='line-height: 100px'><p></p></div>\
        <div id=c style='line-height: 1.5; font-size: 20px'><p></p></div><div id=d style='line-height: 3; font-size: 20px'><p></p></div>";
    let sizes = |document: &Document| {
        ["a", "b", "c", "d"].map(|id| {
            let rect = element(document, &format!("#{id} p")).get_bounding_client_rect().unwrap();
            (rect.width(), rect.height(), element(document, &format!("#{id}")).get_bounding_client_rect().unwrap().y())
        })
    };
    let page = window(html, LAYOUT);
    let document = page.document();
    assert_eq!(sizes(&document), [(101.0, 50.0, 8.0), (201.0, 100.0, 108.0), (61.0, 30.0, 308.0), (121.0, 60.0, 368.0)]);
    html_element(&document, "#a").style().set_property("line-height", "70px", None).unwrap();
    assert_eq!(sizes(&document), [(141.0, 70.0, 8.0), (201.0, 100.0, 148.0), (61.0, 30.0, 348.0), (121.0, 60.0, 408.0)]);
}

/// The width of a container that follows from its content is found before a percentage of it means anything. Whether the
/// window has laid out the page before must not matter.
#[test]
fn percentage_padding_does_not_make_a_container_wider_with_each_change() {
    let containers = [
        "<div style='float: left'>BOX</div>",
        "<div style='display: inline-block'>BOX</div>",
        "<div style='position: absolute'>BOX</div>",
        "<div style='width: max-content'>BOX</div>",
        "<div style='float: left'><div>BOX</div></div>",
        "<div style='display: inline-flex'>BOX</div>",
        "<div style='display: inline-flex; flex-direction: column'>BOX</div>",
        "<div style='display: inline-grid'>BOX</div>",
        "<div style='display: inline-grid; grid-template-columns: auto auto'>BOX</div>",
        "<div style='display: inline-block; columns: 2'>BOX</div>",
        "<table><tr><td>BOX<td>x</table>",
        "<table style='border-collapse: collapse'><caption>BOX</caption><tr><td>x</table>",
        "<table><caption style='padding: 5%'>caption</caption><tr><td style='padding: 5%'>BOX</table>",
        "<fieldset style='float: left'><legend style='padding: 5%'>legend</legend>BOX</fieldset>",
    ];
    let boxes = [
        "<img style='padding: 5%; width: 100px; height: 10px'>",
        "<input style='padding: 5%'>",
        "<textarea style='padding: 0 5%'></textarea>",
        "<select style='padding: 5%'><option>one</select>",
        "<button style='padding: 5%'>push</button>",
        "<div style='padding: 5%'>some text</div>",
        "<div style='padding: 5%; box-sizing: border-box; width: 90px'>some text</div>",
        "<div style='padding: calc(3px + 5%); display: inline-block'><i style='padding: 5%'>some</i> text</div>",
        "<div style='padding: 5%; display: flex'><div style='padding: 5%'>some</div> text</div>",
        "<table style='padding: 5%'><tr><td>some text</table>",
    ];
    let mut wrong = String::new();
    for container in containers {
        for content in boxes {
            let html = format!("<!doctype html>{}", container.replace("BOX", &format!("{content}<b id=changed>aa</b>")));
            let kept = window(&html, LAYOUT);
            geometry(&kept.document());
            for text in ["a", "aaa", "aa"] {
                element(&kept.document(), "#changed").set_text_content(Some(text)).unwrap();
                let new = window(&html, LAYOUT);
                element(&new.document(), "#changed").set_text_content(Some(text)).unwrap();
                let (kept, new) = (geometry(&kept.document()), geometry(&new.document()));
                if kept != new {
                    wrong += &format!("{html} with {text}\nkept:\n{kept}new:\n{new}\n");
                }
            }
        }
    }
    assert!(wrong.is_empty(), "{wrong}");
}

/// Pages with one change that is easy to miss: what the change moves or colours is far from it.
#[rustfmt::skip]
const FAR_CHANGES: &[(&str, &str, fn(&Document))] = &[
    ("an item before the ones :has(:nth-child()) counts",
        "<style>#t:has(.item:nth-child(3)) { width: 50px }</style><div id=t><i class=item id=i></i><i class=item></i><i class=item></i></div>",
        |doc| element(doc, "#i").remove().unwrap()),
    ("an item before the ones :has(+) looks at",
        "<style>#t:has(b + i) { width: 50px }</style><div id=t><i id=i></i></div>",
        |doc| element(doc, "#t").insert_before(&doc.create_element("b", None).unwrap(), Some(&element(doc, "#i"))).map(|_| ()).unwrap()),
    ("the containing block of a fixed box",
        "<style>.new { transform: translateX(0); width: 400px } .clip { overflow: hidden; width: 300px; height: 50px } #old { width: 50px } \
         .fixed { position: fixed; width: 100%; height: 10px }</style>\
         <div class=new><div class=clip><div id=old style='transform: translateX(0)'><div class=fixed></div></div></div></div>",
        |doc| element(doc, "#old").set_attribute("style", "").unwrap()),
    ("what is above a box with a static position, in a box that is laid out alone",
        "<style>#outer { position: relative } #clip { overflow: hidden; width: 200px; height: 200px } #above { height: 200px } \
         #t { position: absolute; width: 200px; height: 100px }</style><div id=outer><div id=clip><div id=above></div><div id=t></div></div></div>",
        |doc| element(doc, "#above").set_attribute("style", "height: 100px").unwrap()),
    ("the margins of a block in an inline box, with text around it",
        "<div><span>text<p>words <i id=i style='display: inline-block; width: 10px'></i></p>text</span></div>",
        |doc| element(doc, "#i").set_attribute("style", "display: inline-block; width: 20px").unwrap()),
    ("the margin of a child of that block",
        "<div><span>text<div><p id=p>words</p></div>text</span></div>",
        |doc| element(doc, "#p").set_attribute("style", "margin: 40px").unwrap()),
    ("the box of an element whose text is in one with display: contents",
        "<b id=b><i style='display: contents; white-space: pre'>  a  </i></b>",
        |doc| element(doc, "#b").set_attribute("style", "padding-left: 5px").unwrap()),
    ("the lines before a line clamp",
        "<div style='line-clamp: 2'><p id=p>one<br>two</p><p>three</p></div>",
        |doc| element(doc, "#p").set_text_content(Some("one")).unwrap()),
    ("the first of two blocks in a line clamp",
        "<div style='line-clamp: 2'><p id=p>one<br>two</p><p>three</p></div>",
        |doc| element(doc, "#p").set_attribute("style", "margin-top: 40px").unwrap()),
    ("the second of them",
        "<div style='line-clamp: 3'><p>one<br>two</p><p id=p>three<br>four</p></div>",
        |doc| element(doc, "#p").set_attribute("style", "margin-top: 40px").unwrap()),
    ("a block between text that becomes positioned",
        "<div>one<p id=p>two</p>three<p>four</p></div>",
        |doc| element(doc, "#p").set_attribute("style", "position: absolute").unwrap()),
    ("a block between text that becomes positioned, after a positioned box",
        "<div>one<i style='position: absolute'>x</i><p id=p>two</p><p style='position: absolute'>y</p>three<p>four</p></div>",
        |doc| element(doc, "#p").set_attribute("style", "position: absolute").unwrap()),
    ("a block between text that floats",
        "<div>one<p id=p>two</p>three<p>four</p></div>",
        |doc| element(doc, "#p").set_attribute("style", "float: left").unwrap()),
    ("a block between text that floats and goes back",
        "<div>one<p id=p>two</p>three<p>four</p></div>",
        |doc| {
            let p = element(doc, "#p");
            p.set_attribute("style", "float: left").unwrap();
            assert!(p.get_bounding_client_rect().unwrap().width() < 100.0);
            p.set_attribute("style", "color: red; padding: 1px").unwrap();
        }),
    ("the number of lines of a line clamp",
        "<div id=c style='line-clamp: 2'><p>one<br>two</p><p>three</p></div>",
        |doc| element(doc, "#c").set_attribute("style", "line-clamp: 1").unwrap()),
    ("the writing mode of the body, which the page takes",
        "<html style='writing-mode: horizontal-tb'><body style='writing-mode: vertical-rl'><div>words</div>",
        |doc| element(doc, "body").set_attribute("style", "").unwrap()),
    ("containment of the body, which keeps its writing mode from the page",
        "<html style='writing-mode: horizontal-tb'><body style='writing-mode: vertical-rl'><div>words</div>",
        |doc| element(doc, "body").set_attribute("style", "writing-mode: vertical-rl; contain: layout").unwrap()),
    ("the writing mode of the body, when the page has its own",
        "<html style='writing-mode: vertical-lr'><body style='writing-mode: horizontal-tb'><div>words</div>",
        |doc| element(doc, "body").set_attribute("style", "color: red").unwrap()),
    ("something small in a page that has the writing mode of the body",
        "<html style='writing-mode: horizontal-tb'><body style='writing-mode: vertical-rl'><div id=t>words</div>",
        |doc| element(doc, "#t").set_attribute("style", "padding: 5px").unwrap()),
    ("where counters start",
        "<style>#c { counter-reset: n 9 } #t { counter-increment: n 991 } u::after { content: counters(n, '.') }</style>\
         <div id=c><div id=d><i id=t></i></div><u></u></div>",
        |doc| element(doc, "#d").set_attribute("style", "contain: style").unwrap()),
    ("what a style() query of ::before asks its own element",
        "<style>.on { --v: 1 } #t::before { content: 'x' } @container style(--v: 1) { #t::before { content: 'xxxxx' } }</style>\
         <div id=c><span id=t></span></div>",
        |doc| element(doc, "#c").set_attribute("class", "on").unwrap()),
    ("a <select> that comes with a change around it",
        "<style>:root { color: red } :root[data-theme=dark] { color: green }</style><div id=t></div>",
        |doc| {
            doc.document_element().unwrap().set_attribute("data-theme", "dark").unwrap();
            element(doc, "#t").set_inner_html("<section><p><select><option>a</option></select></p></section>").unwrap();
        }),
    ("an @layer statement in a sheet that was empty",
        "<style id=order></style><style>@layer a { #t { width: 10px } } @layer b { #t { width: 20px } }</style><div id=t></div>",
        |doc| element(doc, "#order").set_text_content(Some("@layer b, a;")).unwrap()),
    ("a custom property that a child inherits explicitly",
        "<style>@property --l { syntax: '<length>'; inherits: false; initial-value: 5px } #t { --l: inherit; width: var(--l) }</style>\
         <div id=p style='--l: 10px'><div id=t></div></div>",
        |doc| element(doc, "#p").set_attribute("style", "--l: 40px").unwrap()),
    ("an attribute that attr() reads, after a sheet is added",
        "<style>#t { width: attr(data-w type(<length>)) }</style><div id=t data-w=10px></div>",
        |doc| {
            let sheet = doc.create_element("style", None).unwrap();
            sheet.set_text_content(Some("#u { color: red }")).unwrap();
            element(doc, "head").append_child(&sheet).unwrap();
            html_element(doc, "body").offset_width().unwrap();
            element(doc, "#t").set_attribute("data-w", "30px").unwrap();
        }),
    ("hyphenate-limit-lines",
        "<html lang=en><style>#t { font: 32px/1 monospace; width: 6ch; hyphens: auto; hyphenate-limit-lines: 0 }</style><div id=t>implementation</div>",
        |doc| element(doc, "#t").set_attribute("style", "hyphenate-limit-lines: no-limit").unwrap()),
    ("the root of an @scope rule that is empty no more",
        "<style>@scope (.a:empty) { :scope { width: 10px } } @scope (#b) to (.end:empty) { i { color: red } }</style>\
         <div class=a id=a></div><div id=b><p class=end></p><i>x</i></div>",
        |doc| element(doc, "#a").set_inner_html("<b></b>").unwrap()),
    ("the colour scheme of the page",
        "<body style='color: CanvasText'>",
        |doc| element(doc, "head").set_inner_html("<meta name=color-scheme content=dark>").unwrap()),
];

/// The geometry of every element, and the computed properties that the pages above change.
fn answers(window: &Window) -> String {
    let document = window.document();
    let mut text = geometry(&document);
    let all = document.query_selector_all("body, body *").unwrap();
    for index in 0..all.length() {
        let style = window.get_computed_style(&Element::downcast(&all.item(index).unwrap().unwrap()).unwrap(), None).unwrap();
        let value = |name| style.get_property_value(name).unwrap();
        text += &format!("{index}: color {}, width {}\n", value("color"), value("width"));
    }
    text
}

#[test]
fn siblings_in_a_shadow_tree_do_not_share_their_index() {
    let page = "<!doctype html><div id=h><template shadowrootmode=open><style>* { order: sibling-index() }</style>\
        <section><div>a</div><div>b</div><div>c</div></section></template></div>";
    let window = window(page, LAYOUT);
    let divs = element(&window.document(), "#h").shadow_root().unwrap().query_selector_all("div").unwrap();
    let order = |index| {
        let div = Element::downcast(&divs.item(index).unwrap().unwrap()).unwrap();
        window.get_computed_style(&div, None).unwrap().get_property_value("order").unwrap()
    };
    assert_eq!([order(0), order(1), order(2)], ["1", "2", "3"]);
}

#[test]
fn a_change_reaches_what_is_far_from_it() {
    let mut wrong = Vec::new();
    for (name, page, change) in FAR_CHANGES {
        let page = format!("<!doctype html>{page}");
        let (asked, new) = (window(&page, LAYOUT), window(&page, LAYOUT));
        let before = answers(&asked);
        change(&asked.document());
        change(&new.document());
        let (after, expected) = (answers(&asked), answers(&new));
        if after != expected {
            wrong.push(format!("{name}: after the change\n{after}a new window\n{expected}"));
        }
        assert_ne!(before, expected, "{name}: the change does nothing");
    }
    assert!(wrong.is_empty(), "{}", wrong.join("\n"));
}

#[test]
fn a_container_query_sees_the_fraction_of_a_size() {
    let page = "<!doctype html><style>#c { container-type: size; width: 100.5px; height: 50.5px } @container (width > 100px) and (height = 50.5px) \
        { p { order: 1 } }</style><div id=c><p></p></div><div id=c style='zoom: 2'><p></p></div>";
    let window = window(page, LAYOUT);
    let all = window.document().query_selector_all("p").unwrap();
    for index in 0..2 {
        let p = Element::downcast(&all.item(index).unwrap().unwrap()).unwrap();
        assert_eq!(window.get_computed_style(&p, None).unwrap().get_property_value("order").unwrap(), "1", "{index}");
    }
}

#[test]
fn a_select_goes_back_to_its_first_option() {
    for style in ["", "<style>select, select::picker(select) { appearance: base-select }</style>"] {
        let page = format!("<!doctype html>{style}<select><option disabled>none<optgroup><option>a<option>b</optgroup></select>");
        let window = window(&page, LAYOUT);
        let select = HtmlSelectElement::downcast(&element(&window.document(), "select")).unwrap();
        html_element(&window.document(), "select").offset_width().unwrap();
        select.set_value("b").unwrap();
        let options = window.document().query_selector_all("option").unwrap();
        HtmlOptionElement::downcast(&options.item(2).unwrap().unwrap()).unwrap().set_selected(false).unwrap();
        assert_eq!(select.value(), "a", "{style}");
    }
}

#[test]
fn the_root_element_answers_with_its_own_writing_mode() {
    let page = "<!doctype html><html style='writing-mode: horizontal-tb; line-height: 20px'><body style='writing-mode: vertical-rl; margin: 0'><p style='margin: 0'>words</p>";
    let window = window(page, LAYOUT);
    let document = window.document();
    let writing_mode = |selector| window.get_computed_style(&element(&document, selector), None).unwrap().get_property_value("writing-mode").unwrap();
    let p = element(&document, "p");
    // The page is laid out with the one of the body: the line stands at the right edge.
    assert_eq!((writing_mode("html"), writing_mode("body")), ("horizontal-tb".into(), "vertical-rl".into()));
    let rect = p.get_bounding_client_rect().unwrap();
    assert_eq!((rect.x(), rect.width()), (780.0, 20.0));
    element(&document, "body").set_attribute("style", "margin: 0").unwrap();
    assert_eq!((writing_mode("html"), writing_mode("body")), ("horizontal-tb".into(), "horizontal-tb".into()));
    let rect = p.get_bounding_client_rect().unwrap();
    assert_eq!((rect.x(), rect.height()), (0.0, 20.0));
}

#[test]
fn an_animation_ends_when_its_pseudo_element_goes() {
    let page = "<!doctype html><style>@keyframes vanish { to { opacity: 0; display: none } }\
        div::before { content: 'x'; animation: vanish 1s forwards } .gone::before { display: none }</style><div></div>";
    let window = window(page, &[Engine::Style, Engine::Layout, Engine::Animations]);
    let document = window.document();
    let animations = || document.get_animations().unwrap();
    assert_eq!(animations().len(), 1);
    animations()[0].finish().unwrap();
    let before = window.get_computed_style(&element(&document, "div"), Some("::before")).unwrap();
    assert_eq!(before.get_property_value("display").unwrap(), "none");
    assert_eq!(animations().len(), 1);
    // Now the rules hide it, not the animation.
    element(&document, "div").set_attribute("class", "gone").unwrap();
    assert_eq!(animations().len(), 0);
}

/// Each new option changes what is in the select's slot. The time for all of them must not grow with their square: 10,000 options
/// took 10 seconds, and take a few milliseconds.
#[test]
fn a_select_on_a_page_that_is_laid_out_takes_many_options() {
    let window = window("<!doctype html><select><option>a</select>", LAYOUT);
    let document = window.document();
    let select = html_element(&document, "select");
    let width = select.offset_width().unwrap();

    let start = std::time::Instant::now();
    for _ in 0..10_000 {
        select.append_child(&document.create_element("option", None).unwrap()).unwrap();
    }
    let last = document.create_element("option", None).unwrap();
    last.set_text_content(Some("a much longer option")).unwrap();
    select.append_child(&last).unwrap();
    assert!(start.elapsed().as_secs() < 5, "{:?}", start.elapsed());

    assert!(select.offset_width().unwrap() > width);
    assert_eq!(document.query_selector_all("option").unwrap().length(), 10_002);
}

#[test]
fn a_window_goes_on_when_what_it_cannot_lay_out_is_gone() {
    let window = window("<!doctype html><style>p { margin: 0; height: 10px } .auto { content-visibility: auto }</style><section><p></p></section>", LAYOUT);
    let document = window.document();
    let (section, p) = (element(&document, "section"), html_element(&document, "p"));
    assert_eq!(p.offset_height().unwrap(), 10);
    for _ in 0..2 {
        section.set_attribute("class", "auto").unwrap();
        for _ in 0..2 {
            let error = p.offset_height().unwrap_err();
            assert_eq!(error.name, "NotSupportedError");
            assert!(error.message.contains("HTMLElement.offsetHeight") && error.message.contains("<section>: content-visibility: auto"), "{}", error.message);
        }
        section.remove_attribute("class").unwrap();
        assert_eq!(p.offset_height().unwrap(), 10);
    }
    let article = document.create_element("article", None).unwrap();
    article.set_attribute("class", "auto").unwrap();
    element(&document, "body").append_child(&article).unwrap();
    assert!(p.offset_height().is_err());
    article.remove().unwrap();
    assert_eq!(p.offset_height().unwrap(), 10);
    // The error of one window says nothing about another.
    section.set_attribute("class", "auto").unwrap();
    let other = self::window("<!doctype html><p style='height: 7px'></p>", LAYOUT);
    assert_eq!(html_element(&other.document(), "p").offset_height().unwrap(), 7);
}

/// A reversed counter counts down to its last element, so the numbers before an element that leaves are other ones, and as wide as
/// those of a new page.
#[test]
fn numbers_that_count_down_change_their_width_when_the_last_one_leaves() {
    let page = |items: &str| {
        format!(
            "<!doctype html><style>div {{ counter-reset: reversed(n) }} p {{ display: table; counter-increment: n -1 }} \
             p::before {{ content: counter(n) }} ol {{ list-style-position: inside }}</style><div>{}</div><ol reversed>{}</ol>",
            items.replace('x', "<p></p>"),
            items.replace('x', "<li><b>x</b>"),
        )
    };
    let window = window(&page(&"x".repeat(10)), LAYOUT);
    let document = window.document();
    // The text of ::before, and what stands after the marker.
    let first = || (element(&document, "p").get_bounding_client_rect().unwrap().width(), element(&document, "b").get_bounding_client_rect().unwrap().x());
    let of_ten = first();
    for selector in ["p:last-child", "li:last-child"] {
        element(&document, selector).remove().unwrap();
    }
    let of_nine = first();
    assert!(of_nine.0 > 0.0 && of_nine.0 < of_ten.0, "::before: {of_ten:?}, then {of_nine:?}");
    assert!(of_nine.1 > 0.0 && of_nine.1 < of_ten.1, "the marker: {of_ten:?}, then {of_nine:?}");
    assert_eq!(geometry(&document), geometry(&self::window(&page(&"x".repeat(9)), LAYOUT).document()));
}

/// A box with content that overflows scrolls in a `TreeLayout`. A window does not offer that yet: the call says so and moves nothing.
#[test]
fn a_box_in_a_window_does_not_scroll_and_says_so() {
    let window = window("<!doctype html><div style='overflow: auto; height: 50px'><p id=inner style='height: 500px'>text</p></div>", LAYOUT);
    let document = window.document();
    let (scroller, before) = (element(&document, "div"), geometry(&document));
    assert_eq!((scroller.client_height().unwrap(), scroller.scroll_height().unwrap() > 500), (50, true));
    let error = scroller.set_scroll_top(100).unwrap_err();
    assert_eq!(error.name, "NotSupportedError", "{}", error.message);
    assert_eq!(scroller.scroll_top().unwrap(), 0);
    assert_eq!(geometry(&document), before);
}

#[test]
fn windows_and_tree_layouts_live_side_by_side() {
    let page = "<!doctype html><style>body { margin: 0; display: flex } div { flex: 1; height: 20px }</style><div id=a></div><div id=b></div>";
    let laid_out = |width: u32| {
        let document = domtree::Document::new("http://example.test/");
        cssstyle::set_viewport(&document, width, 300);
        markdom::parse_html_document(&document, page).unwrap();
        document
    };
    let width_in_tree = |layout: &TreeLayout, document: &domtree::Document, selector: &str| {
        layout.box_geometry(&document.node().query_selector(selector).unwrap().unwrap()).unwrap().border_box.width
    };
    let styled = |window: &Window| {
        let div = element(&window.document(), "#a");
        let style = window.get_computed_style(&div, None).unwrap();
        (style.get_property_value("width").unwrap(), div.get_bounding_client_rect().map(|rect| rect.width()).map_err(|error| error.name))
    };

    // A window without layout, before and after the program lays anything out.
    let plain = window(page, &[Engine::Style]);
    let before = styled(&plain);
    assert_eq!(before, ("auto".into(), Err("NotSupportedError".into())));

    let tree_document = laid_out(500);
    let mut tree = TreeLayout::build(&tree_document).unwrap();
    let first = window(page, LAYOUT);
    let second = window(page, LAYOUT);
    assert_eq!(width_in_tree(&tree, &tree_document, "#a"), 250.0);
    assert_eq!(styled(&first), ("400px".into(), Ok(400.0)));
    assert_eq!(styled(&plain), before);

    // Each changes on its own.
    element(&second.document(), "#a").set_attribute("style", "flex: 3").unwrap();
    assert_eq!(styled(&second), ("600px".into(), Ok(600.0)));
    assert_eq!(styled(&first), ("400px".into(), Ok(400.0)));
    tree_document.node().query_selector("#b").unwrap().unwrap().set_attribute("style", "flex: 4").unwrap();
    tree.update().unwrap();
    assert_eq!(width_in_tree(&tree, &tree_document, "#a"), 100.0);
    // A color needs no box, and a change shows at once.
    element(&plain.document(), "#a").set_attribute("style", "color: rgb(1, 2, 3)").unwrap();
    let color = |window: &Window| window.get_computed_style(&element(&window.document(), "#a"), None).unwrap().get_property_value("color").unwrap();
    assert_eq!((color(&plain), color(&first)), ("rgb(1, 2, 3)".into(), "rgb(0, 0, 0)".into()));

    // And each goes on its own, in any order.
    drop(tree);
    assert_eq!(styled(&second), ("600px".into(), Ok(600.0)));
    let kept = second.document();
    drop(second);
    assert_eq!(styled(&first), ("400px".into(), Ok(400.0)));
    assert_eq!(element(&kept, "#a").get_bounding_client_rect().unwrap().width(), 600.0, "a document that outlived its window");
    assert_eq!(styled(&plain), before);
    let mut again = TreeLayout::build(&tree_document).unwrap();
    drop(first);
    again.update().unwrap();
    assert_eq!(width_in_tree(&again, &tree_document, "#a"), 100.0);
}

#[test]
fn an_element_can_move_between_a_window_with_layout_and_one_without() {
    let with = window("<!doctype html><style>div { height: 10px }</style><div id=m><p>text</p></div>", LAYOUT);
    let without = window("<!doctype html><style>div { height: 20px }</style>", &[Engine::Style]);
    let moved = html_element(&with.document(), "#m");
    assert_eq!(moved.offset_height().unwrap(), 10);
    element(&without.document(), "body").append_child(&moved).unwrap();
    assert_eq!(moved.offset_height().unwrap_err().name, "NotSupportedError");
    assert_eq!(without.get_computed_style(&moved, None).unwrap().get_property_value("height").unwrap(), "20px");
    element(&with.document(), "body").append_child(&moved).unwrap();
    assert_eq!(moved.offset_height().unwrap(), 10);
}

#[test]
fn computed_styles_have_the_sizes_of_the_layout() {
    let page = "<!doctype html><style>body { margin: 10px } div { width: 50%; padding: 1em; box-sizing: border-box; transition: color 1s } .c { color: rgb(1, 2, 3) }\
        div::before { content: ''; display: block; width: 50%; height: 3px }</style><div></div><b hidden>x</b>";
    let window = window(page, LAYOUT);
    let document = window.document();
    let (div, b) = (element(&document, "div"), element(&document, "b"));
    let style = window.get_computed_style(&div, None).unwrap();
    let value = |name: &str| style.get_property_value(name).unwrap();
    assert_eq!((value("width"), value("height"), value("padding-left")), ("390px".into(), "35px".into(), "16px".into()));
    let before = window.get_computed_style(&div, Some("::before")).unwrap();
    assert_eq!(before.get_property_value("width").unwrap(), "179px");
    // The declaration is live.
    div.set_attribute("style", "width: 200px").unwrap();
    assert_eq!((value("width"), before.get_property_value("width").unwrap()), ("200px".into(), "84px".into()));
    // Nothing moves the time of a transition here, so a style changes at once.
    div.set_attribute("class", "c").unwrap();
    assert_eq!(value("color"), "rgb(1, 2, 3)");
    // Without a box, the value is the computed one.
    assert_eq!(window.get_computed_style(&b, None).unwrap().get_property_value("width").unwrap(), "auto");

    // The layout goes with the window; the styles do not.
    drop(window);
    div.set_attribute("style", "width: 25%").unwrap();
    assert_eq!((value("width"), value("color")), ("25%".into(), "rgb(1, 2, 3)".into()));
    assert_eq!(html_element(&document, "div").offset_width().unwrap(), 195);
}

/// The rules of `::first-line` have a computed style also where no first line is laid out, with a render tree as without one.
/// `::first-letter` is a box, so there it needs an element that can have one.
#[test]
fn computed_styles_of_first_line_do_not_need_a_first_line() {
    let page = "<!doctype html><style>div::first-line { color: rgb(1, 2, 3) } div::first-letter { color: rgb(4, 5, 6) }</style><div>text</div>";
    for engines in [LAYOUT, &[Engine::Style]] {
        let window = window(page, engines);
        let div = element(&window.document(), "div");
        for display in ["block", "inline", "flex", "block"] {
            div.set_attribute("style", &format!("display: {display}")).unwrap();
            let color = |pseudo: &str| window.get_computed_style(&div, Some(pseudo)).unwrap().get_property_value("color").unwrap();
            assert_eq!(color("::first-line"), "rgb(1, 2, 3)", "display: {display}");
            let letter = if display == "block" { "rgb(4, 5, 6)" } else { "rgb(0, 0, 0)" };
            assert_eq!(color("::first-letter"), letter, "display: {display}");
        }
    }
}

#[test]
fn what_is_displayed_does_not_depend_on_what_was_asked_before() {
    let page = "<!doctype html><style>img { width: 60px; height: 25% } div { height: 80px }</style>\
        <div><img width=10 height=10></div><p>seen<span hidden>, not seen</span></p>";
    let image = |window: &Window| HtmlImageElement::downcast(&element(&window.document(), "img")).unwrap();
    let text = |document: &Document| html_element(document, "p").inner_text();

    let window = self::window(page, LAYOUT);
    // Nothing has asked for geometry yet.
    assert_eq!(text(&window.document()), "seen");
    assert_eq!((image(&window).width(), image(&window).height()), (60, 20));
    element(&window.document(), "div").set_attribute("style", "height: 40px").unwrap();
    assert_eq!(image(&window).height(), 10);

    // Without layout nothing is displayed: the web then gives the whole text and the attributes.
    let styled = self::window(page, &[Engine::Style]);
    assert_eq!(text(&styled.document()), "seen, not seen");
    assert_eq!((image(&styled).width(), image(&styled).height()), (10, 10));

    let document = window.document();
    drop(window);
    assert_eq!(text(&document), "seen, not seen");
}
