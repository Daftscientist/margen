//! Render trees of documents: what gets a renderer, how the tree follows the document, and what stays valid.

use domtree::{Document, Node};
use rendertree::{BuildError, RenderKind, RenderTree, StyleError};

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

/// The lines of the outline inside `<body>`, without the indentation of `<body>` itself.
fn body_outline(tree: &RenderTree) -> String {
    let outline = tree.outline();
    let mut lines = outline.lines().skip_while(|line| !line.ends_with(" body"));
    let body = lines.next().unwrap_or_else(|| panic!("no body in {outline}"));
    let indent = body.len() - body.trim_start().len() + 2;
    lines.take_while(|line| line.len() - line.trim_start().len() >= indent).map(|line| format!("{}\n", &line[indent..])).collect()
}

/// Checks the outline of `<body>` for a document.
fn check(html: &str, expected: &[&str]) {
    let doc = page(html);
    let tree = RenderTree::build(&doc).unwrap();
    assert_eq!(body_outline(&tree).lines().collect::<Vec<_>>(), expected, "for {html}");
}

#[test]
fn a_document_has_one_tree_and_needs_a_viewport() {
    let doc = Document::new("http://example.test/");
    assert_eq!(RenderTree::build(&doc).err(), Some(BuildError::NoViewport));
    cssstyle::set_viewport(&doc, 800, 600);
    let tree = RenderTree::build(&doc).unwrap();
    // A document without content has its root renderer.
    assert_eq!(tree.outline(), "View\n");
    assert_eq!(RenderTree::build(&doc).err(), Some(BuildError::HasRenderTree));
    drop(tree);
    RenderTree::build(&doc).unwrap();
}

#[test]
fn elements_and_text_get_renderers_and_hidden_ones_do_not() {
    let doc = page("<title>t</title><body><p>One <b>two</b></p> <div hidden>no</div> <p style='display:none'>no</p>");
    let tree = RenderTree::build(&doc).unwrap();
    assert_eq!(
        tree.outline(),
        "View\n  BlockFlow html\n    BlockFlow body\n      BlockFlow p\n        Text \"One \"\n        Inline b\n          Text \"two\"\n"
    );
}

#[test]
fn the_kind_of_a_renderer_follows_display() {
    check(
        "<div style='display:flex'><span>a</span></div><div style='display:grid'></div><ul><li>x</ul><img alt=''><br>",
        &[
            "FlexibleBox div",
            "  BlockFlow span",
            "    Text \"a\"",
            "Grid div",
            "BlockFlow ul",
            "  ListItem li",
            "    ListMarker ::marker",
            "    Text \"x\"",
            "BlockFlow (anonymous)",
            "  Image img",
            "  LineBreak br",
        ],
    );
}

#[test]
fn boxes_that_css_requires_are_added() {
    // Text next to a block goes into an anonymous block; a lone cell gets its row, row group and table.
    check(
        "text<div>block</div><div style='display:table-cell'>cell</div>",
        &[
            "BlockFlow (anonymous)",
            "  Text \"text\"",
            "BlockFlow div",
            "  Text \"block\"",
            "Table (anonymous)",
            "  TableSection (anonymous)",
            "    TableRow (anonymous)",
            "      TableCell div",
            "        Text \"cell\"",
        ],
    );
}

#[test]
fn generated_content_has_renderers() {
    check(
        "<style>p::before { content: 'a' counter(n) } p::after { content: open-quote } body { counter-reset: n 4 }</style><p lang=en>x</p>",
        &[
            "BlockFlow p",
            "  Inline p::before",
            "    TextFragment \"a\"",
            "    Counter \"4\"",
            "  Text \"x\"",
            "  Inline p::after",
            "    Quote (anonymous)",
            "      TextFragment \"\u{201c}\"",
        ],
    );
    check(
        "<style>p::first-letter { color: red }</style><p>Word</p>",
        &["BlockFlow p", "  Inline ::first-letter", "    TextFragment \"W\"", "  TextFragment \"ord\""],
    );
}

/// The first line of a block can be in a block inside it, and what is in the line inherits from it.
#[test]
fn the_first_line_has_its_style_in_every_box() {
    let html = "<style>main::first-line, .l::first-line { color: rgb(1, 2, 3) } .q::before { content: 'x' }</style>\
        <main><p id=out style='float: left'>f</p><p id=first class=q><b><i>a</i></b></p><p id=second><u>b</u></p></main><h1><s>c</s></h1>";
    let doc = page(html);
    let tree = RenderTree::build(&doc).unwrap();
    let colour = |selector: &str| tree.renderer(&find(&doc, selector)).unwrap().first_line_style("color").unwrap();
    let (first_line, normal) = ("rgb(1, 2, 3)", "rgb(0, 0, 0)");
    let colours = |selectors: &[&str]| selectors.iter().map(|s| colour(s)).collect::<Vec<_>>();
    assert_eq!(colours(&["main", "#out", "#first", "b", "i", "#second", "u", "h1", "s"]), [first_line, normal, first_line, first_line, first_line, normal, normal, normal, normal]);
    let before = tree.renderer(&find(&doc, "#first")).unwrap().children().remove(0);
    assert_eq!((before.pseudo_element(), before.first_line_style("color").unwrap().as_str()), (Some("::before"), first_line));
    assert_eq!(tree.renderer(&find(&doc, "i")).unwrap().style("color").unwrap(), normal);
    // It moves with the line, comes and goes with the rule, and keeps the renderers.
    let first = find(&doc, "#first");
    first.parent().unwrap().remove_child(&first).unwrap();
    find(&doc, "h1").set_attribute("class", "l").unwrap();
    let kept = tree.renderer(&find(&doc, "u")).unwrap();
    tree.update();
    assert_eq!(colours(&["#second", "u", "h1", "s"]), [first_line; 4]);
    find(&doc, "h1").set_attribute("class", "").unwrap();
    tree.update();
    assert_eq!(colours(&["#second", "u", "h1", "s"]), [first_line, first_line, normal, normal]);
    assert!(kept.exists());
}

#[test]
fn display_contents_has_no_renderer_but_its_children_do() {
    let doc = page("<div><section style='display:contents; color:green'>a<i>b</i></section></div>");
    let tree = RenderTree::build(&doc).unwrap();
    assert!(tree.renderer(&find(&doc, "section")).is_none());
    let inner = tree.renderer(&find(&doc, "i")).unwrap();
    assert_eq!(inner.style("color").unwrap(), "rgb(0, 128, 0)");
    assert_eq!(inner.parent().unwrap().node().unwrap().node_name(), "DIV");
    // The text has the colour too, through the inline box around it.
    let text = tree.renderer(&find(&doc, "section").first_child().unwrap()).unwrap();
    assert_eq!(text.style("color").unwrap(), "rgb(0, 128, 0)");
}

#[test]
fn a_renderer_answers_for_its_node_and_style() {
    let doc = page("<div id=a style='margin-left: 2em; --x: 1; text-transform: uppercase'>word</div>");
    let tree = RenderTree::build(&doc).unwrap();
    let a = tree.renderer(&find(&doc, "#a")).unwrap();
    assert_eq!(a.kind(), Some(RenderKind::BlockFlow));
    assert_eq!(a.node().unwrap().node_name(), "DIV");
    assert!(!a.is_anonymous() && !a.is_inline());
    assert_eq!(a.pseudo_element(), None);
    assert_eq!(a.style("margin-left").unwrap(), "32px");
    assert_eq!(a.style("--x").unwrap(), "1");
    assert_eq!(a.style("no-such-property"), Err(StyleError::UnknownProperty));
    let text = &a.children()[0];
    assert_eq!(text.text().as_deref(), Some("WORD"));
    assert!(text.is_inline());
    assert_eq!(a.text(), None);
    // Two handles of one renderer are equal; the root is where the parents end.
    assert_eq!(text.parent().unwrap(), a);
    let mut top = a;
    while let Some(parent) = top.parent() {
        top = parent;
    }
    assert_eq!(top, tree.root());
    assert_eq!(top.kind(), Some(RenderKind::View));
}

#[test]
fn removing_a_node_removes_its_renderers_at_once() {
    let doc = page("<div id=a><p id=p>x</p></div>");
    let tree = RenderTree::build(&doc).unwrap();
    let p = tree.renderer(&find(&doc, "#p")).unwrap();
    let node = find(&doc, "#p");
    find(&doc, "#a").remove_child(&node).unwrap();
    assert!(!p.exists());
    assert_eq!((p.kind(), p.text(), p.children().len()), (None, None, 0));
    assert_eq!(p.style("color"), Err(StyleError::Gone));
    assert!(tree.renderer(&node).is_none());
    assert_eq!(body_outline(&tree), "BlockFlow div\n");
}

#[test]
fn an_update_follows_the_document_and_keeps_what_still_fits() {
    let doc = page("<div id=a><p id=p>one</p></div>");
    let tree = RenderTree::build(&doc).unwrap();
    let a = tree.renderer(&find(&doc, "#a")).unwrap();
    let p = tree.renderer(&find(&doc, "#p")).unwrap();

    // A new node is not in the tree until it is updated.
    let added = doc.create_element("section").unwrap();
    added.append_child(&doc.create_text("two")).unwrap();
    find(&doc, "#a").insert_before(&added, Some(&find(&doc, "#p"))).unwrap();
    assert!(tree.renderer(&added).is_none());
    tree.update();
    assert_eq!(body_outline(&tree), "BlockFlow div\n  BlockFlow section\n    Text \"two\"\n  BlockFlow p\n    Text \"one\"\n");
    assert_eq!(tree.renderer(&find(&doc, "#a")), Some(a));

    // A style that fits the renderer is given to it. The style is the document's at once, the tree's after an update.
    find(&doc, "#p").set_attribute("style", "color: rgb(1, 2, 3)").unwrap();
    assert_eq!(cssstyle::computed_value(&find(&doc, "#p"), "color").unwrap(), "rgb(1, 2, 3)");
    assert_eq!(p.style("color").unwrap(), "rgb(0, 0, 0)");
    tree.update();
    assert_eq!(p.style("color").unwrap(), "rgb(1, 2, 3)");

    // Another display needs another renderer.
    find(&doc, "#p").set_attribute("style", "display: flex").unwrap();
    tree.update();
    assert!(!p.exists());
    assert_eq!(tree.renderer(&find(&doc, "#p")).unwrap().kind(), Some(RenderKind::FlexibleBox));

    find(&doc, "#a").set_attribute("style", "display: none").unwrap();
    tree.update();
    assert_eq!(body_outline(&tree), "");
}

#[test]
fn an_update_follows_text_style_sheets_and_the_viewport() {
    let doc = page(
        "<style id=s>p { width: 10vw } @media (max-width: 500px) { p { display: inline } }</style><p id=p>one</p>",
    );
    let tree = RenderTree::build(&doc).unwrap();
    let p = tree.renderer(&find(&doc, "#p")).unwrap();
    assert_eq!(p.style("width").unwrap(), "80px");

    find(&doc, "#p").first_child().unwrap().set_text_content("three").unwrap();
    tree.update();
    assert_eq!(p.children()[0].text().unwrap(), "three");

    find(&doc, "#s").set_text_content("p::before { content: 'x' } @media (max-width: 500px) { p { display: inline } }").unwrap();
    tree.update();
    assert_eq!(body_outline(&tree), "BlockFlow p\n  Inline p::before\n    TextFragment \"x\"\n  Text \"three\"\n");

    cssstyle::set_viewport(&doc, 400, 600);
    tree.update();
    assert_eq!(tree.renderer(&find(&doc, "#p")).unwrap().kind(), Some(RenderKind::Inline));
}

#[test]
fn changes_that_move_blocks_in_and_out_of_inlines_keep_the_tree_well_formed() {
    let html = "<span id=s>a<b id=b>b</b>c</span>";
    let doc = page(html);
    let tree = RenderTree::build(&doc).unwrap();
    let initial = body_outline(&tree);
    for style in ["display: block", "display: inline", "display: block; float: left", "display: table-cell", ""] {
        find(&doc, "#b").set_attribute("style", style).unwrap();
        tree.update();
        // Here the updated tree is the tree a new document gets. (After other edits an anonymous box can remain.)
        let fresh = page(&html.replace("id=b", &format!("id=b style='{style}'")));
        assert_eq!(body_outline(&tree), body_outline(&RenderTree::build(&fresh).unwrap()), "after {style:?}");
    }
    assert_eq!(body_outline(&tree), initial);
}

#[test]
fn a_document_outlives_its_tree_and_a_handle_its_renderer() {
    let doc = page("<p>x</p>");
    let tree = RenderTree::build(&doc).unwrap();
    let p = tree.renderer(&find(&doc, "p")).unwrap();
    drop(tree);
    assert!(!p.exists());
    assert_eq!(cssstyle::computed_value(&find(&doc, "p"), "display").unwrap(), "block");
    // The tree keeps the document's nodes alive, not the other way round.
    let tree = RenderTree::build(&doc).unwrap();
    drop(doc);
    assert_eq!(body_outline(&tree), "BlockFlow p\n  Text \"x\"\n");
}

/// Documents with one feature each that has renderer, style or stage code of its own.
const CONTENT: [&str; 53] = [
    "<div style='overflow:scroll;height:10px'><p>x</p></div>",
    "<div style='columns:2'>a<h2 style='column-span: all'>b</h2>c</div>",
    "<div style='filter: blur(2px); opacity:.5'>f</div>",
    "<div style='position:fixed;top:0'>f</div>",
    "<div style='transform:rotate(3deg);will-change:transform'>f</div>",
    "<div style='position:sticky;top:0'>f</div>",
    "<div style='clip-path:circle(4px)'>f</div>",
    "<div style='mask:linear-gradient(red,blue);mix-blend-mode:multiply'>f</div>",
    "<table><caption>c</caption><colgroup><col></colgroup><thead><tr><th>h</thead><tr><td colspan=2>d</table>",
    "<input value=x placeholder=y>",
    "<input type=checkbox><input type=radio>",
    "<input type=range>",
    "<input type=file>",
    "<input type=search>",
    "<input type=number><input type=color><input type=date><input type=password value=x>",
    "<textarea>t</textarea>",
    "<select><option>a</select>",
    "<select multiple><option>b</select>",
    "<button>b</button><input type=submit>",
    "<progress></progress>",
    "<meter value=.5></meter>",
    "<details open><summary>s</summary>d</details>",
    "<fieldset><legend>l</legend>f</fieldset>",
    "<canvas></canvas>",
    "<iframe></iframe>",
    "<object>f</object><embed>",
    "<img src=a.png alt=x width=3>",
    "<ruby>r<rt>t</rt></ruby>",
    "<div style='-webkit-box-reflect:below'>f</div>",
    "<svg width=10 height=10><text>t<tspan>u</tspan></text></svg>",
    "<svg width=10 height=10><g><circle r=3 /><path d='M0 0L1 1'/><rect width=3 height=3 /></g></svg>",
    "<svg width=10 height=10><defs><linearGradient id=g><stop/></linearGradient><mask id=k><rect/></mask><clipPath id=c><rect/></clipPath><filter id=f><feFlood/></filter><pattern id=p><rect/></pattern><marker id=m><rect/></marker></defs><circle r=3 fill='url(#g)' mask='url(#k)' clip-path='url(#c)' filter='url(#f)'/><use href='#g'/></svg>",
    "<svg><foreignObject><p>x</p></foreignObject><image href=a.png /><textPath>x</textPath><svg></svg></svg>",
    "<div style='float:left'>f</div>x<div style='position:absolute'>a</div>",
    "<div style='display:grid;grid-template:1fr/1fr'><p>a</p>b</div>",
    "<div style='display:grid-lanes;grid-template-columns:1fr 1fr;grid-lanes-direction:row'><p style='align-self:end'>a</p>b</div>",
    "<div style='background:url(a.png) fixed;border-image:url(b.png);list-style:url(c.png);cursor:pointer'>x</div>",
    "<style>@keyframes k{to{opacity:0}}</style><div style='animation:k 1s;transition:color 1s'>x</div>",
    "<div style='anchor-name:--a'>x</div><div style='position:absolute;position-anchor:--a;top:anchor(bottom);position-try-fallbacks:flip-block'>y</div>",
    "<div style='overflow:auto;scroll-snap-type:y mandatory'><p style='scroll-snap-align:start'>x</p></div>",
    "<div style='container-type:size'>x</div><div style='contain:strict;content-visibility:auto'>y</div>",
    "<q>a<q>b</q></q>",
    "<ol><li>a<li>b</ol>",
    "<div style='writing-mode:vertical-rl'><span style='text-combine-upright:all'>12</span></div>",
    "<dialog open>x</dialog><div popover>x</div>",
    "<marquee>x</marquee><hr><wbr><br>",
    "<div style='display:-webkit-box;-webkit-line-clamp:2'>x</div>",
    "<style>::-webkit-scrollbar{width:3px}</style><div style='overflow:scroll;resize:both'>x</div>",
    "<div dir=rtl>x<bdo dir=ltr>y</bdo></div><p style='text-transform:capitalize;-webkit-text-security:disc'>word</p>",
    "<div style='view-transition-name:a;perspective:3px;backface-visibility:hidden'>x</div>",
    "<a href=# style='outline:auto'>x</a>",
    "<div style='display:inline-flex'>x<b>y</b></div><div style='display:inline-table'>x</div>",
    "<style>p::first-letter{color:red;float:left}p::first-line{color:blue}</style><p>word</p>",
];

#[test]
fn every_kind_of_content_can_be_built_updated_and_torn_down_without_layout() {
    for content in CONTENT {
        let doc = page(&format!("<main>{content}</main>"));
        let main = find(&doc, "main");
        let tree = RenderTree::build(&doc).unwrap();
        let built = tree.outline();
        assert!(built.starts_with("View\n  BlockFlow html\n    BlockFlow body\n      BlockFlow main\n"), "{content}: {built}");
        // An update without a change, and one that only changes style, replace nothing.
        let renderer = tree.renderer(&main).unwrap();
        tree.update();
        main.set_attribute("style", "color: red; font-size: 30px").unwrap();
        tree.update();
        assert!(renderer.exists(), "{content}");
        assert_eq!(tree.outline(), built, "{content}");
        // What was hidden comes back as it was.
        main.set_attribute("style", "display: none").unwrap();
        tree.update();
        assert!(tree.renderer(&main).is_none(), "{content}");
        main.set_attribute("style", "").unwrap();
        tree.update();
        assert_eq!(tree.outline(), built, "{content}");
        // Removing a node and resizing the viewport, and a second tree after the first.
        main.remove_child(&main.first_child().unwrap()).unwrap();
        cssstyle::set_viewport(&doc, 400, 600);
        tree.update();
        let updated = tree.outline();
        drop(tree);
        assert_eq!(RenderTree::build(&doc).unwrap().outline(), updated, "{content}");
    }
}

#[test]
fn form_controls_tables_and_svg_have_kinds_of_their_own() {
    let doc = page(
        "<table><caption>c</caption><tr><td>d</table><input><input type=range><input type=file><textarea></textarea>
        <select></select><select multiple></select><button>b</button><progress></progress><img alt=''>
        <svg><text><tspan>u</tspan></text><circle r=3 /></svg>",
    );
    let tree = RenderTree::build(&doc).unwrap();
    for (selector, kind) in [
        ("table", RenderKind::Table),
        ("caption", RenderKind::TableCaption),
        ("tbody", RenderKind::TableSection),
        ("tr", RenderKind::TableRow),
        ("td", RenderKind::TableCell),
        ("input", RenderKind::TextControlSingleLine),
        ("input[type=range]", RenderKind::Slider),
        ("input[type=file]", RenderKind::FileUploadControl),
        ("textarea", RenderKind::TextControlMultiLine),
        ("select", RenderKind::MenuList),
        ("select[multiple]", RenderKind::ListBox),
        ("button", RenderKind::Button),
        ("progress", RenderKind::Progress),
        ("img", RenderKind::Image),
        ("svg", RenderKind::SvgRoot),
        ("text", RenderKind::SvgText),
        ("tspan", RenderKind::SvgTspan),
        ("circle", RenderKind::SvgEllipse),
    ] {
        assert_eq!(tree.renderer(&find(&doc, selector)).and_then(|r| r.kind()), Some(kind), "{selector}");
    }
}
