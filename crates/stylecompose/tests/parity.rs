//! An updated tree is the tree a new document gets. Every case makes a change with a composer attached, and compares the
//! updated tree with the tree of a second document that had the change before its tree was built, by the composer and by
//! `rendertree::RenderTree`, which resolves every style and has no part in the composer's bookkeeping.

use domtree::{Document, Node, NodeKind};
use rendertree::RenderTree;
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

/// An outline without what depends on how the document got here and shows nowhere on the page. As in WebKit:
///
/// - an anonymous block that became unnecessary (around inline content whose block siblings left) may stay, so anonymous
///   boxes are left out and their content is moved up;
/// - white space at the start or end of a line may or may not have a renderer, so text that is only white space is left out
///   unless it is between two inline siblings;
/// - the text whose first letter had its own box stays a text fragment, of all of the text, when `::first-letter` no longer
///   applies.
fn without_history(outline: &str) -> String {
    // The lines, as their indentation and content.
    let mut lines: Vec<(usize, String)> = Vec::new();
    // The indentation of the anonymous boxes that the current line is inside.
    let mut anonymous: Vec<usize> = Vec::new();
    for line in outline.lines() {
        let content = line.trim_start();
        let indent = line.len() - content.len();
        while anonymous.last().is_some_and(|box_indent| indent <= *box_indent) {
            anonymous.pop();
        }
        if content.ends_with(" (anonymous)") {
            anonymous.push(indent);
            continue;
        }
        let content = content.strip_prefix("TextFragment ").map_or(content.to_string(), |text| format!("Text {text}"));
        lines.push((indent - 2 * anonymous.len(), content));
    }

    let is_white_space = |content: &str| {
        let text = content.strip_prefix("Text \"").and_then(|text| text.strip_suffix('"'));
        text.is_some_and(|text| text.replace("\\n", "").trim().is_empty())
    };
    let is_inline = |sibling: Option<&(usize, String)>| sibling.is_some_and(|(_, content)| content.starts_with("Text ") || content.starts_with("Inline "));
    let mut out = String::new();
    for (i, (indent, content)) in lines.iter().enumerate() {
        if is_white_space(content) {
            let is_sibling = |(other, content): &&(usize, String)| other < indent || (other == indent && !is_white_space(content));
            let previous = lines[..i].iter().rev().find(is_sibling).filter(|(other, _)| other == indent);
            let next = lines[i + 1..].iter().find(is_sibling).filter(|(other, _)| other == indent);
            if !is_inline(previous) || !is_inline(next) {
                continue;
            }
        }
        out.push_str(&" ".repeat(*indent));
        out.push_str(content);
        out.push('\n');
    }
    out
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
    Err(format!("{}\nfirst difference in line {}\n--- left\n{}\n--- right\n{}", &what[what.len().saturating_sub(150)..], at + 1, near(left), near(right)))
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

/// Removing a node updates no other node, so white space that got no renderer because it followed a block still has none
/// when the block has left (docs/STUBS.md, "stylecompose part 2"). It gets one when a box is made before it.
#[test]
fn white_space_after_a_block_that_leaves_waits_for_a_change_before_it() {
    let html = "<b>one</b><div id=d>block</div> <i>two</i>";
    let doc = standards_page(html);
    let composer = Composer::attach(&doc).unwrap();
    let block = find(&doc, "#d");
    let body = block.parent().unwrap();
    body.remove_child(&block).unwrap();
    composer.update();
    let has_space = || composer.outline().contains("Text \" \"");
    assert!(!has_space(), "{}", composer.outline());
    assert!(fresh_outline(&standards_page("<b>one</b> <i>two</i>"), html).contains("Text \" \""));
    body.insert_before(&doc.create_element("u").unwrap(), body.first_child().as_ref()).unwrap();
    composer.update();
    assert!(has_space(), "{}", composer.outline());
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
struct Choices<'a> {
    styles: &'a [&'a str],
    classes: &'a [&'a str],
    tags: &'a [&'a str],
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
            let before = if random.below(2) == 0 { target.first_child() } else { None };
            let _ = target.insert_before(&element, before.as_ref());
            format!("new {tag} in {name}")
        }
        3 if below < 40 => {
            let text = random.pick(&["x", " ", "\n", "two words", ""]);
            let before = if random.below(2) == 0 { target.first_child() } else { None };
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
            let _ = target.append_child(node);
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

/// Changes two documents alike. One keeps its composer all along; the other gets a new one, which builds the tree from
/// nothing, after every step.
fn random_changes(html: &str, root: &str, seed: u64, steps: usize, choices: &Choices) -> Result<(), String> {
    let mut random = Random::new(seed);
    let (kept, rebuilt) = (page(html), page(html));
    let composer = Composer::attach(&kept).unwrap();
    let mut log = Vec::new();
    for _ in 0..steps {
        for _ in 0..1 + random.below(2) {
            let mut same = random.clone();
            log.push(change(&kept, root, choices, &mut random));
            change(&rebuilt, root, choices, &mut same);
        }
        composer.update();
        let new = Composer::attach(&rebuilt).unwrap();
        compare(&without_history(&composer.outline()), &without_history(&new.outline()), &format!("seed {seed}, after: {}", log.join("; ")))?;
    }
    Ok(())
}

/// Random changes for each seed. The seeds that end in a tree a new document does not get must be exactly the `known` ones:
/// one more is a regression, and one that no longer differs has to leave the list.
fn assert_only_known_seeds_differ(seeds: std::ops::Range<u64>, steps: usize, choices: &Choices, known: &[u64]) {
    let mut differ = Vec::new();
    let mut messages = Vec::new();
    for seed in seeds {
        if let Err(message) = random_changes(FUZZ_PAGE, "#root", seed, steps, choices) {
            if !known.contains(&seed) {
                messages.push(message);
            }
            differ.push(seed);
        }
    }
    messages.truncate(10);
    assert!(differ == known, "the seeds that differ are {differ:?}, the known ones {known:?}\n{}", messages.join("\n"));
}

const FUZZ_PAGE: &str = "<!DOCTYPE html><style>.b::before{content:'x'} .a::after{content:'z'} .l::first-letter{color:red} \
     .c{counter-increment:n} .c::before{content:counter(n)} .q::before{content:open-quote} \
     .m::before{content:'y';display:block}</style><body><div id=root>a<span>b</span> <div>c</div></div>";

#[test]
fn leaving_out_history_keeps_the_rest() {
    let outline = concat!(
        "View\n",
        "  BlockFlow body\n",
        "    BlockFlow (anonymous)\n",
        "      Text \"a\"\n",
        "      Text \" \\n\"\n",
        "      Inline b\n",
        "        TextFragment \"b\"\n",
        "      Text \" \"\n",
        "    BlockFlow p\n",
    );
    let rest = "View\n  BlockFlow body\n    Text \"a\"\n    Text \" \\n\"\n    Inline b\n      Text \"b\"\n    BlockFlow p\n";
    assert_eq!(without_history(outline), rest);
}

#[test]
fn random_changes_to_blocks_and_inlines() {
    let choices = Choices {
        styles: &["", "display:block", "display:inline", "display:none", "display:flex", "display:inline-block", "position:absolute", "float:left", "color:red", "white-space:pre"],
        classes: &["", "b", "a", "m"],
        tags: &["div", "span", "p"],
    };
    // White space after a block that left, as in the test above.
    assert_only_known_seeds_differ(1..100, 40, &choices, &[16, 42, 52, 57]);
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
    }
}

/// The known differences are WebKit's (docs/STUBS.md, "stylecompose part 2"):
///
/// - 1001, 1052, 1056: the list marker is in another box. The new document is the one that is off: its marker is placed
///   before the counter in `::before` has its text, so `::before` looks empty;
/// - 1042: the marker stays in the anonymous block it had when the item had no other content;
/// - 1008: a counter is one higher than in the new document;
/// - 1070, 1083, 1098: white space after a block that left, as in the test above.
#[test]
fn random_changes_to_tables_lists_columns_and_controls() {
    assert_only_known_seeds_differ(1000..1100, 40, &special_boxes(&["", "b", "a", "c", "q", "m"]), &[1001, 1008, 1042, 1052, 1056, 1070, 1083, 1098]);
}

/// WebKit keeps the box of a first letter when something other than text comes before it, and does not always find the
/// new first letter then (the FIXME in `RenderBlock::firstLetterAndContainer`; docs/STUBS.md, "stylecompose part 2").
/// About one in four of these long random edits ends in such a tree.
#[test]
fn random_changes_with_first_letters() {
    let known = [
        2000, 2008, 2012, 2015, 2019, 2020, 2024, 2026, 2030, 2034, 2041, 2043, 2046, 2051, 2053, 2059, 2066, 2067, 2080, 2083, 2087, 2092, 2094, 2095,
        2098, 2099,
    ];
    assert_only_known_seeds_differ(2000..2100, 40, &special_boxes(&["", "b", "a", "l", "c", "q", "m"]), &known);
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
    assert!(pages.len() >= 93, "{} pages", pages.len());
    let choices = Choices {
        styles: &["", "display:block", "display:inline", "display:none", "display:flex", "position:absolute", "float:left", "color:red"],
        classes: &["", "a", "b"],
        tags: &["div", "span", "p"],
    };
    let mut failures = Vec::new();
    for (i, (name, html)) in pages.iter().enumerate() {
        fresh_outline(&page(html), name);
        if let Err(difference) = random_changes(html, "body", 5000 + i as u64, 12, &choices) {
            failures.push(format!("{name}, {difference}"));
        }
    }
    assert!(failures.is_empty(), "{} pages differ:\n{}", failures.len(), failures.join("\n"));
}
