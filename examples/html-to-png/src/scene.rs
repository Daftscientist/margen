// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! From a laid-out document to the painter's input.
//!
//! Three crates each know one thing about an element: `domtree` knows the tree, `cssstyle` its computed style and
//! `boxlayout` where its box is. The painter (`boxpaint`) wants one tree of boxes with their geometry and the style
//! that painting reads. This module walks the document once and builds that tree.
//!
//! It also keeps what the painter does not want to know: the characters of each run of text and the font they were
//! laid out in, for the step that draws them.

use boxlayout::Layout;
use boxpaint::{BorderSide, BoxId, BoxKind, BoxTree, Color, Edges, InlineFragment, PaintBox, Position, Rect, TextDecoration, TextFragment};
use domtree::{Document, Node, NodeKind};
use std::collections::HashMap;
use std::rc::Rc;
use textshape::{FontCascade, FontDescription, FontRequest, ITALIC_SLOPE, NORMAL_WEIGHT, NORMAL_WIDTH};

use crate::style;

/// One run of text as it is drawn: the characters, and whether they run right to left.
pub struct TextRun {
    pub text: String,
    pub right_to_left: bool,
}

/// The runs of one text box of the tree and the font they are drawn in.
struct Text {
    font: Rc<Font>,
    runs: Vec<TextRun>,
}

/// A font as the document's style asks for it, resolved to installed fonts.
struct Font {
    cascade: FontCascade,
    /// How far the baseline is below the top of a run of text in this font.
    ascent: f32,
}

/// What the text directly inside an element looks like.
struct TextStyle {
    color: Color,
    font_size: f32,
    font: Rc<Font>,
    visible: bool,
    /// Whether tabs keep their width (`white-space: pre` and the like).
    preserves_tabs: bool,
}

/// A laid-out document, ready to paint: the painter's box tree, the text and fonts behind its text boxes, and a list
/// of what the document asks for that is not painted yet.
pub struct Scene {
    pub tree: BoxTree,
    /// For each box of the tree, by index: its text, if it is a text box.
    texts: Vec<Option<Text>>,
    /// Style the document uses that the painter does not draw yet, such as "`box-shadow` on <div>". Each is listed
    /// once.
    pub not_painted: Vec<String>,
}

impl Scene {
    /// Builds the scene of `document` as `layout` laid it out, for a viewport of `width` x `height` CSS pixels.
    /// `None` when the document has no box at all (no root element, or one with `display: none`).
    pub fn build(document: &Document, layout: &Layout, width: u32, height: u32) -> Option<Scene> {
        let mut builder = Builder {
            layout,
            canvas: Rect::new(0.0, 0.0, width as f32, height as f32),
            tree: None,
            texts: Vec::new(),
            not_painted: Vec::new(),
            fonts: HashMap::new(),
        };
        let root = children(&document.node()).find(|child| child.kind() == NodeKind::Element)?;
        builder.element(&root, None);
        Some(Scene { tree: builder.tree?, texts: builder.texts, not_painted: builder.not_painted })
    }

    /// The text of fragment `fragment` of the text box `id`, and the font to draw it in.
    pub fn text_run(&self, id: BoxId, fragment: usize) -> Option<(&FontCascade, &TextRun)> {
        let text = self.texts.get(id.index())?.as_ref()?;
        Some((&text.font.cascade, text.runs.get(fragment)?))
    }
}

/// The child nodes of `node`, in document order.
fn children(node: &Node) -> impl Iterator<Item = Node> {
    let mut next = node.first_child();
    std::iter::from_fn(move || {
        let current = next.take()?;
        next = current.next_sibling();
        Some(current)
    })
}

/// The computed value of `property` for `element`, or an empty string if the engine has none.
fn value(element: &Node, property: &str) -> String {
    cssstyle::computed_value(element, property).unwrap_or_default()
}

fn rect(rect: boxlayout::Rect) -> Rect {
    Rect::new(rect.x, rect.y, rect.width, rect.height)
}

struct Builder<'a> {
    layout: &'a Layout,
    canvas: Rect,
    tree: Option<BoxTree>,
    texts: Vec<Option<Text>>,
    not_painted: Vec<String>,
    /// The fonts made so far, by the style values that select them: most text of a page shares a few fonts.
    fonts: HashMap<String, Rc<Font>>,
}

impl Builder<'_> {
    /// Adds the box of `element` under `parent` (`None` for the root element), then the boxes inside it.
    fn element(&mut self, element: &Node, parent: Option<BoxId>) {
        let display = value(element, "display");
        match display.as_str() {
            "none" => return,
            // No box of its own: its children are laid out and painted in its place.
            "contents" => return self.children(element, parent),
            _ => {}
        }
        let name = element.node_name();
        // A line break has a box in layout, but nothing to paint.
        if name.eq_ignore_ascii_case("br") || name.eq_ignore_ascii_case("wbr") {
            return;
        }

        let is_root = parent.is_none();
        let geometry = self.layout.box_geometry(element);
        let right_to_left = value(element, "direction") == "rtl";
        let kind = match display.as_str() {
            // An inline box has a piece on each line it is on; `box_geometry` only describes the first.
            "inline" if !is_root => {
                let pieces = self.layout.fragments(element);
                let last = pieces.len().saturating_sub(1);
                let fragments = pieces
                    .iter()
                    .enumerate()
                    .map(|(index, piece)| {
                        // The box's own side borders are on its first and last piece: left then right in
                        // left-to-right text, the other way round in right-to-left text.
                        let (starts, ends) = (index == 0, index == last);
                        let (left_edge, right_edge) = if right_to_left { (ends, starts) } else { (starts, ends) };
                        InlineFragment { rect: rect(piece.rect), line: piece.line as u32, left_edge, right_edge }
                    })
                    .collect();
                BoxKind::Inline { fragments }
            }
            _ => {
                // No geometry: layout made no box for the element.
                let Some(geometry) = geometry else { return };
                let border_box = rect(geometry.border_box);
                if display == "inline-block" && !is_root {
                    // Its place among the lines is that of its one fragment.
                    let line = self.layout.fragments(element).first().map_or(0, |piece| piece.line as u32);
                    BoxKind::InlineBlock { border_box, line }
                } else {
                    BoxKind::Block { border_box }
                }
            }
        };
        let has_one_rectangle = !matches!(kind, BoxKind::Inline { .. });

        let mut paint_box = PaintBox::new(kind);
        paint_box.position = match value(element, "position").as_str() {
            "relative" | "sticky" => Position::Relative,
            "absolute" => Position::Absolute,
            "fixed" => Position::Fixed,
            _ => Position::Static,
        };
        paint_box.float = value(element, "float") != "none" && !paint_box.is_out_of_flow_positioned();
        paint_box.z_index = value(element, "z-index").parse().ok();
        paint_box.opacity = style::number(&value(element, "opacity")).unwrap_or(1.0);
        paint_box.visible = value(element, "visibility") == "visible";
        // `overflow` on the root element and on the body belongs to the viewport, which a picture of the viewport
        // clips to anyway.
        let is_body = name.eq_ignore_ascii_case("body") && self.tree.as_ref().is_some_and(|tree| parent == Some(tree.root()));
        paint_box.clips_overflow = has_one_rectangle && !is_root && !is_body && (value(element, "overflow-x") != "visible" || value(element, "overflow-y") != "visible");

        paint_box.background = self.color(element, "background-color");
        paint_box.background_clip = style::background_clip(&value(element, "background-clip"));
        let mut border_side = |side: &str| {
            let width = style::length(&value(element, &format!("border-{side}-width"))).unwrap_or(0.0);
            let border_style = style::border_style(&value(element, &format!("border-{side}-style")));
            BorderSide::new(width, border_style, self.color(element, &format!("border-{side}-color")))
        };
        paint_box.border = Edges { top: border_side("top"), right: border_side("right"), bottom: border_side("bottom"), left: border_side("left") };
        if let Some(geometry) = geometry {
            let padding = geometry.padding;
            paint_box.padding = Edges { top: padding.top, right: padding.right, bottom: padding.bottom, left: padding.left };
        }

        let lines = value(element, "text-decoration-line");
        let has_line = |name: &str| lines.split_whitespace().any(|line| line == name);
        paint_box.text_decoration = TextDecoration {
            underline: has_line("underline"),
            overline: has_line("overline"),
            line_through: has_line("line-through"),
            color: self.color(element, "text-decoration-color"),
        };
        self.note_what_is_not_painted(element, &display, &paint_box);

        let id = match parent {
            Some(parent) => match &mut self.tree {
                Some(tree) => tree.append(parent, paint_box),
                None => return,
            },
            // The root element's box starts the tree.
            None => {
                let tree = BoxTree::new(self.canvas, paint_box);
                let root = tree.root();
                self.tree = Some(tree);
                root
            }
        };
        if is_body {
            if let Some(tree) = &mut self.tree {
                if tree.body().is_none() {
                    tree.set_body(id);
                }
            }
        }
        self.children(element, Some(id));
    }

    /// Adds the boxes of the children of `element` under the box `parent`.
    fn children(&mut self, element: &Node, parent: Option<BoxId>) {
        let mut text_style = None;
        for child in children(element) {
            match (child.kind(), parent) {
                (NodeKind::Element, _) => self.element(&child, parent),
                (NodeKind::Text, Some(parent)) => self.text(&child, element, parent, &mut text_style),
                _ => {}
            }
        }
    }

    /// Adds the box of the text node `node`, a child of `element`, under the box `parent`. `text_style` caches the
    /// element's text style between its text children.
    fn text(&mut self, node: &Node, element: &Node, parent: BoxId, text_style: &mut Option<Rc<TextStyle>>) {
        let pieces = self.layout.fragments(node);
        if pieces.is_empty() {
            return;
        }
        let text_style = Rc::clone(text_style.get_or_insert_with(|| Rc::new(self.text_style(element))));
        // Layout counts in UTF-16 code units, like the DOM.
        let characters: Vec<u16> = node.text_content().encode_utf16().collect();

        let mut fragments = Vec::with_capacity(pieces.len());
        let mut runs = Vec::with_capacity(pieces.len());
        for piece in &pieces {
            let (start, end) = (piece.start as usize, (piece.end as usize).min(characters.len()));
            let text = String::from_utf16_lossy(characters.get(start..end).unwrap_or_default());
            if text.contains('\t') && text_style.preserves_tabs {
                self.note("tab stops in preformatted text (a tab is drawn as one space)", element);
            }
            // Line feeds, tabs and other controls that survive white space collapsing are drawn as spaces.
            let text: String = text.chars().map(|character| if character.is_control() { ' ' } else { character }).collect();
            let right_to_left = style::is_right_to_left(&text);
            runs.push(TextRun { text, right_to_left });
            // Layout places the top of a run's box one ascent above its baseline, with the ascent rounded to a
            // whole pixel.
            fragments.push(TextFragment { rect: rect(piece.rect), baseline: piece.rect.y + text_style.font.ascent, line: piece.line as u32 });
        }

        let mut paint_box = PaintBox::text(fragments, text_style.color, text_style.font_size);
        paint_box.visible = text_style.visible;
        let Some(tree) = &mut self.tree else { return };
        let id = tree.append(parent, paint_box);
        self.texts.resize_with(id.index() + 1, || None);
        self.texts[id.index()] = Some(Text { font: Rc::clone(&text_style.font), runs });
    }

    /// The style of the text directly inside `element`.
    fn text_style(&mut self, element: &Node) -> TextStyle {
        if value(element, "text-shadow") != "none" {
            self.note("`text-shadow`", element);
        }
        // Layout made room for the extra spacing, but the font built here from the family, size, weight, style and
        // stretch does not have it, so the letters would be drawn closer together than they were laid out.
        for property in ["letter-spacing", "word-spacing"] {
            if !matches!(value(element, property).as_str(), "" | "normal" | "0px") {
                self.note(&format!("`{property}` (the text is drawn without it)"), element);
            }
        }
        let white_space = value(element, "white-space");
        TextStyle {
            color: self.color(element, "color"),
            font_size: style::length(&value(element, "font-size")).unwrap_or(16.0),
            font: self.font(element),
            visible: value(element, "visibility") == "visible",
            preserves_tabs: matches!(white_space.as_str(), "pre" | "pre-wrap" | "break-spaces"),
        }
    }

    /// The font of `element`: its computed font properties resolved to installed fonts by the font layer, the same
    /// way the style layer resolved them for layout.
    fn font(&mut self, element: &Node) -> Rc<Font> {
        let families = value(element, "font-family");
        let size = value(element, "font-size");
        let weight = value(element, "font-weight");
        let slant = value(element, "font-style");
        let stretch = value(element, "font-stretch");
        let key = format!("{families}|{size}|{weight}|{slant}|{stretch}");
        if let Some(font) = self.fonts.get(&key) {
            return Rc::clone(font);
        }

        let mut description = FontDescription::new();
        description.set_families(&style::font_families(&families));
        let size = style::length(&size).unwrap_or(16.0);
        description.set_size(size, size);
        let slope = match slant.split_whitespace().collect::<Vec<_>>().as_slice() {
            ["italic"] | ["oblique"] => Some(ITALIC_SLOPE),
            // `oblique 10deg`
            ["oblique", angle] => Some(angle.strip_suffix("deg").and_then(style::number).unwrap_or(ITALIC_SLOPE)),
            _ => None,
        };
        description.set_style(FontRequest {
            weight: style::number(&weight).unwrap_or(NORMAL_WEIGHT),
            width: style::percentage(&stretch).unwrap_or(NORMAL_WIDTH),
            slope,
        });
        let cascade = FontCascade::new(&description);
        let ascent = cascade.primary_font().ascent.round();
        let font = Rc::new(Font { cascade, ascent });
        self.fonts.insert(key, Rc::clone(&font));
        font
    }

    /// The computed colour `property` of `element`. A colour this example cannot read paints nothing and is noted.
    fn color(&mut self, element: &Node, property: &str) -> Color {
        let text = value(element, property);
        style::color(&text).unwrap_or_else(|| {
            self.note(&format!("`{property}: {text}`"), element);
            Color::TRANSPARENT
        })
    }

    /// Records that `what` on `element` is not painted.
    fn note(&mut self, what: &str, element: &Node) {
        let note = format!("{what} on <{}>", element.node_name().to_lowercase());
        if !self.not_painted.contains(&note) {
            self.not_painted.push(note);
        }
    }

    /// Notes the style of `element` that changes how it looks in a browser but that the painter does not draw yet,
    /// so that a picture that differs from a browser's says why.
    fn note_what_is_not_painted(&mut self, element: &Node, display: &str, paint_box: &PaintBox) {
        let is_set = |property: &str, unset: &str| {
            let value = value(element, property);
            !value.is_empty() && value != unset
        };
        for (property, unset) in [("background-image", "none"), ("box-shadow", "none"), ("outline-style", "none"), ("transform", "none"), ("filter", "none"), ("clip-path", "none")] {
            if is_set(property, unset) {
                self.note(&format!("`{property}`"), element);
            }
        }
        let has_round_corner = ["top-left", "top-right", "bottom-right", "bottom-left"]
            .iter()
            .any(|corner| value(element, &format!("border-{corner}-radius")).split_whitespace().any(|radius| radius != "0px"));
        if has_round_corner {
            self.note("`border-radius`", element);
        }
        if display == "list-item" && is_set("list-style-type", "none") {
            self.note("the list marker", element);
        }
        // A replaced element has a box, which is painted like any other. What it shows is not drawn.
        let name = element.node_name();
        for (replaced, content) in [("img", "the image"), ("canvas", "the drawing"), ("iframe", "the document")] {
            if name.eq_ignore_ascii_case(replaced) {
                self.note(content, element);
            }
        }
        if !paint_box.text_decoration.is_none() && is_set("text-decoration-style", "solid") {
            self.note("`text-decoration-style` (the line is drawn solid)", element);
        }
    }
}
