//! An updated tree is the tree a new document gets. Every case makes a change with a composer attached, and compares the
//! updated tree with the tree of a second document that had the change before its tree was built, by the composer and by
//! `rendertree::RenderTree`, which resolves every style and has no part in the composer's bookkeeping.

mod shown;

use domtree::{Document, Node, NodeKind};
use rendertree::{RenderTree, Renderer};
use shown::shown;
use std::ops::Range;
use std::path::{Path, PathBuf};
use stylecompose::Composer;

/// A document with an 800x600 viewport.
fn page(html: &str) -> Document {
    let doc = Document::new("http://example.test/");
    cssstyle::set_viewport(&doc, 800, 600);
    markdom::parse_html_document(&doc, html).unwrap();
    doc
}

fn standards_page(html: &str) -> Document {
    page(&format!("<!DOCTYPE html>{html}"))
}

fn find(doc: &Document, selector: &str) -> Node {
    doc.node().query_selector(selector).unwrap().unwrap_or_else(|| panic!("no {selector}"))
}

/// The tree of a document that has none, built from nothing: by a new composer, and the same by `RenderTree`.
fn fresh_outline(doc: &Document, what: &str) -> String {
    let composed = Composer::attach(doc).unwrap().outline();
    let built = RenderTree::build(doc).unwrap().outline();
    assert_same(&composed, &built, &format!("the composer's first tree and RenderTree::build differ: {what}"));
    composed
}

#[track_caller]
fn assert_same(left: &str, right: &str, what: &str) {
    if let Err(difference) = compare(left, right, what) {
        panic!("{difference}");
    }
}

fn compare(left: &str, right: &str, what: &str) -> Result<(), String> {
    if left == right {
        return Ok(());
    }
    let at = left.lines().zip(right.lines()).position(|(a, b)| a != b).unwrap_or(left.lines().count().min(right.lines().count()));
    let near = |outline: &str| outline.lines().skip(at.saturating_sub(6)).take(12).collect::<Vec<_>>().join("\n");
    Err(format!("{}\nfirst difference in line {}\n--- left\n{}\n--- right\n{}", what, at + 1, near(left), near(right)))
}

#[test]
fn one_attribute_changes() {
    // The page, the element that changes, the attribute and its new value.
    let cases = [
        ("<style>p::before{content:'a'} p.x::before{content:'b'}</style><p>t</p>", "p", "class", "x"),
        ("<style>p::before{content:attr(data-t)}</style><p data-t=one>t</p>", "p", "data-t", "two"),
        ("<style>p::before{content:counter(n)} p{counter-reset:n 1} p.x{counter-reset:n 7}</style><p>t</p>", "p", "class", "x"),
        ("<style>div{counter-increment:n} div::before{content:counter(n)} .x{display:none}</style><div id=a>a</div><div id=b>b</div>", "#a", "class", "x"),
        ("<style>q{quotes:'<' '>'} q.x{quotes:'[' ']'}</style><q>t</q>", "q", "class", "x"),
        ("<style>p.x::first-letter{color:red}</style><p>Word</p>", "p", "class", "x"),
        ("<details><summary>s</summary>body</details>", "details", "open", ""),
        ("<details open><summary>s</summary>body</details>", "details", "data-n", "1"),
        ("<input type=text value=a>", "input", "type", "checkbox"),
        ("<input value=a>", "input", "value", "b"),
        ("<input type=submit value=a>", "input", "value", "b"),
        ("<input type=button value=a>", "input", "value", "b"),
        ("<input placeholder=a>", "input", "placeholder", "b"),
        ("<select><option id=o>a</select>", "#o", "label", "b"),
        ("<select multiple><option id=o>a</select>", "#o", "label", "b"),
        ("<img alt=a src=x.png>", "img", "alt", "b"),
        ("<p dir=ltr>abc</p>", "p", "dir", "rtl"),
        ("<p style='text-transform:none'>abc</p>", "p", "style", "text-transform:uppercase"),
        ("<ol><li id=a>x<li>y</ol>", "#a", "value", "7"),
        ("<ol><li>x<li>y</ol>", "ol", "start", "7"),
        ("<ul><li>x</ul>", "li", "style", "list-style:none"),
        ("<table><tr><td id=c>x</td><td>y</td></tr></table>", "#c", "colspan", "2"),
        ("<div><span id=s>x</span> <span>y</span></div>", "#s", "style", "display:none"),
        ("<div><span id=s style='display:contents'>x</span> <span>y</span></div>", "#s", "style", "display:block"),
        ("<div>a<span id=s>x</span>b</div>", "#s", "style", "display:block"),
        ("<svg width=10 height=10><defs><rect id=r width=1 height=1 /></defs><use id=u href='#r'/></svg>", "#u", "href", "#none"),
        ("<div id=d><!---->x</div>", "#d", "style", "white-space:pre"),
        ("<style>.c{container-type:inline-size} @container (width >= 0px){p{display:none}}</style><div id=d><p>x</p></div>", "#d", "class", "c"),
        ("<style>:has(> .x) + p{display:none}</style><div><i id=i></i></div><p>y</p>", "#i", "class", "x"),
        ("<style>.x{columns:2}</style><div id=d>a<p style='column-span:all'>b</p>c</div>", "#d", "class", "x"),
    ];
    for (html, selector, name, value) in cases {
        let what = format!("{html} with {name}={value:?} on {selector}");
        let doc = standards_page(html);
        let composer = Composer::attach(&doc).unwrap();
        find(&doc, selector).set_attribute(name, value).unwrap();
        composer.update();

        let new = standards_page(html);
        find(&new, selector).set_attribute(name, value).unwrap();
        assert_same(&composer.outline(), &fresh_outline(&new, &what), &what);
    }
}

/// Changes a document that has a composer, and compares its updated tree with the tree a new document gets that had the same
/// changes before.
#[track_caller]
fn assert_follows(html: &str, change: impl Fn(&Document)) {
    let kept = standards_page(html);
    let composer = Composer::attach(&kept).unwrap();
    change(&kept);
    composer.update();
    let new = standards_page(html);
    change(&new);
    fresh_outline(&new, html);
    let new = Composer::attach(&new).unwrap();
    let what = format!("{html}\n--- all of the updated tree\n{}--- all of the new tree\n{}", composer.outline(), new.outline());
    assert_same(&shown(&composer.root()), &shown(&new.root()), &what);
}

fn remove(doc: &Document, selector: &str) {
    let node = find(doc, selector);
    node.parent().unwrap().remove_child(&node).unwrap();
}

fn set_style(doc: &Document, selector: &str, style: &str) {
    find(doc, selector).set_attribute("style", style).unwrap();
}

/// Puts new content before an element, or last in its parent.
fn insert(doc: &Document, parent: &str, before: Option<&str>, new: &Node) {
    find(doc, parent).insert_before(new, before.map(|before| find(doc, before)).as_ref()).unwrap();
}

/// White space has a renderer only where it can be seen, which what comes before it decides.
#[test]
fn white_space_follows_what_comes_before_it() {
    // Between two words once the block between them has left, or no longer takes part in the flow.
    let html = "<b>one</b><div id=d>block</div> <i>two</i>";
    assert_follows(html, |doc| remove(doc, "#d"));
    assert_follows(html, |doc| set_style(doc, "#d", "float:left"));
    assert_follows(html, |doc| set_style(doc, "#d", "position:absolute"));
    assert_follows(html, |doc| set_style(doc, "#d", "display:none"));
    // The other way round.
    assert_follows("<b>one</b><div id=d style='float:left'>block</div> <i>two</i>", |doc| set_style(doc, "#d", ""));
    // First in the line once the word before it has left.
    assert_follows("<p><b id=d>one</b> <i>two</i></p>", |doc| remove(doc, "#d"));
    // More of it, with boxes between that do not matter.
    assert_follows("<b>one</b><div id=d>x</div> <i style='float:left'>f</i> <u style='display:none'>n</u> <i>two</i>", |doc| remove(doc, "#d"));
    // In an element that makes no box, and in one whose text gets a box for its colour.
    assert_follows("<b>one</b><div id=d>x</div><s style='display:contents'> <i>two</i></s>", |doc| remove(doc, "#d"));
    assert_follows("<b>one</b><div id=d>x</div><s style='display:contents;color:red'> <i>two</i></s>", |doc| remove(doc, "#d"));
    assert_follows("<b>one</b><s style='display:contents'><div id=d>x</div></s> <i>two</i>", |doc| remove(doc, "#d"));
    // Beside the ::after of an element that makes no box.
    assert_follows("<style>.a::after{content:'z'}</style><span><s id=d style='display:contents'> w<table>w</table></s><button> w</button>x</span>", |doc| find(doc, "#d").set_attribute("class", "a").unwrap());
    // After generated content.
    assert_follows("<style>p::before{content:'x'}</style><p><i id=d style='display:block'>b</i> <i>two</i></p>", |doc| remove(doc, "#d"));
    let html = "<style>.m::before{content:'y';display:block}</style><p id=d class=m> <i>two</i></p>";
    assert_follows(&html.replace("<p", "a<span").replace("</p", "</span"), |doc| find(doc, "#d").set_attribute("class", "").unwrap());
    assert_follows(html, |doc| find(doc, "#d").set_attribute("class", "").unwrap());
}

#[test]
fn a_box_out_of_the_flow_is_beside_the_text_before_it() {
    for style in ["float:left", "position:absolute"] {
        // The box leaves the flow after a text, between two texts, and before a text.
        for html in ["text<div id=d>box</div><p>block</p>", "a<div id=d>x</div>b", "<i style='float:left'>f</i>a<div id=d>x</div>b", "<div id=d>x</div>text<p>block</p>", "<p>block</p><div id=d>x</div>text<p>block</p>"] {
            assert_follows(html, |doc| set_style(doc, "#d", style));
        }
        // It returns to the flow.
        for html in ["text<div id=d>box</div><p>block</p>", "a<div id=d>x</div>b", "<p>block</p>a<div id=d>x</div>b"] {
            let html = html.replace("id=d", &format!("id=d style='{style}'"));
            assert_follows(&html, |doc| set_style(doc, "#d", ""));
        }
        // Text is put before a box that is out of the flow already, or leaves from before it.
        for html in ["<div id=d>box</div><p>block</p>", "<p>block</p><div id=d>box</div><p>block</p>", "<p>block</p><div id=d>box</div>text"] {
            let html = html.replace("id=d", &format!("id=d style='{style}'"));
            assert_follows(&html, |doc| insert(doc, "body", Some("#d"), &doc.create_text("text")));
            assert_follows(&html.replace("<div id=d", "<b id=b>x</b><div id=d"), |doc| remove(doc, "#b"));
        }
        // A block between a text and the box comes and goes.
        let html = format!("text<p id=p>block</p><div id=d style='{style}'>box</div>text<p>block</p>");
        assert_follows(&html, |doc| remove(doc, "#p"));
        assert_follows(&html, |doc| insert(doc, "body", Some("#d"), &doc.create_element("p").unwrap()));
        assert_follows(&html.replace("id=p", "id=p style='column-span:all'").replace("text<p id", "<style>body{columns:2}</style>text<p id"), |doc| remove(doc, "#p"));
    }
}

#[test]
fn texts_share_a_line_when_the_block_between_them_leaves() {
    for html in ["a<div id=d>x</div>b", "a<div id=d>x</div>b<p>c</p>", "<p>c</p>a<div id=d>x</div>b", "<i style='float:left'>f</i>a<div id=d>x</div>b"] {
        assert_follows(html, |doc| remove(doc, "#d"));
        assert_follows(html, |doc| set_style(doc, "#d", "display:none"));
        assert_follows(html, |doc| set_style(doc, "#d", "display:inline"));
        assert_follows(html, |doc| insert(doc, "body", Some("#d"), &doc.create_element("p").unwrap()));
    }
}

/// A quotation mark depends on the quotes before it, and nothing else tells it that one of them left.
#[test]
fn quotes_follow_the_quotes_before_them() {
    assert_follows("<q id=a>one <q id=b>two</q></q> <q>three</q>", |doc| remove(doc, "#a"));
    let html = "<style>.o::before{content:open-quote}</style><p id=a class=o>one</p><p id=b class=o>two</p><p class=o>three</p>";
    assert_follows(html, |doc| remove(doc, "#a"));
    assert_follows(html, |doc| remove(doc, "#b"));
    assert_follows(html, |doc| set_style(doc, "#a", "contain:style"));
    assert_follows(html, |doc| find(doc, "#a").set_attribute("class", "").unwrap());
    assert_follows(&html.replace("<style>", "<style>p::first-letter{color:red}"), |doc| remove(doc, "#a"));
}

/// Text on each side of a box that is out of the flow is an item of its own in a grid.
#[test]
fn text_in_a_grid_stays_on_its_side_of_a_box_out_of_the_flow() {
    for display in ["grid", "flex"] {
        let html = format!("<div style='display:{display}'>one<b id=b style='position:absolute'><i id=i>x</i></b>two</div>");
        assert_follows(&html, |doc| set_style(doc, "#b", "position:absolute;display:ruby"));
        assert_follows(&html, |doc| set_style(doc, "#b", "position:absolute;display:none"));
        assert_follows(&html, |doc| remove(doc, "#b"));
        assert_follows(&html.replace(" style='position:absolute'", ""), |doc| set_style(doc, "#b", "position:absolute"));
    }
}

/// A ruby box that is a block (here because it is positioned) has its content in anonymous ruby boxes, with the ruby elements
/// inside it between them.
#[test]
fn a_ruby_block_keeps_the_order_of_its_content() {
    let ruby = |content: &str| format!("<ruby id=p style='position:absolute'>{content}</ruby>");
    assert_eq!(
        shown_body(&ruby("a<ruby>b</ruby>c")),
        ["BlockFlow ruby", "  Inline (anonymous)", "    Inline (anonymous)", "      Text \"a\"", "  Inline ruby", "    Inline (anonymous)", "      Text \"b\"", "  Inline (anonymous)", "    Inline (anonymous)", "      Text \"c\""]
    );
    let new = |doc: &Document, tag: &str| doc.create_element(tag).unwrap();
    for style in ["", ";columns:2"] {
        let ruby = |content: &str| ruby(content).replace("absolute'", &format!("absolute{style}'"));
        for tag in ["ruby", "rt", "b", "div"] {
            for before in [None, Some("#d"), Some("#e")] {
                assert_follows(&ruby("<i id=e>a</i><ruby id=d>b</ruby>c"), |doc| insert(doc, "#p", before, &new(doc, tag)));
                assert_follows(&ruby("a<rt>x</rt><i id=d>b</i><i id=e>c</i>d"), |doc| insert(doc, "#p", before, &new(doc, tag)));
            }
        }
        assert_follows(&ruby("a<ruby id=d>b</ruby>c"), |doc| remove(doc, "#d"));
        assert_follows(&ruby("a<ruby id=d>b</ruby><rt>c</rt>"), |doc| remove(doc, "#d"));
        assert_follows(&ruby("<ruby id=d>b</ruby>c"), |doc| remove(doc, "#d"));
        assert_follows(&ruby("a<ruby id=d>b</ruby>c"), |doc| set_style(doc, "#d", "position:absolute"));
    }
}

/// A table inside the anonymous cell of another table does not take what is put before its rows.
#[test]
fn content_before_a_table_inside_an_anonymous_cell_stays_in_the_cell() {
    for outer in ["table-row", "table-row-group", "table"] {
        for inner in ["table-row", "table-cell", "table-row-group"] {
            let html = format!("<div id=p style='display:{outer}'>c<span id=d style='display:{inner}'>w</span></div>");
            for tag in ["fieldset", "b"] {
                assert_follows(&html, |doc| insert(doc, "#p", Some("#d"), &doc.create_element(tag).unwrap()));
            }
        }
    }
}

/// The `::after` of an element without a box comes after everything in it, however deep.
#[test]
fn after_content_of_an_element_without_a_box_stays_last() {
    let html = "<style>.a::after{content:'z'}</style><div id=p class=a style='display:contents'><s id=q style='display:contents'><u id=d>x</u></s></div>y";
    for tag in ["b", "div"] {
        assert_follows(html, |doc| insert(doc, "#q", None, &doc.create_element(tag).unwrap()));
        assert_follows(html, |doc| insert(doc, "#p", None, &doc.create_element(tag).unwrap()));
    }
    assert_follows(html, |doc| insert(doc, "#q", None, &doc.create_text("w")));
    assert_follows(html, |doc| set_style(doc, "#d", "display:block"));
}

/// Columns are made for content, and go with it.
#[test]
fn columns_follow_their_content() {
    // The columns of a button are in the box around its content.
    for style in ["columns:2", "columns:2;display:list-item"] {
        let html = format!("<button id=p style='{style}'><b id=d>x</b>y</button>");
        assert_follows(&html, |doc| remove(doc, "#d"));
        assert_follows(&html, |doc| insert(doc, "#p", None, &doc.create_element("p").unwrap()));
        assert_follows(&html, |doc| insert(doc, "#p", Some("#d"), &doc.create_element("p").unwrap()));
        assert_follows(&html, |doc| find(doc, "#p").set_text_content("").unwrap());
        assert_follows(&format!("<ul><li><div id=p style='{style}'>x</div>y</ul>"), |doc| find(doc, "#p").set_text_content(" ").unwrap());
    }
    // A box out of the flow is not in them, and one that spans them is beside them.
    assert_follows("<div style='columns:2'> <b id=d>x</b></div>", |doc| set_style(doc, "#d", "position:absolute"));
    assert_follows("<div style='columns:2'><p id=d>x</p><b>y</b></div>", |doc| set_style(doc, "#d", "column-span:all"));
    assert_follows("<div id=p style='columns:2'><b id=d>x</b></div>", |doc| remove(doc, "#d"));
    assert_follows("<div id=p style='columns:2'><b id=d>x</b> </div>", |doc| remove(doc, "#d"));
    assert_follows("<div id=p style='columns:2'></div>", |doc| insert(doc, "#p", None, &doc.create_text("x")));
    assert_follows("<div id=p style='columns:2'><p id=d>x</p><p style='column-span:all'>y</p></div>", |doc| remove(doc, "#d"));
    let doc = standards_page("<div id=p style='columns:2'><b id=d>x</b></div>");
    let composer = Composer::attach(&doc).unwrap();
    remove(&doc, "#d");
    composer.update();
    insert(&doc, "#p", None, &doc.create_text("x"));
    composer.update();
    let new = Composer::attach(&standards_page("<div id=p style='columns:2'>x</div>")).unwrap();
    assert_same(&shown(&composer.root()), &shown(&new.root()), "columns that are empty for a while");
}

/// Ruby text stands over the base before it. Inline content between two of them shares a base, and ruby text without one gets an
/// empty base.
#[test]
fn ruby_bases_follow_their_content() {
    for style in ["", "display:grid"] {
        let assert_follows = |html: &str, change: &dyn Fn(&Document)| assert_follows(&format!("<p style='{style}'><ruby id=r>{html}</ruby></p>"), change);
        let html = "<i id=a>a</i><rt id=t>1</rt><i id=b>b</i><i id=c>c</i><rt id=u>2</rt>";
        for selector in ["#a", "#t", "#b", "#c", "#u"] {
            assert_follows(html, &|doc| remove(doc, selector));
            for tag in ["b", "rt"] {
                assert_follows(html, &|doc| {
                    let new = doc.create_element(tag).unwrap();
                    let _ = new.append_child(&doc.create_text("w"));
                    insert(doc, "#r", Some(selector), &new);
                });
            }
        }
        assert_follows(html, &|doc| {
            remove(doc, "#b");
            remove(doc, "#c");
        });
        assert_follows("a<rt id=t>1</rt>", &|doc| {
            let text = find(doc, "#r").first_child().unwrap();
            text.set_text_content(" ").unwrap();
        });
        assert_follows("<rt id=t>1</rt>", &|doc| remove(doc, "#t"));
    }
}

/// White space stays with the text before it, and gets no cell of the row behind it.
#[test]
fn white_space_before_a_row_stays_outside_its_table() {
    let html = "<div style='display:table-row'>a<span id=d>b</span> <div style='display:table-row'><i style='display:table-cell'>w</i></div></div>";
    assert_follows(html, |doc| remove(doc, "#d"));
    assert_follows(&html.replace("table-row'>a", "block'>a"), |doc| remove(doc, "#d"));
}

/// The boxes of a table that has no elements for them are made around what is there.
#[test]
fn anonymous_table_parts_follow_their_content() {
    // White space alone gets none.
    let doc = standards_page("<table></table>");
    let composer = Composer::attach(&doc).unwrap();
    let table = find(&doc, "table");
    let text = doc.create_text("x");
    table.append_child(&text).unwrap();
    table.append_child(&doc.create_text(" ")).unwrap();
    composer.update();
    table.remove_child(&text).unwrap();
    composer.update();
    let new = Composer::attach(&standards_page("<table> </table>")).unwrap();
    assert_same(&shown(&composer.root()), &shown(&new.root()), "white space alone in a table");

    // Parts beside each other share a table, a row group and a row, however they come together.
    let part = |display: &str| format!("<i style='display:{display}'>x</i>");
    let displays = ["table-cell", "table-row", "table-row-group"];
    for first in displays {
        for second in displays {
            let html = format!("{}<b id=b>y</b>{}", part(first), part(second));
            assert_follows(&html, |doc| remove(doc, "#b"));
            assert_follows(&html, |doc| set_style(doc, "#b", "display:none"));
            assert_follows(&html, |doc| set_style(doc, "#b", "display:table-cell"));
            for inserted in displays {
                let html = format!("{}{}", part(first).replace("<i", "<i id=first"), part(second).replace("<i", "<i id=second"));
                for place in ["#first", "#second"] {
                    assert_follows(&html, |doc| {
                        let cell = doc.create_element("u").unwrap();
                        cell.set_attribute("style", &format!("display:{inserted}")).unwrap();
                        insert(doc, "body", Some(place), &cell);
                    });
                }
            }
        }
    }
}

const FIRST_LETTER: &str = "<style>.l::first-letter{color:red} .f::first-letter{float:left}</style>";

/// The first letter is that of the first text, whatever comes, goes or moves.
#[test]
fn the_first_letter_follows_the_first_text() {
    for class in ["l", "f"] {
        let assert_follows = |html: &str, change: &dyn Fn(&Document)| assert_follows(&format!("{FIRST_LETTER}{}", html.replace("class=l", &format!("class={class}"))), change);
        // Something comes before the text that had it.
        for tag in ["div", "span", "img", "input"] {
            assert_follows("<div id=p class=l><b id=b>one</b> two</div>", &|doc| {
                let new = doc.create_element(tag).unwrap();
                let _ = new.append_child(&doc.create_text("w"));
                insert(doc, "#p", Some("#b"), &new);
            });
        }
        assert_follows("<div id=p class=l><b id=b>one</b> two</div>", &|doc| insert(doc, "#p", Some("#b"), &doc.create_text("w")));
        // The text that had it leaves, moves to the end, or changes.
        assert_follows("<div id=p class=l><b id=b>one</b><i>two</i></div>", &|doc| remove(doc, "#b"));
        assert_follows("<div id=p class=l><b id=b>one</b>two</div>", &|doc| remove(doc, "#b"));
        assert_follows("<div id=p class=l><b id=b>one</b>two</div>", &|doc| insert(doc, "#p", None, &find(doc, "#b")));
        assert_follows("<div id=p class=l><b id=b>one</b>two</div>", &|doc| set_style(doc, "#b", "position:absolute"));
        assert_follows("<div id=p class=l><b id=b>one</b>two</div>", &|doc| find(doc, "#b").set_text_content("'three'").unwrap());
        // A block inside gets one of its own, or loses it.
        assert_follows("<div id=p class=l><div id=q>one</div>two</div>", &|doc| find(doc, "#q").set_attribute("class", "l").unwrap());
        assert_follows("<div id=p class=l><div id=q class=l>one</div>two</div>", &|doc| find(doc, "#q").set_attribute("class", "").unwrap());
        assert_follows("<div id=p class=l><div id=q class=l>one</div>two</div>", &|doc| remove(doc, "#q"));
        // The block gets columns, and its text a block beside it.
        assert_follows("<div id=p class=l>one</div>", &|doc| set_style(doc, "#p", "columns:2"));
        assert_follows("<div id=p class=l>one<div id=q>two</div></div>", &|doc| remove(doc, "#q"));
        assert_follows("<div id=p class=l>one</div>", &|doc| insert(doc, "#p", None, &doc.create_element("p").unwrap()));
        // The text is in a block inside, which becomes the first or no longer is; what comes before it has no letter.
        let html = "<div id=p class=l><div id=a>one</div><div id=b>two</div></div>";
        assert_follows(html, &|doc| remove(doc, "#a"));
        assert_follows(html, &|doc| insert(doc, "#p", Some("#a"), &find(doc, "#b")));
        assert_follows(html, &|doc| set_style(doc, "#a", "display:none"));
        assert_follows(html, &|doc| set_style(doc, "#a", "position:absolute"));
        assert_follows(html, &|doc| find(doc, "#a").set_text_content(" ").unwrap());
        assert_follows(html, &|doc| find(doc, "#p").set_attribute("class", "").unwrap());
        assert_follows(html, &|doc| find(doc, "#p").set_attribute("class", if class == "l" { "f" } else { "l" }).unwrap());
        assert_follows("<div id=p class=l><i id=a style='float:left'>f</i><div>two</div></div>", &|doc| remove(doc, "#a"));
        // An empty block has the first line too, so the text behind it is not in it. Neither is that of a box of its own.
        assert_follows("<div id=p class=l><div id=a>one</div>two</div>", &|doc| find(doc, "#a").set_text_content("").unwrap());
        assert_follows("<div id=p class=l><div id=a>one</div>two</div>", &|doc| set_style(doc, "#a", "overflow:hidden"));
        assert_follows("<div id=p class=l><div id=a>one</div>two</div>", &|doc| set_style(doc, "#a", "display:table"));
        assert_follows("<div id=p class=l><span id=a>x</span> <div>two</div></div>", &|doc| find(doc, "#a").set_text_content(" ").unwrap());
    }
}

/// Generated content comes and goes before the text, and can have the first letter itself. The number of a counter is only known
/// when the tree is there, and is never split (docs/DECISIONS.md, 2026-12-29).
#[test]
fn the_first_letter_follows_generated_content() {
    let style = "<style>.l::first-letter{color:red} .b::before{content:'xy'} .c::before{content:counter(n)} .q::before{content:open-quote} \
                 .m::before{content:'y';display:block}</style>";
    let classes = ["", "b", "c", "q", "m"];
    for before in classes {
        for after in classes {
            for text in ["one", "<b>one</b>two"] {
                let html = format!("{style}<div id=p class='l {before}'>{text}</div>");
                assert_follows(&html, |doc| find(doc, "#p").set_attribute("class", &format!("l {after}")).unwrap());
                let html = format!("{style}<div class=l><p id=p class='{before}'>{text}</p></div>");
                assert_follows(&html, |doc| find(doc, "#p").set_attribute("class", after).unwrap());
            }
        }
    }
}

/// A list marker stands before the first line of its item, or at the start of the item when there is none.
#[test]
fn a_list_marker_follows_the_first_line() {
    let style = "<style>.b::before{content:'x'} .c::before{content:counter(n)} .n::before{content:counter(n,none)} .q::before{content:open-quote}</style>";
    for position in ["inside", "outside"] {
        let assert_follows = |html: &str, change: &dyn Fn(&Document)| assert_follows(&format!("{style}<ul style='list-style-position:{position}'>{html}</ul>"), change);
        for content in ["", "text", "<b>x</b>", "<a></a>", "<p>x</p>", "<p></p>", "<i style='float:left'>f</i>", "<div><p>x</p></div>", "<img>"] {
            for tag in ["div", "b"] {
                // Content comes to the start, and leaves.
                assert_follows(&format!("<li id=l>{content}<u id=u></u></li>"), &|doc| {
                    let new = doc.create_element(tag).unwrap();
                    let _ = new.append_child(&doc.create_text("w"));
                    let first = find(doc, "#l").first_child();
                    find(doc, "#l").insert_before(&new, first.as_ref()).unwrap();
                });
                assert_follows(&format!("<li id=l><{tag} id=d>w</{tag}>{content}</li>"), &|doc| remove(doc, "#d"));
                assert_follows(&format!("<li id=l><{tag} id=d>w</{tag}>{content}</li>"), &|doc| set_style(doc, "#d", "float:left"));
                assert_follows(&format!("<li id=l><{tag} id=d style='float:left'>w</{tag}>{content}</li>"), &|doc| set_style(doc, "#d", ""));
            }
            // Generated content, also such as has its text only once the tree is there.
            for class in ["b", "c", "n", "q"] {
                assert_follows(&format!("<li id=l>{content}</li>"), &|doc| find(doc, "#l").set_attribute("class", class).unwrap());
                assert_follows(&format!("<li id=l class={class}>{content}</li>"), &|doc| find(doc, "#l").set_attribute("class", "").unwrap());
                assert_follows(&format!("<li id=l class={class}><p>{content}</p></li>"), &|doc| set_style(doc, "#l", "color:red"));
            }
            assert_follows(&format!("<li id=l>{content}</li>"), &|doc| set_style(doc, "#l", "columns:2"));
        }
    }
}

/// A counter counts the elements before it, whatever anonymous boxes are around them. Text alone in such a box between two
/// elements does not hide the first of them.
#[test]
fn counters_count_across_anonymous_boxes() {
    let style = "<style>.c{counter-increment:n} .c::before{content:counter(n)}</style>";
    for html in ["<p class=c>a</p>text<p class=c>b</p>", "<b class=c>a</b> text <p class=c>b</p>", "<p class=c>a</p>text<b class=c>b</b>text<p class=c>c</p>"] {
        let composer = Composer::attach(&standards_page(&format!("{style}{html}"))).unwrap();
        let outline = composer.outline();
        for number in 1..=html.matches("class=c").count() {
            assert!(outline.contains(&format!("\"{number}\"")), "{html}: {number} is missing\n{outline}");
        }
        assert_follows(&format!("{style}{html}<div id=d></div>"), |doc| find(doc, "#d").set_attribute("class", "c").unwrap());
        assert_follows(&format!("{style}<p id=d>x</p>{html}"), |doc| find(doc, "#d").set_attribute("class", "c").unwrap());
        assert_follows(&format!("{style}<p id=d class=c>x</p>{html}"), |doc| remove(doc, "#d"));
    }
}

/// The numbers that the counters of a tree show, in tree order. The pages have no other text of digits.
fn numbers(root: &Renderer) -> String {
    let outline = shown(root);
    let texts = outline.lines().filter_map(|line| line.split('"').nth(1));
    texts.filter(|text| text.contains(|c: char| c.is_ascii_digit())).collect::<Vec<_>>().join(" ")
}

/// Makes a change to a document that has a tree, and says what is wrong when the updated tree is not the tree of a new document,
/// or shows other numbers than `expected`.
fn numbers_after<T: Updated>(html: &str, change: &dyn Fn(&Document), expected: &str) -> Result<(), String> {
    let kept = standards_page(html);
    let tree = T::attach(&kept);
    change(&kept);
    tree.update();
    let new = standards_page(html);
    change(&new);
    let new = T::attach(&new);
    let (updated, rebuilt) = (numbers(&tree.root()), numbers(&new.root()));
    if rebuilt != expected {
        return Err(format!("a new document shows {rebuilt:?}, not {expected:?}"));
    }
    if updated != rebuilt {
        return Err(format!("the updated tree shows {updated:?}, a new document {rebuilt:?}"));
    }
    compare(&shown(&tree.root()), &shown(&new.root()), html)
}

/// A page, a change to it, and the numbers that show after the change.
type NumbersCase<'a> = (&'a str, &'a str, &'a dyn Fn(&Document), &'a str);

/// Checks every case with a composer and without one, and names all that fail. The elements of the classes count one step without
/// showing the number (`i`), show the number without counting (`s`), or do both (`c`). `r` starts a reversed counter.
#[track_caller]
fn assert_numbers_follow(cases: &[NumbersCase]) {
    let style = "<style>.r{counter-reset:reversed(n)} .c,.i{counter-increment:n -1} .c::before,.s::before{content:counter(n)}</style>";
    let mut failed = Vec::new();
    for (what, html, change, expected) in cases {
        let html = format!("{style}{html}");
        for (tree, result) in [("Composer", numbers_after::<Composer>(&html, change, expected)), ("RenderTree", numbers_after::<RenderTree>(&html, change, expected))] {
            if let Err(message) = result {
                failed.push(format!("{what}, {tree}: {message}"));
            }
        }
    }
    assert!(failed.is_empty(), "{} fail:\n{}", failed.len(), failed.join("\n"));
}

fn set_class(doc: &Document, selector: &str, class: &str) {
    find(doc, selector).set_attribute("class", class).unwrap();
}

/// A new element with a class and a word in it.
fn element(doc: &Document, tag: &str, class: &str) -> Node {
    let element = doc.create_element(tag).unwrap();
    element.set_attribute("class", class).unwrap();
    element.append_child(&doc.create_text("w")).unwrap();
    element
}

/// The start of a reversed counter is the number of steps in its scope, so an element that comes or goes at the end changes the
/// numbers before it.
#[test]
fn reversed_counters_follow_their_scope() {
    let three = "<div id=r class=r><p id=a class=c>a</p><p id=b class=c>b</p><p id=c class=c>c</p></div>";
    assert_numbers_follow(&[
        ("nothing", three, &|_| {}, "3 2 1"),
        ("the last leaves", three, &|doc| remove(doc, "#c"), "2 1"),
        ("one in the middle leaves", three, &|doc| remove(doc, "#b"), "2 1"),
        ("the first leaves", three, &|doc| remove(doc, "#a"), "2 1"),
        ("two leave", three, &|doc| ["#b", "#c"].iter().for_each(|id| remove(doc, id)), "1"),
        ("the last is hidden", three, &|doc| set_style(doc, "#c", "display:none"), "2 1"),
        ("one that shows nothing at the end", three, &|doc| insert(doc, "#r", None, &element(doc, "p", "i")), "4 3 2"),
        ("one that shows nothing at the front", three, &|doc| insert(doc, "#r", Some("#a"), &element(doc, "p", "i")), "3 2 1"),
        ("one that shows nothing in the middle", three, &|doc| insert(doc, "#r", Some("#b"), &element(doc, "p", "i")), "4 2 1"),
        ("one at the end", three, &|doc| insert(doc, "#r", None, &element(doc, "p", "c")), "4 3 2 1"),
        ("one at the front", three, &|doc| insert(doc, "#r", Some("#a"), &element(doc, "p", "c")), "4 3 2 1"),
        ("one deep inside another", three, &|doc| insert(doc, "#b", None, &element(doc, "b", "i")), "4 3 1"),
        ("one after the element of the counter", three, &|doc| insert(doc, "body", None, &element(doc, "p", "i")), "4 3 2"),
        ("the last moves to the front", three, &|doc| insert(doc, "#r", Some("#a"), &find(doc, "#c")), "3 2 1"),
        ("the last moves out of the scope", &format!("<section>{three}</section><div id=o></div>"), &|doc| insert(doc, "#o", None, &find(doc, "#c")), "2 1 -1"),
        ("the last that shows nothing leaves", &three.replace("id=c class=c", "id=c class=i"), &|doc| remove(doc, "#c"), "2 1"),
        ("one more step", three, &|doc| set_style(doc, "#c", "counter-increment:n -5"), "11 10 5"),
        ("one that counts no more", three, &|doc| set_class(doc, "#c", ""), "2 1"),
        ("one that begins to count", &three.replace("id=c class=c", "id=c"), &|doc| set_class(doc, "#c", "i"), "3 2"),
        ("a counter-set", three, &|doc| set_style(doc, "#b", "counter-set:n 9"), "10 9 8"),
    ]);
}

#[test]
fn nested_reversed_counters_follow_their_own_scope() {
    let nested = "<div id=r class=r><p class=c>a</p><section><div id=s class=r><p id=b class=c>b</p><p id=c class=c>c</p></div></section><p id=d class=c>d</p></div>";
    assert_numbers_follow(&[
        ("nothing", nested, &|_| {}, "2 2 1 1"),
        ("one leaves the inner scope", nested, &|doc| remove(doc, "#c"), "2 1 1"),
        ("one leaves the outer scope", nested, &|doc| remove(doc, "#d"), "1 2 1"),
        ("one that shows nothing in the inner scope", nested, &|doc| insert(doc, "#s", None, &element(doc, "p", "i")), "2 3 2 1"),
        ("one that shows nothing in the outer scope", nested, &|doc| insert(doc, "#r", None, &element(doc, "p", "i")), "3 2 1 2"),
        ("the inner scope is gone", nested, &|doc| set_class(doc, "#s", ""), "4 3 2 1"),
        ("the inner scope comes", &nested.replace("id=s class=r", "id=s"), &|doc| set_class(doc, "#s", "r"), "2 2 1 1"),
        ("the inner scope leaves", nested, &|doc| remove(doc, "#s"), "2 1"),
        ("the outer scope is gone", nested, &|doc| set_class(doc, "#r", ""), "-1 2 1 -2"),
    ]);
    let levels = "<style>.l::before{content:counters(n,'.')}</style><div id=r class=r><p class='i l'>a</p><section class='i l'><div id=s class=r><p class='i l'>b</p></div></section></div>";
    assert_numbers_follow(&[
        ("all levels", levels, &|_| {}, "2 1 1.1"),
        ("all levels, the outer scope grows", levels, &|doc| insert(doc, "#r", None, &element(doc, "p", "i")), "3 2 2.1"),
        ("all levels, the inner scope grows", levels, &|doc| insert(doc, "#s", None, &element(doc, "p", "i")), "2 1 1.2"),
    ]);
}

#[test]
fn reversed_counters_follow_counter_reset() {
    let given = "<div id=r style='counter-reset:reversed(n) 10'><p id=a class=c>a</p><p id=b class=c>b</p><p id=c class=c>c</p></div>";
    let calculated = "<div id=r class=r><p id=a class=c>a</p><p id=b class=c>b</p></div>";
    // The number of the outer counter where the second inner one begins, and the numbers after both.
    let two = "<style>.l::before{content:counters(n,'.')}</style><div class=r><section><p id=a>a</p><p class='r l'>b</p></section><p class=c>c</p><p class=i>d</p></div>";
    assert_numbers_follow(&[
        ("two counters beside each other", &two.replace("id=a", "class=r"), &|_| {}, "3.0 2"),
        ("a counter begins beside another", two, &|doc| set_class(doc, "#a", "r"), "3.0 2"),
    ]);
    assert_numbers_follow(&[
        // A counter with a start of its own does not depend on what follows.
        ("a given start, the last leaves", given, &|doc| remove(doc, "#c"), "9 8"),
        ("a given start, one at the end", given, &|doc| insert(doc, "#r", None, &element(doc, "p", "i")), "9 8 7"),
        ("a given start, one at the front", given, &|doc| insert(doc, "#r", Some("#a"), &element(doc, "p", "i")), "8 7 6"),
        ("the start is given", calculated, &|doc| set_style(doc, "#r", "counter-reset:reversed(n) 10"), "9 8"),
        ("the start is given as 0", calculated, &|doc| set_style(doc, "#r", "counter-reset:reversed(n) 0"), "-1 -2"),
        ("the start is not given any more", &calculated.replace("class=r", "style='counter-reset:reversed(n) 0'"), &|doc| set_style(doc, "#r", "counter-reset:reversed(n)"), "2 1"),
        ("the counter is not reversed any more", calculated, &|doc| set_style(doc, "#r", "counter-reset:n"), "-1 -2"),
        ("the counter becomes reversed", &calculated.replace("class=r", "style='counter-reset:n'"), &|doc| set_style(doc, "#r", "counter-reset:reversed(n)"), "2 1"),
        ("the counter leaves", calculated, &|doc| set_class(doc, "#r", ""), "-1 -2"),
        ("a second counter of the name beside it", calculated, &|doc| insert(doc, "body", None, &element(doc, "p", "r c")), "2 1 1"),
        ("a step becomes a counter", calculated, &|doc| set_class(doc, "#a", "r"), "1"),
        ("the first of two begins a counter", "<div class=s><p id=a class=c>a</p><p class=c>b</p></div>", &|doc| set_class(doc, "#a", "r"), "0 1"),
        ("the counter begins around numbers that stay", "<div id=r><p class=c>a</p><p class=c>b</p></div>", &|doc| set_class(doc, "#r", "r"), "2 1"),
        ("a counter begins beside another and takes the numbers in it", "<div class=r><p class=r>a</p><p id=b class=c>b</p><p class=c>c</p></div>", &|doc| set_class(doc, "#b", "r c"), "2 1"),
        ("another counter only", calculated, &|doc| set_style(doc, "#b", "counter-increment:m"), "1 1"),
    ]);
}

/// `list-item` counts without a word in the style sheet, and backwards in a reversed list.
#[test]
fn the_counters_of_lists_follow_their_items() {
    let list = "<style>li::before{content:counter(list-item)}</style><ol id=l reversed><li id=a>a<li id=b>b<li id=c>c</ol>";
    let forward = list.replace(" reversed", "");
    let silent = "<style>.n::before{content:counter(list-item)}</style><ol id=l reversed><li id=a class=n>a<li id=b>b<li id=c>c</ol>";
    let other = "<style>.o{counter-increment:m}</style>";
    assert_numbers_follow(&[
        ("nothing", list, &|_| {}, "3 2 1"),
        ("the last leaves", list, &|doc| remove(doc, "#c"), "2 1"),
        ("one at the front", list, &|doc| insert(doc, "#l", Some("#a"), &element(doc, "li", "")), "4 3 2 1"),
        ("one that is no item counts at the end", list, &|doc| { let new = element(doc, "p", ""); new.set_attribute("style", "counter-increment:list-item -1").unwrap(); insert(doc, "#l", None, &new) }, "4 3 2"),
        ("an item without a number leaves", silent, &|doc| remove(doc, "#c"), "2"),
        ("an item without a number comes", silent, &|doc| insert(doc, "#l", None, &element(doc, "li", "")), "4"),
        ("the list is not reversed any more", list, &|doc| find(doc, "#l").remove_attribute("reversed").unwrap(), "1 2 3"),
        ("the list becomes reversed", &forward, &|doc| find(doc, "#l").set_attribute("reversed", "").unwrap(), "3 2 1"),
        ("the list gets a start", list, &|doc| find(doc, "#l").set_attribute("start", "9").unwrap(), "9 8 7"),
        ("an item gets a value", list, &|doc| find(doc, "#b").set_attribute("value", "9").unwrap(), "10 9 8"),
        ("an item that counts something else counts it no more", &format!("{other}{}", list.replace("id=b", "id=b class=o")), &|doc| set_class(doc, "#b", ""), "3 2 1"),
        ("an item that counts something else gets a step", &format!("{other}{}", list.replace("id=b", "id=b class=o")), &|doc| set_style(doc, "#b", "counter-increment:m list-item -4"), "6 2 1"),
    ]);
}

/// An element that counts and shows no number changes the numbers after it, also when nothing with a number comes or goes.
#[test]
fn counters_follow_elements_without_a_number() {
    let up = "<style>.c,.i{counter-increment:n!important}</style>";
    let three = format!("{up}<div id=r><p id=a class=c>a</p><p id=b class=c>b</p><p id=c class=c>c</p></div>");
    let inner = format!("{up}<div style='counter-reset:n'><section><div id=s style='counter-reset:n'><p class=i>a</p></div></section><p class=s>b</p></div>");
    assert_numbers_follow(&[
        ("at the front", &three, &|doc| insert(doc, "#r", Some("#a"), &element(doc, "p", "i")), "2 3 4"),
        ("in the middle", &three, &|doc| insert(doc, "#r", Some("#b"), &element(doc, "p", "i")), "1 3 4"),
        ("deep in the first", &three, &|doc| insert(doc, "#a", None, &element(doc, "b", "i")), "1 3 4"),
        ("the scope around it is gone", &inner, &|doc| set_style(doc, "#s", ""), "1"),
        ("the scope around it comes", &inner.replace("id=s style='counter-reset:n'", "id=s"), &|doc| set_style(doc, "#s", "counter-reset:n"), "0"),
        ("an element that starts the counter again", &three, &|doc| { let new = element(doc, "p", ""); new.set_attribute("style", "counter-reset:n 5").unwrap(); insert(doc, "#r", Some("#b"), &new) }, "1 6 7"),
        ("a list that resets another counter does not reset list-item", "<style>.v::before{content:counter(list-item)}</style><ol><li>a</li><ul id=u><p class=v>b</p></ul></ol>", &|doc| set_class(doc, "#u", "r"), "1"),
    ]);
}

/// Style containment ends the scope of what counts inside.
#[test]
fn counters_follow_style_containment() {
    let html = "<div class=r><p class=c>a</p><div id=k><p class=c>b</p></div><p class=c>c</p></div>";
    let inside = "<style>.f{counter-reset:n} .l::before{content:counters(n,'.')}</style><div class=r><p class=i>a</p><div id=k class=r style='contain:style'><p id=a class=l>b</p></div></div>";
    assert_numbers_follow(&[
        ("it comes", html, &|doc| set_style(doc, "#k", "contain:style"), "2 -1 1"),
        ("a step with it comes before a use", inside, &|doc| { let new = element(doc, "p", "i"); new.set_attribute("style", "contain:style").unwrap(); insert(doc, "#k", Some("#a"), &new) }, "1.0.-1"),
        ("a counter begins before a use inside it", inside, &|doc| insert(doc, "#k", Some("#a"), &element(doc, "p", "f")), "1.0.0"),
        ("an element begins a counter before a use inside it", &inside.replace("<p id=a", "<p id=b>b</p><p id=a"), &|doc| set_class(doc, "#b", "f"), "1.0.0"),
        ("it goes", &html.replace("id=k", "id=k style='contain:style'"), &|doc| set_style(doc, "#k", ""), "3 2 1"),
    ]);
}

/// The text of an element without a box of its own keeps the style it inherits when an element beside it changes. The composer
/// does not do this yet (docs/STUBS.md, "stylecompose part 2").
#[test]
fn text_without_a_box_of_its_own_keeps_its_style() {
    for style in ["", "li{color:green}"] {
        for beside in ["<ol id=o>w</ol>", "<div id=o>w</div>"] {
            let html = format!("<style>{style}</style><div>a<span>b{beside}<li id=l style='display:contents'>w</li></span></div>");
            assert_text_keeps_its_style::<RenderTree>(&html, &|doc| set_style(doc, "#o", "display:contents"));
            assert_text_keeps_its_style::<RenderTree>(&html, &|doc| remove(doc, "#o"));
        }
        let html = format!("<style>{style}</style><div>a<span>b<ol id=o>w</ol><li id=l>w</li></span></div>");
        assert_text_keeps_its_style::<RenderTree>(&html, &|doc| set_style(doc, "#l", "display:contents"));
    }
}

#[track_caller]
fn assert_text_keeps_its_style<T: Updated>(html: &str, change: &dyn Fn(&Document)) {
    if let Err(message) = numbers_after::<T>(html, change, "") {
        panic!("{message}");
    }
}

/// A small random number generator (xorshift), so that a failing seed fails again.
#[derive(Clone)]
struct Random(u64);

impl Random {
    fn new(seed: u64) -> Random {
        Random(seed.wrapping_mul(0x9E37_79B9_7F4A_7C15) | 1)
    }

    fn below(&mut self, limit: usize) -> usize {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        (self.0 % limit as u64) as usize
    }

    fn pick<'a>(&mut self, choices: &[&'a str]) -> &'a str {
        choices[self.below(choices.len())]
    }
}

fn descendants(node: &Node, out: &mut Vec<Node>) {
    let mut next = node.first_child();
    while let Some(child) = next {
        next = child.next_sibling();
        descendants(&child, out);
        out.push(child);
    }
}

/// What random changes choose from.
#[derive(Clone, Default)]
struct Choices<'a> {
    styles: &'a [&'a str],
    classes: &'a [&'a str],
    tags: &'a [&'a str],
    /// Whether nodes are inserted between any two others, or only first and last.
    anywhere: bool,
}

/// Where a random change inserts a node in `parent`: before the child this returns, or last.
fn place(parent: &Node, choices: &Choices, random: &mut Random) -> Option<Node> {
    let children = std::iter::successors(parent.first_child(), Node::next_sibling);
    if choices.anywhere {
        let mut children: Vec<Node> = children.collect();
        let index = random.below(children.len() + 1);
        return if index < children.len() { Some(children.swap_remove(index)) } else { None };
    }
    if random.below(2) == 0 { parent.first_child() } else { None }
}

/// Makes one random change below `root` and says what it was. The same random numbers make the same change in a document
/// of the same content. Changes the DOM refuses (an element into its own descendant) are left refused.
fn change(doc: &Document, root: &str, choices: &Choices, random: &mut Random) -> String {
    let mut nodes = Vec::new();
    let root = find(doc, root);
    descendants(&root, &mut nodes);
    let below = nodes.len();
    nodes.push(root);
    let elements: Vec<&Node> = nodes.iter().filter(|n| n.kind() == NodeKind::Element).collect();
    let target = elements[random.below(elements.len())];
    let name = target.node_name();
    match random.below(7) {
        0 => {
            let style = random.pick(choices.styles);
            target.set_attribute("style", style).unwrap();
            format!("style {style:?} on {name}")
        }
        1 => {
            let class = random.pick(choices.classes);
            target.set_attribute("class", class).unwrap();
            format!("class {class:?} on {name}")
        }
        2 if below < 40 => {
            let tag = random.pick(choices.tags);
            let element = doc.create_element(tag).unwrap();
            let _ = element.append_child(&doc.create_text("w"));
            let before = place(target, choices, random);
            let _ = target.insert_before(&element, before.as_ref());
            format!("new {tag} in {name}")
        }
        3 if below < 40 => {
            let text = random.pick(&["x", " ", "\n", "two words", ""]);
            let before = place(target, choices, random);
            let _ = target.insert_before(&doc.create_text(text), before.as_ref());
            format!("text {text:?} in {name}")
        }
        4 if below > 3 => {
            let node = &nodes[random.below(below)];
            let _ = node.parent().unwrap().remove_child(node);
            format!("remove {}", node.node_name())
        }
        5 if below > 0 => {
            let node = &nodes[random.below(below)];
            let _ = if choices.anywhere { target.insert_before(node, place(target, choices, random).as_ref()) } else { target.append_child(node) };
            format!("move {} into {name}", node.node_name())
        }
        _ => {
            let node = &nodes[random.below(nodes.len())];
            let text = random.pick(&["y", " ", "Abc def"]);
            if node.kind() == NodeKind::Element {
                return "nothing".into();
            }
            let _ = node.set_text_content(text);
            format!("the text of a node is {text:?}")
        }
    }
}

/// The changes of a series, each as the state of the random numbers before it. The changes of one step are made together, and
/// one update follows them.
type Series = Vec<Vec<Random>>;

/// What keeps the tree of a document up to date.
trait Updated {
    fn attach(doc: &Document) -> Self;
    fn update(&self);
    fn root(&self) -> Renderer;
}

impl Updated for Composer {
    fn attach(doc: &Document) -> Composer {
        Composer::attach(doc).unwrap()
    }
    fn update(&self) {
        Composer::update(self);
    }
    fn root(&self) -> Renderer {
        Composer::root(self)
    }
}

impl Updated for RenderTree {
    fn attach(doc: &Document) -> RenderTree {
        RenderTree::build(doc).unwrap()
    }
    fn update(&self) {
        RenderTree::update(self);
    }
    fn root(&self) -> Renderer {
        RenderTree::root(self)
    }
}

/// Two documents that change alike. One keeps its tree all along; the other gets a new one, built from nothing, after every step.
struct Pair<T> {
    kept: Document,
    rebuilt: Document,
    tree: T,
    log: String,
}

impl<T: Updated> Pair<T> {
    fn new(html: &str) -> Pair<T> {
        let kept = page(html);
        let tree = T::attach(&kept);
        Pair { kept, rebuilt: page(html), tree, log: String::new() }
    }

    fn change(&mut self, root: &str, choices: &Choices, random: &mut Random) {
        let mut same = random.clone();
        let before = find(&self.kept, root).serialize_node();
        let what = change(&self.kept, root, choices, random);
        change(&self.rebuilt, root, choices, &mut same);
        self.log += &format!("{before}\n    {what}\n");
    }

    /// Updates the kept tree and compares it with a new one.
    fn check(&mut self, root: &str) -> Result<(), String> {
        self.tree.update();
        self.log += "    update\n";
        let new = T::attach(&self.rebuilt);
        let what = format!("{}{}", self.log, find(&self.kept, root).serialize_node());
        compare(&shown(&self.tree.root()), &shown(&new.root()), &what)
            .map_err(|difference| format!("{difference}\n--- all of the updated tree\n{}--- all of the new tree\n{}", self.tree.root().outline(), new.root().outline()))
    }
}

/// Makes the changes of a series. The error says after which step the trees differ, and how.
fn run<T: Updated>(html: &str, root: &str, series: &Series, choices: &Choices) -> Result<(), (usize, String)> {
    let mut pair = Pair::<T>::new(html);
    for (step, changes) in series.iter().enumerate() {
        changes.iter().for_each(|random| pair.change(root, choices, &mut random.clone()));
        pair.check(root).map_err(|difference| (step, difference))?;
    }
    Ok(())
}

/// The shortest series this finds that still ends in different trees: steps and changes are left out one by one while the
/// trees still differ. The changes that are left can be other ones than before, since a change picks from the nodes there are.
fn shortened<T: Updated>(html: &str, root: &str, mut series: Series, choices: &Choices) -> String {
    let (step, mut message) = run::<T>(html, root, &series, choices).unwrap_err();
    series.truncate(step + 1);
    let mut size = series.len().div_ceil(2);
    loop {
        let mut start = 0;
        while start < series.len() {
            let mut shorter = series.clone();
            shorter.drain(start..(start + size).min(series.len()));
            match run::<T>(html, root, &shorter, choices) {
                Err((step, shorter_message)) => {
                    shorter.truncate(step + 1);
                    (series, message) = (shorter, shorter_message);
                }
                Ok(()) => start += size,
            }
        }
        if size == 1 {
            break;
        }
        size = size.div_ceil(2);
    }
    for step in 0..series.len() {
        if step < series.len() && series[step].len() == 2 {
            for left_out in [0, 1] {
                let mut shorter = series.clone();
                shorter[step].remove(left_out);
                if let Err((step, shorter_message)) = run::<T>(html, root, &shorter, choices) {
                    shorter.truncate(step + 1);
                    (series, message) = (shorter, shorter_message);
                    break;
                }
            }
        }
    }
    message
}

/// Makes random changes until the trees differ. The error is the series that ends there.
fn random_changes<T: Updated>(html: &str, root: &str, seed: u64, steps: usize, choices: &Choices) -> Result<(), Series> {
    let mut random = Random::new(seed);
    let mut pair = Pair::<T>::new(html);
    let mut series = Series::new();
    for _ in 0..steps {
        let mut changes = Vec::new();
        for _ in 0..1 + random.below(2) {
            changes.push(random.clone());
            pair.change(root, choices, &mut random);
        }
        series.push(changes);
        if pair.check(root).is_err() {
            return Err(series);
        }
    }
    Ok(())
}

/// Random changes for each seed, which must all end in the tree a new document gets. With the seeds of `ends`, nodes are inserted
/// first and last in others; with those of `anywhere`, also between them.
fn assert_no_seed_differs<T: Updated>(html: &str, ends: Range<u64>, anywhere: Range<u64>, steps: usize, choices: &Choices) {
    let mut differ = Vec::new();
    for (seeds, anywhere) in [(ends, false), (anywhere, true)] {
        let choices = Choices { anywhere, ..choices.clone() };
        for seed in seeds {
            if let Err(series) = random_changes::<T>(html, "#root", seed, steps, &choices) {
                differ.push((seed, series, choices.clone()));
            }
        }
    }
    let seeds: Vec<u64> = differ.iter().map(|(seed, ..)| *seed).collect();
    // Making a series shorter takes a while.
    let messages = differ.into_iter().take(12).map(|(seed, series, choices)| {
        format!("seed {seed}, made shorter:\n{}", shortened::<T>(html, "#root", series, &choices))
    });
    assert!(seeds.is_empty(), "{} seeds differ: {seeds:?}\n\n{}", seeds.len(), messages.collect::<Vec<_>>().join("\n\n"));
}

const FUZZ_PAGE: &str = "<!DOCTYPE html><style>.b::before{content:'x'} .a::after{content:'z'} .l::first-letter{color:red} \
     .c{counter-increment:n} .c::before{content:counter(n)} .q::before{content:open-quote} \
     .m::before{content:'y';display:block}</style><body><div id=root>a<span>b</span> <div>c</div></div>";

/// The page above, with counters in place of the rest: a reversed one, one with a given start, one that is not reversed, and elements
/// that count and show in every combination.
const COUNTER_PAGE: &str = "<!DOCTYPE html><style>.b::before{content:'x'} .r{counter-reset:reversed(n)} .g{counter-reset:reversed(n) 7} .f{counter-reset:n} \
     .c,.i{counter-increment:n -1} .j{counter-increment:n -3} .t{counter-set:n 4} .c::before,.s::before{content:counter(n)} \
     .v::before{content:counters(n,'.') ' ' counter(list-item)}</style><body><div id=root class=r>a<span class=c>b</span> <div class=c>c</div></div>";

/// What [`shown`] writes for the content of `<body>`, one renderer on each line.
fn shown_body(html: &str) -> Vec<String> {
    let composer = Composer::attach(&standards_page(html)).unwrap();
    let outline = shown(&composer.root());
    outline.lines().skip(3).map(|line| line[6..].to_string()).collect()
}

/// The comparison of the random changes must see everything that shows.
#[test]
fn white_space_between_inline_content_is_compared() {
    for content in ["<b>x</b>", "<input>", "<img src=x.png>", "<button>x</button>", "<i style='display:inline-block'>x</i>", "<wbr>"] {
        // Between two of them, and as the first or the last thing in an inline box.
        for html in [format!("{content} {content}"), format!("{content}<u> <s>x</s></u>"), format!("<u><s>x</s> </u>{content}")] {
            let body = shown_body(&html);
            assert!(body.iter().any(|line| line.trim_start() == "Text \" \""), "{html}: {body:#?}");
        }
    }
    // Preserved white space is compared wherever it is.
    assert_eq!(shown_body("<pre><b>x</b> </pre>"), ["BlockFlow pre", "  Inline b", "    Text \"x\"", "  Text \" \""]);
}

#[test]
fn white_space_at_the_ends_of_a_line_is_left_out() {
    assert_eq!(shown_body("<p><b>x</b> </p>"), ["BlockFlow p", "  Inline b", "    Text \"x\""]);
    assert_eq!(shown_body("<p><b> </b><i>x</i></p>"), ["BlockFlow p", "  Inline b", "  Inline i", "    Text \"x\""]);
    assert_eq!(shown_body("<ul><li><b>x</b> <br>"), ["BlockFlow ul", "  ListItem li", "    ListMarker ::marker", "    Inline b", "      Text \"x\"", "    LineBreak br"]);
}

#[test]
fn anonymous_boxes_that_css_requires_are_compared() {
    assert_eq!(shown_body("a<div>b</div>"), ["BlockFlow (anonymous)", "  Text \"a\"", "BlockFlow div", "  Text \"b\""]);
    assert_eq!(
        shown_body("<i style='display:table-cell'>x</i>"),
        ["Table (anonymous)", "  TableSection (anonymous)", "    TableRow (anonymous)", "      TableCell i", "        Text \"x\""]
    );
    assert_eq!(shown_body("<div style='display:flex'>x</div>"), ["FlexibleBox div", "  BlockFlow (anonymous)", "    Text \"x\""]);
}

/// The leftovers that are left out, made by the updates that leave them.
#[test]
fn leftovers_of_an_earlier_state_are_left_out() {
    let cases = [
        // The anonymous block around the text stays when the block beside it leaves.
        ("a<div id=x>b</div>", "a"),
        // The text stays a fragment when its first letter has no box any more.
        ("<p id=y class=l>word</p>", "<p>word</p>"),
    ];
    for (html, same) in cases {
        let doc = standards_page(&format!("<style>.l::first-letter {{ color: red }}</style><body>{html}"));
        let composer = Composer::attach(&doc).unwrap();
        if let Some(block) = doc.node().query_selector("#x").unwrap() {
            block.parent().unwrap().remove_child(&block).unwrap();
        } else {
            find(&doc, "#y").set_attribute("class", "").unwrap();
        }
        composer.update();
        let new = Composer::attach(&standards_page(&format!("<style></style><body>{same}"))).unwrap();
        assert_same(&shown(&composer.root()), &shown(&new.root()), html);
    }
}

fn blocks_and_inlines() -> Choices<'static> {
    Choices {
        styles: &["", "display:block", "display:inline", "display:none", "display:flex", "display:inline-block", "position:absolute", "float:left", "color:red", "white-space:pre"],
        classes: &["", "b", "a", "m"],
        tags: &["div", "span", "p"],
        ..Default::default()
    }
}

#[test]
fn random_changes_to_blocks_and_inlines() {
    let choices = blocks_and_inlines();
    assert_no_seed_differs::<Composer>(FUZZ_PAGE, 1..100, 3000..3400, 40, &choices);
}

/// Everything with its own rules for boxes, except `::first-letter`, which is below.
fn special_boxes<'a>(classes: &'a [&'a str]) -> Choices<'a> {
    Choices {
        styles: &[
            "", "display:block", "display:inline", "display:none", "display:contents", "display:flex", "display:grid", "display:table", "display:table-cell",
            "display:table-row", "display:list-item", "position:absolute", "float:left", "columns:2", "column-span:all", "display:ruby",
        ],
        classes,
        tags: &["div", "span", "p", "li", "table", "td", "input", "button", "ruby", "rt", "fieldset", "legend"],
        ..Default::default()
    }
}

#[test]
fn random_changes_to_tables_lists_columns_and_controls() {
    let choices = special_boxes(&["", "b", "a", "c", "q", "m"]);
    assert_no_seed_differs::<Composer>(FUZZ_PAGE, 1000..1100, 4000..4400, 40, &choices);
}

#[test]
fn random_changes_with_first_letters() {
    let choices = special_boxes(&["", "b", "a", "l", "c", "q", "m"]);
    assert_no_seed_differs::<Composer>(FUZZ_PAGE, 2000..2100, 6000..6400, 40, &choices);
}

/// `RenderTree::update` has no composer, and compares the whole document with its tree instead.
#[test]
fn random_changes_without_a_composer() {
    assert_no_seed_differs::<RenderTree>(FUZZ_PAGE, 0..0, 7000..7100, 40, &blocks_and_inlines());
    assert_no_seed_differs::<RenderTree>(FUZZ_PAGE, 0..0, 8000..8100, 40, &special_boxes(&["", "b", "a", "l", "c", "q", "m"]));
}

#[test]
fn random_changes_with_reversed_counters() {
    let choices = Choices {
        styles: &["", "display:block", "display:inline", "display:none", "display:contents", "display:list-item", "float:left", "contain:style", "counter-increment:list-item -2"],
        classes: &["", "b", "r", "r", "g", "f", "c", "c", "i", "i", "j", "t", "s", "v", "r c", "r v"],
        tags: &["div", "span", "p", "li", "ol", "ul"],
        ..Default::default()
    };
    assert_no_seed_differs::<RenderTree>(COUNTER_PAGE, 9100..9150, 10400..10500, 40, &choices);
    // With `display: contents` the composer can lose the style of a text, which has nothing to do with counters (docs/STUBS.md,
    // "stylecompose part 2").
    let choices = Choices {
        styles: &["", "display:block", "display:inline", "display:none", "display:list-item", "float:left", "contain:style", "counter-increment:list-item -2"],
        ..choices
    };
    assert_no_seed_differs::<Composer>(COUNTER_PAGE, 9000..9100, 10000..10400, 40, &choices);
}

/// WebKit's own render tree test pages, which the engine job compares with WebKit's expected results. Here they are input:
/// real pages, with their floats, tables, lists, counters and first letters.
fn dump_pages() -> Vec<(String, String)> {
    let dir: PathBuf = Path::new(env!("CARGO_MANIFEST_DIR")).join("../rendertree/native/Source/Margen/render-tree-dumps");
    let list = std::fs::read_to_string(dir.join("tests.txt")).unwrap();
    let names = list.lines().filter(|l| !l.is_empty() && !l.starts_with('#'));
    names.map(|name| (name.to_string(), String::from_utf8_lossy(&std::fs::read(dir.join(name)).unwrap()).into_owned())).collect()
}

#[test]
fn webkits_pages_compose_and_follow_random_changes() {
    let pages = dump_pages();
    assert!(pages.len() >= 95, "{} pages", pages.len());
    let choices = Choices {
        styles: &["", "display:block", "display:inline", "display:none", "display:flex", "position:absolute", "float:left", "color:red"],
        classes: &["", "a", "b"],
        tags: &["div", "span", "p"],
        ..Default::default()
    };
    let (mut differ, mut messages) = (Vec::new(), Vec::new());
    for (i, (name, html)) in pages.iter().enumerate() {
        fresh_outline(&page(html), name);
        if let Err(series) = random_changes::<Composer>(html, "body", 5000 + i as u64, 12, &choices) {
            differ.push(name.as_str());
            messages.push(format!("{name}, {}", shortened::<Composer>(html, "body", series, &choices)));
        }
    }
    assert!(differ.is_empty(), "the pages that differ are {differ:?}\n{}", messages.join("\n\n"));
}
