//! Consistency checks on a snapshot's columns.

use alloc::{format, string::String};
use core::fmt;

use crate::model::Snapshot;
use crate::sections::Sections;

/// A snapshot whose columns do not agree with each other: a table with columns of different
/// lengths, a reference to a row that does not exist, a tree that is not in pre-order, or data in a
/// section that is not in [`Snapshot::sections`].
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ValidationError {
    message: String,
}

impl ValidationError {
    fn new(message: String) -> ValidationError {
        ValidationError { message }
    }

    /// What is wrong, for people.
    pub fn message(&self) -> &str {
        &self.message
    }
}

impl fmt::Display for ValidationError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "inconsistent snapshot: {}", self.message)
    }
}

impl core::error::Error for ValidationError {}

type Result = core::result::Result<(), ValidationError>;

fn fail(message: String) -> Result {
    Err(ValidationError::new(message))
}

/// All `columns` (name, length) of `table` have the same length.
fn same_length(table: &str, columns: &[(&str, usize)]) -> Result {
    let (first, len) = columns[0];
    for &(name, other) in &columns[1..] {
        if other != len {
            return fail(format!("{table}.{name} has {other} rows but {table}.{first} has {len}"));
        }
    }
    Ok(())
}

/// Every value of an unsigned reference column is below `limit`.
fn refs(column: &str, values: &[u32], limit: usize, target: &str) -> Result {
    for (row, &v) in values.iter().enumerate() {
        if v as usize >= limit {
            return fail(format!("{column} row {row} refers to {target} {v}, but there are {limit}"));
        }
    }
    Ok(())
}

/// Every value of a signed reference column is -1 or below `limit`.
fn optional_refs(column: &str, values: &[i32], limit: usize, target: &str) -> Result {
    for (row, &v) in values.iter().enumerate() {
        if v < -1 || (v >= 0 && v as usize >= limit) {
            return fail(format!("{column} row {row} refers to {target} {v}, but there are {limit}"));
        }
    }
    Ok(())
}

/// A tree in pre-order: row 0 is the only root (parent -1); every other row's parent is an earlier row.
fn preorder_parents(column: &str, parents: &[i32]) -> Result {
    for (row, &p) in parents.iter().enumerate() {
        let ok = if row == 0 { p == -1 } else { p >= 0 && (p as usize) < row };
        if !ok {
            return fail(format!(
                "{column} row {row} has parent {p}; row 0 must be the root (-1) and every other parent an earlier row"
            ));
        }
    }
    Ok(())
}

/// Ranges `first[i] .. first[i] + count[i]` lie inside a list of `limit` entries.
fn ranges(table: &str, first: &[u32], count: &[u32], limit: usize, entries: &str) -> Result {
    for (row, (&f, &c)) in first.iter().zip(count).enumerate() {
        if f as u64 + c as u64 > limit as u64 {
            return fail(format!("{table} row {row} covers {entries} {f}..{} but there are {limit}", f as u64 + c as u64));
        }
    }
    Ok(())
}

fn empty_unless(sections: Sections, needed: Sections, section: &str, tables: &[(&str, bool)]) -> Result {
    if sections.contains(needed) {
        return Ok(());
    }
    for &(table, empty) in tables {
        if !empty {
            return fail(format!("{table} has rows but the {section} section is not in the snapshot"));
        }
    }
    Ok(())
}

impl Snapshot {
    /// Check that the columns agree with each other. [`encode`](Snapshot::encode) and
    /// [`decode`](Snapshot::decode) both call this, so a decoded snapshot is always consistent.
    ///
    /// Checked: sections that need boxes include [`Sections::BOXES`]; tables of sections not in
    /// the snapshot are empty; within each table all columns have the same length; every
    /// reference (string, node, box, style, line, transform, clip, attribute and property
    /// ranges) points at an existing row; node and box trees are in pre-order with a single
    /// root; text runs have `start <= end`.
    pub fn validate(&self) -> core::result::Result<(), ValidationError> {
        let s = self;
        let needs_boxes = Sections::STYLES | Sections::FRAGMENTS | Sections::IMAGES;
        if s.sections.intersects(needs_boxes) && !s.sections.contains(Sections::BOXES) {
            return fail(format!("{:?} needs the boxes section", s.sections & needs_boxes));
        }
        empty_unless(s.sections, Sections::TREE, "tree", &[("nodes", s.nodes.is_empty() && s.nodes.attr_name.is_empty())])?;
        empty_unless(
            s.sections,
            Sections::BOXES,
            "boxes",
            &[
                ("boxes", s.boxes.is_empty()),
                ("lines", s.lines.is_empty()),
                ("transforms", s.transforms.is_empty()),
                ("clips", s.clips.is_empty()),
            ],
        )?;
        empty_unless(s.sections, Sections::STYLES, "styles", &[("styles", s.styles.is_empty() && s.styles.prop.is_empty())])?;
        empty_unless(s.sections, Sections::FRAGMENTS, "fragments", &[("fragments", s.fragments.is_empty())])?;
        empty_unless(s.sections, Sections::IMAGES, "images", &[("images", s.images.is_empty())])?;

        let strings = s.strings.len();
        let (nodes, boxes, styles, lines) = (s.nodes.len(), s.boxes.len(), s.styles.len(), s.lines.len());

        let n = &s.nodes;
        same_length(
            "nodes",
            &[
                ("parent", n.parent.len()),
                ("kind", n.kind.len()),
                ("name", n.name.len()),
                ("id_attr", n.id_attr.len()),
                ("class_attr", n.class_attr.len()),
                ("text", n.text.len()),
                ("attr_first", n.attr_first.len()),
                ("attr_count", n.attr_count.len()),
                ("box", n.principal_box.len()),
            ],
        )?;
        same_length("nodes", &[("attr_name", n.attr_name.len()), ("attr_value", n.attr_value.len())])?;
        preorder_parents("nodes.parent", &n.parent)?;
        refs("nodes.name", &n.name, strings, "string")?;
        optional_refs("nodes.id_attr", &n.id_attr, strings, "string")?;
        optional_refs("nodes.class_attr", &n.class_attr, strings, "string")?;
        optional_refs("nodes.text", &n.text, strings, "string")?;
        ranges("nodes", &n.attr_first, &n.attr_count, n.attr_name.len(), "attributes")?;
        refs("nodes.attr_name", &n.attr_name, strings, "string")?;
        refs("nodes.attr_value", &n.attr_value, strings, "string")?;
        optional_refs("nodes.box", &n.principal_box, boxes, "box")?;

        let x = &s.boxes;
        same_length(
            "boxes",
            &[
                ("parent", x.parent.len()),
                ("node", x.node.len()),
                ("pseudo", x.pseudo.len()),
                ("class_name", x.class_name.len()),
                ("anonymous", x.anonymous.len()),
                ("style", x.style.len()),
                ("border_box", x.border_box.len()),
                ("local_box", x.local_box.len()),
                ("bounding", x.bounding.len()),
                ("padding", x.padding.len()),
                ("border", x.border.len()),
                ("margin", x.margin.len()),
                ("transform", x.transform.len()),
                ("clip", x.clip.len()),
                ("scroll_width", x.scroll_width.len()),
                ("scroll_height", x.scroll_height.len()),
            ],
        )?;
        preorder_parents("boxes.parent", &x.parent)?;
        optional_refs("boxes.node", &x.node, nodes, "node")?;
        refs("boxes.class_name", &x.class_name, strings, "string")?;
        optional_refs("boxes.style", &x.style, styles, "style")?;
        optional_refs("boxes.transform", &x.transform, s.transforms.len(), "transform")?;
        optional_refs("boxes.clip", &x.clip, s.clips.len(), "clip")?;

        let l = &s.lines;
        same_length("lines", &[("owner_box", l.owner_box.len()), ("rect", l.rect.len()), ("baseline", l.baseline.len())])?;
        refs("lines.owner_box", &l.owner_box, boxes, "box")?;

        let f = &s.fragments;
        same_length(
            "fragments",
            &[
                ("box", f.text_box.len()),
                ("line", f.line.len()),
                ("rect", f.rect.len()),
                ("text", f.text.len()),
                ("start", f.start.len()),
                ("end", f.end.len()),
                ("font_family", f.font_family.len()),
                ("font_size", f.font_size.len()),
                ("font_weight", f.font_weight.len()),
                ("rtl", f.rtl.len()),
            ],
        )?;
        refs("fragments.box", &f.text_box, boxes, "box")?;
        optional_refs("fragments.line", &f.line, lines, "line")?;
        refs("fragments.text", &f.text, strings, "string")?;
        refs("fragments.font_family", &f.font_family, strings, "string")?;
        for (row, (&start, &end)) in f.start.iter().zip(&f.end).enumerate() {
            if start > end {
                return fail(format!("fragments row {row} starts at {start}, after its end {end}"));
            }
        }

        let st = &s.styles;
        same_length("styles", &[("first", st.first.len()), ("count", st.count.len())])?;
        same_length("styles", &[("prop", st.prop.len()), ("value", st.value.len()), ("used", st.used.len())])?;
        ranges("styles", &st.first, &st.count, st.prop.len(), "properties")?;
        refs("styles.prop", &st.prop, strings, "string")?;
        refs("styles.value", &st.value, strings, "string")?;

        let im = &s.images;
        same_length(
            "images",
            &[
                ("owner_box", im.owner_box.len()),
                ("kind", im.kind.len()),
                ("rect", im.rect.len()),
                ("source", im.source.len()),
                ("natural_width", im.natural_width.len()),
                ("natural_height", im.natural_height.len()),
            ],
        )?;
        refs("images.owner_box", &im.owner_box, boxes, "box")?;
        optional_refs("images.source", &im.source, strings, "string")?;
        Ok(())
    }
}
