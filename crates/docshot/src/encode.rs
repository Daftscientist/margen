//! Snapshot to FlatBuffers bytes.
//!
//! The objects are created in the same order as the engine's C++ encoder
//! (`webkit/Source/Margen/snapshot/SnapshotSerialize.cpp`, `toFlatBuffer`) and each table's fields
//! are added in the order `flatc` generates (largest fields first, then from the last field to the
//! first), so a snapshot without images encodes to exactly the bytes the C++ encoder writes.

use alloc::vec::Vec;
use crate::model::{Insets, Rect, Snapshot};
use crate::sections::Sections;
use crate::wire::builder::{Builder, Offset};
use crate::{schema, Version};

fn scalars<T: Copy, const N: usize>(b: &mut Builder, values: &[T], to_le: fn(T) -> [u8; N]) -> Offset {
    let mut bytes = Vec::with_capacity(values.len() * N);
    for &v in values {
        bytes.extend_from_slice(&to_le(v));
    }
    b.create_vector_raw(&bytes, N, N)
}

fn i32s(b: &mut Builder, values: &[i32]) -> Offset {
    scalars(b, values, i32::to_le_bytes)
}

fn u32s(b: &mut Builder, values: &[u32]) -> Offset {
    scalars(b, values, u32::to_le_bytes)
}

fn u16s(b: &mut Builder, values: &[u16]) -> Offset {
    scalars(b, values, u16::to_le_bytes)
}

fn f32s(b: &mut Builder, values: &[f32]) -> Offset {
    scalars(b, values, f32::to_le_bytes)
}

fn bools(b: &mut Builder, values: &[bool]) -> Offset {
    scalars(b, values, |v| [v as u8])
}

fn bytes_of<T: Copy>(b: &mut Builder, values: &[T], to_byte: fn(T) -> u8) -> Offset {
    let bytes: Vec<u8> = values.iter().map(|&v| to_byte(v)).collect();
    b.create_vector_raw(&bytes, 1, 1)
}

/// `Rect` and `Insets` are FlatBuffers structs of four floats: 16 bytes, 4-byte aligned.
fn quads<T: Copy>(b: &mut Builder, values: &[T], parts: fn(T) -> [f32; 4]) -> Offset {
    let mut bytes = Vec::with_capacity(values.len() * 16);
    for &v in values {
        for part in parts(v) {
            bytes.extend_from_slice(&part.to_le_bytes());
        }
    }
    b.create_vector_raw(&bytes, 16, 4)
}

fn rects(b: &mut Builder, values: &[Rect]) -> Offset {
    quads(b, values, |r| [r.x, r.y, r.width, r.height])
}

fn insets(b: &mut Builder, values: &[Insets]) -> Offset {
    quads(b, values, |i| [i.top, i.right, i.bottom, i.left])
}

/// Write a table whose fields are all offsets, given in field-id order. `flatc` adds such fields
/// from the last to the first, and so does this.
fn offset_table(b: &mut Builder, fields: &[Offset]) -> Offset {
    b.start_table();
    for (id, &field) in fields.iter().enumerate().rev() {
        b.add_offset(id as u16, Some(field));
    }
    b.end_table()
}

pub(crate) fn encode(s: &Snapshot, version: Version) -> Vec<u8> {
    let mut b = Builder::new(4096);

    let string_offsets: Vec<Offset> = s.strings.iter().map(|text| b.create_string(text)).collect();
    let strings = b.create_offset_vector(&string_offsets);

    let mut nodes = None;
    if s.sections.contains(Sections::TREE) {
        let n = &s.nodes;
        let columns = [
            i32s(&mut b, &n.parent),
            bytes_of(&mut b, &n.kind, |k| k.to_byte()),
            u32s(&mut b, &n.name),
            i32s(&mut b, &n.id_attr),
            i32s(&mut b, &n.class_attr),
            i32s(&mut b, &n.text),
            u32s(&mut b, &n.attr_first),
            u32s(&mut b, &n.attr_count),
            u32s(&mut b, &n.attr_name),
            u32s(&mut b, &n.attr_value),
            i32s(&mut b, &n.principal_box),
        ];
        nodes = Some(offset_table(&mut b, &columns));
    }

    let (mut boxes, mut lines, mut transforms, mut clips) = (None, None, None, None);
    if s.sections.contains(Sections::BOXES) {
        let x = &s.boxes;
        let columns = [
            i32s(&mut b, &x.parent),
            i32s(&mut b, &x.node),
            bytes_of(&mut b, &x.pseudo, |p| p.to_byte()),
            u32s(&mut b, &x.class_name),
            bools(&mut b, &x.anonymous),
            i32s(&mut b, &x.style),
            rects(&mut b, &x.border_box),
            rects(&mut b, &x.local_box),
            rects(&mut b, &x.bounding),
            insets(&mut b, &x.padding),
            insets(&mut b, &x.border),
            insets(&mut b, &x.margin),
            i32s(&mut b, &x.transform),
            i32s(&mut b, &x.clip),
            i32s(&mut b, &x.scroll_width),
            i32s(&mut b, &x.scroll_height),
        ];
        boxes = Some(offset_table(&mut b, &columns));
        let l = &s.lines;
        let columns = [u32s(&mut b, &l.owner_box), rects(&mut b, &l.rect), f32s(&mut b, &l.baseline)];
        lines = Some(offset_table(&mut b, &columns));
        let flat: Vec<f32> = s.transforms.iter().flatten().copied().collect();
        transforms = Some(f32s(&mut b, &flat));
        clips = Some(rects(&mut b, &s.clips));
    }

    let mut styles = None;
    if s.sections.contains(Sections::STYLES) {
        let st = &s.styles;
        let columns = [
            u32s(&mut b, &st.first),
            u32s(&mut b, &st.count),
            u32s(&mut b, &st.prop),
            u32s(&mut b, &st.value),
            bools(&mut b, &st.used),
        ];
        styles = Some(offset_table(&mut b, &columns));
    }

    let mut fragments = None;
    if s.sections.contains(Sections::FRAGMENTS) {
        let f = &s.fragments;
        let columns = [
            u32s(&mut b, &f.text_box),
            i32s(&mut b, &f.line),
            rects(&mut b, &f.rect),
            u32s(&mut b, &f.text),
            u32s(&mut b, &f.start),
            u32s(&mut b, &f.end),
            u32s(&mut b, &f.font_family),
            f32s(&mut b, &f.font_size),
            u16s(&mut b, &f.font_weight),
            bools(&mut b, &f.rtl),
        ];
        fragments = Some(offset_table(&mut b, &columns));
    }

    let mut images = None;
    if s.sections.contains(Sections::IMAGES) {
        let im = &s.images;
        let columns = [
            u32s(&mut b, &im.owner_box),
            bytes_of(&mut b, &im.kind, |k| k.to_byte()),
            rects(&mut b, &im.rect),
            i32s(&mut b, &im.source),
            f32s(&mut b, &im.natural_width),
            f32s(&mut b, &im.natural_height),
        ];
        images = Some(offset_table(&mut b, &columns));
    }

    use schema::snapshot as field;
    b.start_table();
    // Four-byte fields from the last to the first, then the two-byte ones (the flatc order).
    b.add_offset(field::IMAGES, images);
    b.add_offset(field::CLIPS, clips);
    b.add_offset(field::TRANSFORMS, transforms);
    b.add_offset(field::FRAGMENTS, fragments);
    b.add_offset(field::LINES, lines);
    b.add_offset(field::STYLES, styles);
    b.add_offset(field::BOXES, boxes);
    b.add_offset(field::NODES, nodes);
    b.add_offset(field::STRINGS, Some(strings));
    b.add_f32(field::DEVICE_PIXEL_RATIO, s.viewport.device_pixel_ratio, 0.0);
    b.add_f32(field::VIEWPORT_HEIGHT, s.viewport.height, 0.0);
    b.add_f32(field::VIEWPORT_WIDTH, s.viewport.width, 0.0);
    b.add_u32(field::SECTIONS, s.sections.bits(), 0);
    b.add_u16(field::VERSION_MINOR, version.minor, 0);
    b.add_u16(field::VERSION_MAJOR, version.major, 0);
    let root = b.end_table();
    b.finish(root, schema::FILE_IDENTIFIER)
}
