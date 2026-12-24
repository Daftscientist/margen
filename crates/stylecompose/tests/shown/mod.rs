//! What a render tree shows, for comparing an updated tree with the tree of a new document.
//!
//! WebKit does not undo everything an earlier state of the document left in the tree. [`shown`] leaves out these leftovers,
//! which change nothing on the page, and nothing else:
//!
//! - **An anonymous block that is alone in its container.** CSS requires one around inline content that has a block beside it.
//!   When the block leaves, the anonymous block may stay. Its content is moved up. An anonymous block that has a block or
//!   another anonymous block with content beside it is compared, because their lines stay apart. So is every other anonymous
//!   box: table parts, flex and grid items, ruby, columns.
//! - **On which side of the start of an anonymous block a floating or absolutely positioned box is.** It comes before the
//!   first line either way, so it is moved out. One that comes after content is compared where it is.
//! - **Collapsible white space at the start or end of a line**: with no inline content before it, or none after it. White
//!   space between two texts, inline boxes, images, controls or inline blocks is compared, and so is white space that the
//!   `white-space` property preserves.
//! - **Whether a text is a text fragment.** A text whose first letter had its own box stays a `TextFragment`, of all of the
//!   text, when `::first-letter` no longer applies. What the text says is compared.

use rendertree::{RenderKind, Renderer};

/// A renderer, with what decides whether it shows.
struct Shown {
    /// Its line in the outline, without the indentation.
    line: String,
    kind: RenderKind,
    anonymous: bool,
    /// On the lines of its container, like text, rather than a block of its own.
    inline: bool,
    /// Takes a place between its siblings: not floating, not absolutely positioned, and not a list marker outside its item.
    in_flow: bool,
    /// Text of nothing but white space that collapses.
    collapsible_space: bool,
    children: Vec<Shown>,
}

/// The outline of a tree without the leftovers above.
pub fn shown(root: &Renderer) -> String {
    let outline = root.outline();
    let tree = Shown::read(root, &mut outline.lines());
    let mut out = String::new();
    tree.without_unseen_space(false, false).without_unneeded_blocks().with_leading_boxes_moved_out().write(0, &mut out);
    out
}

impl Shown {
    /// The renderer and everything below it. `lines` are the lines of its outline.
    fn read<'a>(renderer: &Renderer, lines: &mut impl Iterator<Item = &'a str>) -> Shown {
        let line = lines.next().expect("a line for every renderer").trim_start();
        let kind = renderer.kind().unwrap();
        let anonymous = renderer.is_anonymous();
        let text = renderer.text();
        let is = |property: &str, value: &str| renderer.style(property).unwrap() == value;
        let in_flow = match kind {
            RenderKind::ListMarker => is("list-style-position", "inside"),
            _ if anonymous || text.is_some() => true,
            _ => is("float", "none") && !is("position", "absolute") && !is("position", "fixed"),
        };
        let is_space = text.is_some_and(|text| text.chars().all(|c| matches!(c, ' ' | '\t' | '\n' | '\r' | '\u{c}')));
        Shown {
            line: line.strip_prefix("TextFragment ").map_or(line.to_string(), |text| format!("Text {text}")),
            kind,
            anonymous,
            inline: renderer.is_inline(),
            in_flow,
            collapsible_space: is_space && is("white-space-collapse", "collapse"),
            children: renderer.children().iter().map(|child| Shown::read(child, lines)).collect(),
        }
    }

    fn is_anonymous_block(&self) -> bool {
        self.anonymous && self.kind == RenderKind::BlockFlow
    }

    /// Whether its children are blocks and lines, not table parts or flex or grid items.
    fn is_block_container(&self) -> bool {
        use RenderKind::*;
        matches!(self.kind, BlockFlow | ListItem | TableCell | TableCaption | MultiColumnFlow | View)
    }

    /// Whether it puts something on a line or takes a place of its own. An anonymous block around nothing but floating and
    /// absolutely positioned boxes does not.
    fn takes_place(&self) -> bool {
        if self.is_anonymous_block() { self.children.iter().any(|child| child.in_flow) } else { self.in_flow }
    }

    fn without_unneeded_blocks(mut self) -> Shown {
        self.children = self.children.into_iter().map(Shown::without_unneeded_blocks).collect();
        let taking_place = self.children.iter().filter(|child| child.takes_place()).count();
        if self.is_block_container() {
            let unneeded = |child: &Shown| child.is_anonymous_block() && (taking_place == 1 || !child.takes_place());
            self.children = self.children.into_iter().flat_map(|child| if unneeded(&child) { child.children } else { vec![child] }).collect();
        }
        self
    }

    /// `before` and `after` say whether the lines this renderer is on have content before and after it.
    fn without_unseen_space(mut self, before: bool, after: bool) -> Shown {
        // An inline box continues the lines it is on; every other box starts its own.
        let (before, after) = (before && self.kind == RenderKind::Inline, after && self.kind == RenderKind::Inline);
        // Whether a sibling is content of the same line. `None` when it does not decide that, and the next one has to.
        let on_line = |sibling: &Shown| (sibling.in_flow && !sibling.collapsible_space).then_some(sibling.inline && sibling.line != "LineBreak br");
        let sides: Vec<(bool, bool)> = (0..self.children.len())
            .map(|i| {
                let (earlier, later) = (&self.children[..i], &self.children[i + 1..]);
                (earlier.iter().rev().find_map(on_line).unwrap_or(before), later.iter().find_map(on_line).unwrap_or(after))
            })
            .collect();
        self.children = (self.children.into_iter().zip(sides))
            .filter(|(child, (before, after))| !child.collapsible_space || (*before && *after))
            .map(|(child, (before, after))| child.without_unseen_space(before, after))
            .filter(|child| !child.is_anonymous_block() || !child.children.is_empty())
            .collect();
        self
    }

    fn with_leading_boxes_moved_out(mut self) -> Shown {
        let is_block_container = self.is_block_container();
        let mut children = Vec::new();
        for mut child in self.children.into_iter().map(Shown::with_leading_boxes_moved_out) {
            if is_block_container && child.is_anonymous_block() {
                let first_in_flow = child.children.iter().position(|c| c.in_flow).unwrap_or(child.children.len());
                children.extend(child.children.drain(..first_in_flow));
                if child.children.is_empty() {
                    continue;
                }
            }
            children.push(child);
        }
        self.children = children;
        self
    }

    fn write(&self, depth: usize, out: &mut String) {
        out.push_str(&"  ".repeat(depth));
        out.push_str(&self.line);
        out.push('\n');
        self.children.iter().for_each(|child| child.write(depth + 1, out));
    }
}

fn node(line: &str, kind: RenderKind, children: Vec<Shown>) -> Shown {
    let inline = matches!(kind, RenderKind::Text | RenderKind::Inline);
    Shown { line: line.into(), kind, anonymous: line == "anonymous", inline, in_flow: line != "float", collapsible_space: false, children }
}

/// Two anonymous blocks put their texts on two lines, whatever is between them, so they are never read as one.
#[test]
fn only_an_anonymous_block_that_is_alone_is_left_out() {
    use RenderKind::{BlockFlow, Text};
    let written = |children: Vec<Shown>| {
        let mut out = String::new();
        node("body", BlockFlow, children).without_unneeded_blocks().with_leading_boxes_moved_out().write(0, &mut out);
        out
    };
    let lines = |text: &str| node("anonymous", BlockFlow, vec![node(text, Text, vec![])]);
    let float = || node("float", BlockFlow, vec![]);
    assert_eq!(written(vec![lines("a"), float()]), "body\n  a\n  float\n");
    assert_eq!(written(vec![lines("a"), float(), lines("b")]), "body\n  anonymous\n    a\n  float\n  anonymous\n    b\n");
    assert_eq!(written(vec![lines("a"), node("p", BlockFlow, vec![])]), "body\n  anonymous\n    a\n  p\n");
    assert_eq!(written(vec![node("anonymous", BlockFlow, vec![float()]), lines("b")]), "body\n  float\n  b\n");
}
