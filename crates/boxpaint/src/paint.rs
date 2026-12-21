// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The painting order (CSS 2, Appendix E, "Elaborate description of Stacking Contexts").
//!
//! CSS does not paint a document box by box in document order. It paints in *layers*, so that for example a float
//! covers the background of a later paragraph but that paragraph's text still shows on top of the float. Within one
//! stacking context the order is:
//!
//! 1. the background and borders of the box that forms the context;
//! 2. positioned descendants with a negative `z-index`, lowest first;
//! 3. the backgrounds and borders of the block-level boxes in the flow, in document order;
//! 4. floats, each painted as a whole;
//! 5. inline content, line by line: the backgrounds and borders of inline boxes, text and its decorations, and
//!    inline-blocks (each painted as a whole);
//! 6. positioned descendants with `z-index: auto` or `0`, in document order;
//! 7. positioned descendants with a positive `z-index`, lowest first.
//!
//! "Painted as a whole" means the box runs through steps 1 and 3 to 5 for its own content before anything else is
//! painted. Its positioned descendants are not part of that: they wait for steps 2, 6 and 7 of the stacking context
//! around it. Only a box that *establishes* a stacking context (see [`PaintBox::establishes_stacking_context`]) keeps
//! its positioned descendants to itself.
//!
//! Clipping (`overflow`) cuts across this order: a box clips its descendants wherever they fall in the layers. So
//! each box is painted under the clips of the boxes that clip it, and the painter switches clips as it moves from
//! box to box.

use crate::border::paint_border;
use crate::geometry::{ceil, Color, Edges, PixelSnapper, Point, Rect};
use crate::item::PaintItem;
use crate::tree::{BackgroundClip, BorderSide, BoxId, BoxKind, BoxTree, InlineFragment, PaintBox, Position, TextDecoration};
use alloc::vec::Vec;

/// Settings of [`paint`].
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct PaintOptions {
    /// Device pixels per CSS pixel of the surface the items will be drawn on. Edges of boxes, border widths and
    /// baselines are placed on whole device pixels, as browsers place them, so that they are sharp. The items stay in
    /// CSS pixels: the program that draws them applies the scale.
    pub device_pixel_ratio: f32,
}

impl Default for PaintOptions {
    fn default() -> PaintOptions {
        PaintOptions { device_pixel_ratio: 1.0 }
    }
}

/// Paints the boxes of `tree`: returns the drawing commands that make its picture, in the order CSS says they are
/// drawn (CSS 2, Appendix E).
///
/// ```
/// use boxpaint::{paint, BoxTree, Color, PaintBox, PaintItem, PaintOptions, Rect};
/// let canvas = Rect::new(0.0, 0.0, 200.0, 100.0);
/// let mut page = PaintBox::block(canvas);
/// page.background = Color::WHITE;
/// let mut tree = BoxTree::new(canvas, page);
/// let mut banner = PaintBox::block(Rect::new(10.0, 10.0, 180.0, 30.0));
/// banner.background = Color::rgb(0, 0, 255);
/// tree.append(tree.root(), banner);
///
/// let items = paint(&tree, &PaintOptions::default());
/// assert_eq!(items, [
///     // The root's background covers the canvas, then the banner is drawn over it.
///     PaintItem::Rect { rect: canvas, color: Color::WHITE },
///     PaintItem::Rect { rect: Rect::new(10.0, 10.0, 180.0, 30.0), color: Color::rgb(0, 0, 255) },
/// ]);
/// ```
pub fn paint(tree: &BoxTree, options: &PaintOptions) -> Vec<PaintItem> {
    let mut painter = Painter::new(tree, options);
    painter.paint_canvas();
    painter.paint_tree();
    painter.set_clip(None);
    painter.items
}

/// The boxes of a stacking context that are painted in layers of their own rather than with the flow.
#[derive(Default)]
struct Layers {
    /// With a negative `z-index`, lowest first.
    below: Vec<BoxId>,
    /// With `z-index: auto` or `0` (and boxes that are layered only because they are not opaque), in document order.
    level: Vec<BoxId>,
    /// With a positive `z-index`, lowest first.
    above: Vec<BoxId>,
}

/// One thing on a line of inline content.
#[derive(Clone, Copy)]
struct LineEntry {
    line: u32,
    id: BoxId,
    /// Which fragment of the box; unused for an inline-block.
    fragment: usize,
}

/// Work that must finish before the next painting step. Nested boxes put their work on the same stack.
enum PaintTask {
    StackingContext(BoxId),
    WholeBox(BoxId),
    FlowContent(BoxId),
    LineEntry(LineEntry),
    EndOpacity,
}

struct Painter<'a> {
    tree: &'a BoxTree,
    snapper: PixelSnapper,
    canvas: Rect,
    items: Vec<PaintItem>,
    /// For each box, the nearest box that clips it (None when nothing does). That box's own entry names the next
    /// one out, so the entries chain into the full list of clips a box is painted under.
    clipped_by: Vec<Option<BoxId>>,
    /// The clips in force, outermost first: the boxes whose `PushClip` has no `PopClip` yet.
    clip_stack: Vec<BoxId>,
    /// The box whose background was painted on the canvas (the root or the body), and so is not painted again on
    /// the box itself.
    canvas_background_source: Option<BoxId>,
}

impl<'a> Painter<'a> {
    fn new(tree: &'a BoxTree, options: &PaintOptions) -> Painter<'a> {
        let snapper = PixelSnapper::new(options.device_pixel_ratio);
        let mut painter = Painter {
            tree,
            snapper,
            canvas: snapper.rect(tree.canvas()),
            items: Vec::new(),
            clipped_by: Vec::with_capacity(tree.len()),
            clip_stack: Vec::new(),
            canvas_background_source: None,
        };
        // Parents come before their children in the tree, so a box's containing box is always resolved first.
        for id in tree.ids() {
            let clip = painter.clip_container(id).and_then(|container| {
                let clips = tree.get(container).clips_overflow && painter.single_rect(container).is_some();
                if clips {
                    Some(container)
                } else {
                    painter.clipped_by[container.index()]
                }
            });
            painter.clipped_by.push(clip);
        }
        painter
    }

    /// The box whose clip (and whose clips in turn) apply to `id`: its parent, except for boxes that `position`
    /// takes out of their parent.
    fn clip_container(&self, id: BoxId) -> Option<BoxId> {
        match self.tree.get(id).position {
            Position::Static | Position::Relative => self.tree.parent(id),
            // An absolutely positioned box belongs to its nearest positioned ancestor; boxes between the two do not
            // clip it.
            Position::Absolute => {
                let mut ancestor = self.tree.parent(id);
                while let Some(candidate) = ancestor {
                    if self.tree.get(candidate).is_positioned() {
                        return Some(candidate);
                    }
                    ancestor = self.tree.parent(candidate);
                }
                None
            }
            // A fixed box belongs to the viewport.
            Position::Fixed => None,
        }
    }

    /// The border box of a box that has exactly one.
    fn single_rect(&self, id: BoxId) -> Option<Rect> {
        match self.tree.get(id).kind {
            BoxKind::Block { border_box } | BoxKind::InlineBlock { border_box, .. } => Some(border_box),
            BoxKind::Inline { .. } | BoxKind::Text { .. } => None,
        }
    }

    // ---- Clips ----

    /// Makes the clips in force exactly those `innermost` is painted under: ends the ones that no longer apply and
    /// starts the missing ones.
    fn set_clip(&mut self, innermost: Option<BoxId>) {
        // A list of clips is known by its innermost one.
        if self.clip_stack.last().copied() == innermost {
            return;
        }
        let mut wanted = Vec::new();
        let mut next = innermost;
        while let Some(id) = next {
            wanted.push(id);
            next = self.clipped_by[id.index()];
        }
        wanted.reverse();
        let shared = self.clip_stack.iter().zip(&wanted).take_while(|(current, wanted)| current == wanted).count();
        while self.clip_stack.len() > shared {
            self.clip_stack.pop();
            self.pop(PaintItem::PopClip);
        }
        for &id in &wanted[shared..] {
            self.items.push(PaintItem::PushClip { rect: self.clip_rect(id) });
            self.clip_stack.push(id);
        }
    }

    /// Ends a clip or a group. One that turned out to hold nothing is removed whole instead.
    fn pop(&mut self, end: PaintItem) {
        let empty = matches!(
            (self.items.last(), &end),
            (Some(PaintItem::PushClip { .. }), PaintItem::PopClip) | (Some(PaintItem::PushOpacity { .. }), PaintItem::PopOpacity)
        );
        if empty {
            self.items.pop();
        } else {
            self.items.push(end);
        }
    }

    /// What a clipping box lets through: its padding box (CSS Overflow 3, section 3).
    fn clip_rect(&self, id: BoxId) -> Rect {
        let border_box = self.snapper.rect(self.single_rect(id).unwrap_or_default());
        border_box.inset(&self.border_widths(&self.tree.get(id).border))
    }

    fn border_widths(&self, border: &Edges<BorderSide>) -> Edges<f32> {
        Edges {
            top: self.snapper.thickness(border.top.width),
            right: self.snapper.thickness(border.right.width),
            bottom: self.snapper.thickness(border.bottom.width),
            left: self.snapper.thickness(border.left.width),
        }
    }

    // ---- The order ----

    /// The canvas background: the root box's background covers the whole canvas, not just the root's box. In HTML, a
    /// root without a background passes the job to the body (CSS Backgrounds 3, section 2.11).
    fn paint_canvas(&mut self) {
        let root = self.tree.root();
        let source = [Some(root), self.tree.body()].into_iter().flatten().find(|&id| !self.tree.get(id).background.is_transparent());
        if let Some(id) = source {
            self.canvas_background_source = Some(id);
            self.fill(self.canvas, self.tree.get(id).background);
        }
    }

    /// Whether `id` is painted in a layer of the stacking context around it, not with the flow it is in.
    fn is_layered(&self, id: BoxId) -> bool {
        let paint_box = self.tree.get(id);
        paint_box.is_positioned() || paint_box.establishes_stacking_context()
    }

    fn paint_tree(&mut self) {
        let mut pending = alloc::vec![PaintTask::StackingContext(self.tree.root())];
        while let Some(task) = pending.pop() {
            match task {
                PaintTask::StackingContext(id) => self.paint_stacking_context(id, &mut pending),
                PaintTask::WholeBox(id) => {
                    self.paint_own_box(id);
                    self.paint_flow_content(id, &mut pending);
                }
                PaintTask::FlowContent(id) => self.paint_flow_content(id, &mut pending),
                PaintTask::LineEntry(entry) => match &self.tree.get(entry.id).kind {
                    BoxKind::Inline { fragments } => self.paint_inline_fragment(entry.id, fragments[entry.fragment]),
                    BoxKind::Text { .. } => self.paint_text_fragment(entry.id, entry.fragment),
                    BoxKind::InlineBlock { .. } | BoxKind::Block { .. } => {
                        pending.push(PaintTask::WholeBox(entry.id));
                    }
                },
                PaintTask::EndOpacity => {
                    self.set_clip(None);
                    self.pop(PaintItem::PopOpacity);
                }
            }
        }
    }

    /// Starts a stacking context and schedules its remaining painting steps in reverse order.
    fn paint_stacking_context(&mut self, id: BoxId, pending: &mut Vec<PaintTask>) {
        let opacity = self.tree.get(id).opacity;
        if opacity < 1.0 {
            // A group is blended as one picture, so no clip may be open across its start or its end.
            self.set_clip(None);
            self.items.push(PaintItem::PushOpacity { opacity: opacity.max(0.0) });
            pending.push(PaintTask::EndOpacity);
        }
        let layers = self.layers_of(id);
        self.paint_own_box(id);
        pending.extend(layers.above.into_iter().rev().map(PaintTask::StackingContext));
        for layer in layers.level.into_iter().rev() {
            // A positioned box with z-index: auto is painted as a whole; its positioned descendants are already in
            // this context's layers after it.
            let task = if self.tree.get(layer).establishes_stacking_context() {
                PaintTask::StackingContext(layer)
            } else {
                PaintTask::WholeBox(layer)
            };
            pending.push(task);
        }
        pending.push(PaintTask::FlowContent(id));
        pending.extend(layers.below.into_iter().rev().map(PaintTask::StackingContext));
    }

    /// The layered boxes of the stacking context `root` establishes (or would, for the document's root): found
    /// through every descendant that is not a stacking context itself.
    fn layers_of(&self, root: BoxId) -> Layers {
        let mut layers = Layers::default();
        let mut below = Vec::new();
        let mut above = Vec::new();
        let mut descendants = Vec::new();
        descendants.extend(self.tree.children(root).iter().rev().copied());
        while let Some(child) = descendants.pop() {
            let paint_box = self.tree.get(child);
            let is_context = paint_box.establishes_stacking_context();
            if self.is_layered(child) {
                // z-index only counts on positioned boxes; a box layered by opacity alone is at level 0.
                let z_index = if paint_box.is_positioned() { paint_box.z_index.unwrap_or(0) } else { 0 };
                match z_index {
                    i32::MIN..=-1 => below.push((z_index, child)),
                    0 => layers.level.push(child),
                    1..=i32::MAX => above.push((z_index, child)),
                }
            }
            if !is_context {
                descendants.extend(self.tree.children(child).iter().rev().copied());
            }
        }
        // Stable sorts: boxes with the same z-index stay in document order.
        below.sort_by_key(|&(z_index, _)| z_index);
        above.sort_by_key(|&(z_index, _)| z_index);
        layers.below = below.into_iter().map(|(_, id)| id).collect();
        layers.above = above.into_iter().map(|(_, id)| id).collect();
        layers
    }

    /// Step 1: the background and border of the box itself. Inline boxes and text have theirs painted with the
    /// lines they are on.
    fn paint_own_box(&mut self, id: BoxId) {
        if let Some(border_box) = self.single_rect(id) {
            self.paint_background_and_border(id, border_box, true, true);
        }
    }

    /// Steps 3 to 5 for the content of `id` that is in the flow: block backgrounds, then floats, then inline content.
    fn paint_flow_content(&mut self, id: BoxId, pending: &mut Vec<PaintTask>) {
        let first = pending.len();
        match self.tree.get(id).kind {
            BoxKind::Block { .. } | BoxKind::InlineBlock { .. } => {
                self.paint_block_backgrounds(id);
                self.queue_inline_content(id, pending);
            }
            // An inline box painted as a whole (a positioned <span>): its own pieces are inline content too.
            BoxKind::Inline { .. } | BoxKind::Text { .. } => {
                let mut entries = Vec::new();
                self.collect_line_entries(id, &mut entries, true);
                Self::queue_lines(&mut entries, pending);
            }
        }
        pending[first..].reverse();

        // Floats go on top of the pending inline work so they paint before it.
        let first = pending.len();
        self.queue_floats(id, pending);
        pending[first..].reverse();
    }

    /// Step 3: the backgrounds and borders of the block-level boxes in the flow of `parent`, in document order.
    fn paint_block_backgrounds(&mut self, parent: BoxId) {
        let mut descendants = Vec::new();
        descendants.extend(self.tree.children(parent).iter().rev().copied());
        while let Some(child) = descendants.pop() {
            let paint_box = self.tree.get(child);
            if self.is_layered(child) || paint_box.float {
                continue;
            }
            if let BoxKind::Block { border_box } = paint_box.kind {
                self.paint_background_and_border(child, border_box, true, true);
                descendants.extend(self.tree.children(child).iter().rev().copied());
            }
        }
    }

    /// Step 4: the floats in the flow of `parent`, each as a whole, in document order. Floats can sit among inline
    /// content, so inline boxes are searched too.
    fn queue_floats(&self, parent: BoxId, pending: &mut Vec<PaintTask>) {
        let mut descendants = Vec::new();
        descendants.extend(self.tree.children(parent).iter().rev().copied());
        while let Some(child) = descendants.pop() {
            let paint_box = self.tree.get(child);
            if self.is_layered(child) {
                continue;
            }
            match paint_box.kind {
                BoxKind::Block { .. } if paint_box.float => pending.push(PaintTask::WholeBox(child)),
                BoxKind::Block { .. } | BoxKind::Inline { .. } => {
                    descendants.extend(self.tree.children(child).iter().rev().copied());
                }
                // An inline-block paints its own floats when it is painted as a whole.
                BoxKind::InlineBlock { .. } | BoxKind::Text { .. } => {}
            }
        }
    }

    /// Step 5: the inline content in the flow of the block `parent`.
    ///
    /// The children of a block are either all inline-level or all block-level in CSS's box tree, where anonymous
    /// blocks wrap runs of inline content that sit next to blocks. The tree here follows the document, so a block
    /// can hold both kinds: each run of inline-level children between two blocks is one such anonymous block, with
    /// lines numbered from zero.
    fn queue_inline_content(&self, parent: BoxId, pending: &mut Vec<PaintTask>) {
        let mut run = Vec::new();
        let mut blocks = alloc::vec![self.tree.children(parent).iter()];
        while let Some(children) = blocks.last_mut() {
            let Some(&child) = children.next() else {
                Self::queue_lines(&mut run, pending);
                blocks.pop();
                continue;
            };
            let paint_box = self.tree.get(child);
            let is_block_in_flow = matches!(paint_box.kind, BoxKind::Block { .. }) && !paint_box.float && !paint_box.is_out_of_flow_positioned();
            if !is_block_in_flow {
                // Inline content, and the floats and positioned boxes among it, which do not end a run.
                self.collect_line_entries(child, &mut run, false);
                continue;
            }
            Self::queue_lines(&mut run, pending);
            if !self.is_layered(child) {
                blocks.push(self.tree.children(child).iter());
            }
        }
    }

    /// Gathers what `root` and the inline boxes in it put on lines, in document order. `include_root` is true for
    /// the box being painted as a whole, which is taken even though it is layered.
    fn collect_line_entries(&self, root: BoxId, entries: &mut Vec<LineEntry>, include_root: bool) {
        let mut descendants = Vec::new();
        let mut next = Some(root);
        while let Some(id) = next {
            let paint_box = self.tree.get(id);
            if (id == root && include_root) || (!self.is_layered(id) && !paint_box.float) {
                match &paint_box.kind {
                    BoxKind::Text { fragments, .. } => {
                        entries.extend(fragments.iter().enumerate().map(|(fragment, piece)| LineEntry { line: piece.line, id, fragment }));
                    }
                    BoxKind::Inline { fragments } => {
                        entries.extend(fragments.iter().enumerate().map(|(fragment, piece)| LineEntry { line: piece.line, id, fragment }));
                        descendants.extend(self.tree.children(id).iter().rev().copied());
                    }
                    BoxKind::InlineBlock { line, .. } => entries.push(LineEntry { line: *line, id, fragment: 0 }),
                    // A block inside an inline box: layout engines split the inline box around it. Should a tree
                    // hold one anyway, it is painted as a whole after the lines before it.
                    BoxKind::Block { .. } => entries.push(LineEntry { line: entries.last().map_or(0, |entry| entry.line), id, fragment: 0 }),
                }
            }
            next = descendants.pop();
        }
    }

    /// Queues a run line by line, and in document order within a line.
    fn queue_lines(entries: &mut Vec<LineEntry>, pending: &mut Vec<PaintTask>) {
        // A stable sort: document order is kept within each line.
        entries.sort_by_key(|entry| entry.line);
        pending.extend(entries.drain(..).map(PaintTask::LineEntry));
    }

    // ---- Boxes ----

    fn fill(&mut self, rect: Rect, color: Color) {
        if !rect.is_empty() && !color.is_transparent() {
            self.items.push(PaintItem::Rect { rect, color });
        }
    }

    /// The background colour and the border of one rectangle of a box. `left_edge` and `right_edge` say whether this
    /// rectangle has the box's left and right border and padding (a piece of a broken inline box may not).
    fn paint_background_and_border(&mut self, id: BoxId, border_box: Rect, left_edge: bool, right_edge: bool) {
        let paint_box = self.tree.get(id);
        if !paint_box.visible {
            return;
        }
        let mut border = paint_box.border;
        let mut padding = paint_box.padding;
        if !left_edge {
            border.left.width = 0.0;
            padding.left = 0.0;
        }
        if !right_edge {
            border.right.width = 0.0;
            padding.right = 0.0;
        }
        let widths = self.border_widths(&border);
        for (side, width) in [(&mut border.top, widths.top), (&mut border.right, widths.right), (&mut border.bottom, widths.bottom), (&mut border.left, widths.left)] {
            side.width = width;
        }
        let border_box = self.snapper.rect(border_box);
        let has_background = !paint_box.background.is_transparent() && self.canvas_background_source != Some(id);
        let has_border = [border.top, border.right, border.bottom, border.left].iter().any(|side| side.width > 0.0);
        if !has_background && !has_border {
            return;
        }

        self.set_clip(self.clipped_by[id.index()]);
        if has_background {
            let area = match paint_box.background_clip {
                BackgroundClip::BorderBox => border_box,
                BackgroundClip::PaddingBox => border_box.inset(&widths),
                BackgroundClip::ContentBox => self.snapper.rect(border_box.inset(&widths).inset(&padding)),
            };
            self.fill(area, paint_box.background);
        }
        paint_border(&mut self.items, border_box, &border, self.canvas, &self.snapper);
    }

    fn paint_inline_fragment(&mut self, id: BoxId, fragment: InlineFragment) {
        self.paint_background_and_border(id, fragment.rect, fragment.left_edge, fragment.right_edge);
    }

    // ---- Text ----

    /// A run of text with its decoration lines: underlines and overlines below the glyphs, line-throughs above them
    /// (CSS Text Decoration 3, section 2.1).
    fn paint_text_fragment(&mut self, id: BoxId, index: usize) {
        let paint_box = self.tree.get(id);
        let BoxKind::Text { fragments, color, font_size } = &paint_box.kind else {
            return;
        };
        let fragment = fragments[index];
        // A run without width is white space that collapsed away at the end of a line.
        let has_width = fragment.rect.width > 0.0;
        if !paint_box.visible || !has_width {
            return;
        }
        let decorations = self.decorations_of(id);
        let baseline = self.snapper.position(fragment.baseline);
        let (left, right) = (self.snapper.position(fragment.rect.x), self.snapper.position(fragment.rect.right()));
        // CSS leaves the thickness and the positions of the lines to the implementation when the style does not set
        // them. These are the usual browser values: a sixteenth of the font size thick, the underline just under the
        // baseline, the line-through a third of the ascent above it, the overline at the top of the text.
        let thickness = self.snapper.thickness(font_size / 16.0);
        let ascent = baseline - fragment.rect.y;
        let underline_top = baseline + ceil(thickness / 2.0).max(1.0);
        let overline_top = self.snapper.position(fragment.rect.y);
        let line_through_top = self.snapper.position(baseline - ascent / 3.0 - thickness / 2.0);
        let line = |top: f32| Rect::from_corners(left, top, right, top + thickness);

        self.set_clip(self.clipped_by[id.index()]);
        for decoration in &decorations {
            if decoration.underline {
                self.fill(line(underline_top), decoration.color);
            }
            if decoration.overline {
                self.fill(line(overline_top), decoration.color);
            }
        }
        if !color.is_transparent() {
            self.items.push(PaintItem::Text { text: id, fragment: index, origin: Point::new(fragment.rect.x, baseline), color: *color });
        }
        for decoration in &decorations {
            if decoration.line_through {
                self.fill(line(line_through_top), decoration.color);
            }
        }
    }

    /// The decorations drawn on the text `id`, outermost first: those of every box around it, up to and including
    /// the nearest float, absolutely positioned box or inline-block, which decorations do not pass into
    /// (CSS Text Decoration 3, section 2).
    fn decorations_of(&self, id: BoxId) -> Vec<TextDecoration> {
        let mut decorations = Vec::new();
        let mut ancestor = self.tree.parent(id);
        while let Some(current) = ancestor {
            let paint_box: &PaintBox = self.tree.get(current);
            if !paint_box.text_decoration.is_none() {
                decorations.push(paint_box.text_decoration);
            }
            let is_boundary = paint_box.float || paint_box.is_out_of_flow_positioned() || matches!(paint_box.kind, BoxKind::InlineBlock { .. });
            if is_boundary {
                break;
            }
            ancestor = self.tree.parent(current);
        }
        decorations.reverse();
        decorations
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::tree::TextFragment;

    #[test]
    fn deeply_nested_boxes_paint_to_the_leaf() {
        let canvas = Rect::new(0.0, 0.0, 20.0, 20.0);
        let mut float = PaintBox::block(canvas);
        float.float = true;
        let mut group = PaintBox::block(canvas);
        group.opacity = 0.5;
        let depth = 12_000;
        for ancestor in [
            PaintBox::block(canvas),
            PaintBox::inline(Vec::new()),
            PaintBox::inline_block(canvas, 0),
            float,
            group,
        ] {
            let mut tree = BoxTree::new(canvas, PaintBox::block(canvas));
            let mut parent = tree.root();
            for _ in 0..depth {
                parent = tree.append(parent, ancestor.clone());
            }
            let fragment = TextFragment { rect: canvas, baseline: 15.0, line: 0 };
            let leaf = tree.append(parent, PaintBox::text(alloc::vec![fragment], Color::BLACK, 15.0));
            let items = paint(&tree, &PaintOptions::default());

            let group_count = if ancestor.opacity < 1.0 { depth } else { 0 };
            assert_eq!(items.len(), 2 * group_count + 1);
            let (starts, rest) = items.split_at(group_count);
            let (text, ends) = rest.split_at(1);
            assert!(starts.iter().all(|item| matches!(item, PaintItem::PushOpacity { opacity } if *opacity == 0.5)));
            assert!(matches!(text[0], PaintItem::Text { text: id, .. } if id == leaf));
            assert!(ends.iter().all(|item| matches!(item, PaintItem::PopOpacity)));
        }
    }
}
