//! FlatBuffers bytes to a snapshot.

use alloc::{borrow::ToOwned, format, vec::Vec};
use crate::model::{ImageKind, Insets, Matrix, NodeKind, Pseudo, Rect, Snapshot, Viewport};
use crate::schema;
use crate::sections::Sections;
use crate::wire::reader::{self, Table, WireError};
use crate::{DecodeError, Version};

impl From<WireError> for DecodeError {
    fn from(e: WireError) -> DecodeError {
        DecodeError::Malformed(e.0)
    }
}

type Result<T> = core::result::Result<T, DecodeError>;

/// Check the identifier and read the version without decoding anything else.
pub(crate) fn read_version(bytes: &[u8]) -> Result<Version> {
    let root = root(bytes)?;
    Ok(Version {
        major: root.u16(schema::snapshot::VERSION_MAJOR, 0)?,
        minor: root.u16(schema::snapshot::VERSION_MINOR, 0)?,
    })
}

fn root(bytes: &[u8]) -> Result<Table<'_>> {
    if bytes.len() < 8 || &bytes[4..8] != schema::FILE_IDENTIFIER {
        return Err(DecodeError::NotASnapshot);
    }
    Ok(reader::root(bytes, schema::FILE_IDENTIFIER)?)
}

fn column<T, const N: usize>(table: &Table<'_>, id: u16, from_le: fn([u8; N]) -> T) -> Result<Vec<T>> {
    let Some(v) = table.vector(id, N)? else { return Ok(Vec::new()) };
    Ok(v.bytes.chunks_exact(N).map(|c| from_le(c.try_into().expect("chunk of N bytes"))).collect())
}

fn i32s(t: &Table<'_>, id: u16) -> Result<Vec<i32>> {
    column(t, id, i32::from_le_bytes)
}

fn u32s(t: &Table<'_>, id: u16) -> Result<Vec<u32>> {
    column(t, id, u32::from_le_bytes)
}

fn u16s(t: &Table<'_>, id: u16) -> Result<Vec<u16>> {
    column(t, id, u16::from_le_bytes)
}

fn f32s(t: &Table<'_>, id: u16) -> Result<Vec<f32>> {
    column(t, id, f32::from_le_bytes)
}

/// FlatBuffers booleans: any non-zero byte is true.
fn bools(t: &Table<'_>, id: u16) -> Result<Vec<bool>> {
    column(t, id, |[b]: [u8; 1]| b != 0)
}

fn enums<T>(t: &Table<'_>, id: u16, column_name: &str, from_byte: fn(u8) -> Option<T>) -> Result<Vec<T>> {
    let bytes = column(t, id, |[b]: [u8; 1]| b)?;
    bytes
        .into_iter()
        .enumerate()
        .map(|(row, b)| {
            from_byte(b).ok_or_else(|| DecodeError::Malformed(format!("{column_name} row {row} has the unknown value {b}")))
        })
        .collect()
}

fn quads(t: &Table<'_>, id: u16) -> Result<Vec<[f32; 4]>> {
    column(t, id, |b: [u8; 16]| {
        let f = |i: usize| f32::from_le_bytes([b[i], b[i + 1], b[i + 2], b[i + 3]]);
        [f(0), f(4), f(8), f(12)]
    })
}

fn rects(t: &Table<'_>, id: u16) -> Result<Vec<Rect>> {
    Ok(quads(t, id)?.into_iter().map(|[x, y, width, height]| Rect { x, y, width, height }).collect())
}

fn insets(t: &Table<'_>, id: u16) -> Result<Vec<Insets>> {
    Ok(quads(t, id)?.into_iter().map(|[top, right, bottom, left]| Insets { top, right, bottom, left }).collect())
}

pub(crate) fn decode(bytes: &[u8]) -> Result<Snapshot> {
    use schema::snapshot as field;
    let root = root(bytes)?;
    let version = Version { major: root.u16(field::VERSION_MAJOR, 0)?, minor: root.u16(field::VERSION_MINOR, 0)? };
    if !Version::CURRENT.can_read(version) {
        return Err(DecodeError::UnsupportedVersion { found: version });
    }
    let bits = root.u32(field::SECTIONS, 0)?;
    let sections = Sections::from_bits(bits)
        .ok_or_else(|| DecodeError::Malformed(format!("sections mask {bits} has bits this format version does not define")))?;

    let mut s = Snapshot {
        sections,
        viewport: Viewport {
            width: root.f32(field::VIEWPORT_WIDTH, 0.0)?,
            height: root.f32(field::VIEWPORT_HEIGHT, 0.0)?,
            device_pixel_ratio: root.f32(field::DEVICE_PIXEL_RATIO, 0.0)?,
        },
        ..Snapshot::default()
    };

    for (row, raw) in root.strings(field::STRINGS)?.unwrap_or_default().into_iter().enumerate() {
        let text = core::str::from_utf8(raw)
            .map_err(|_| DecodeError::Malformed(format!("string {row} is not valid UTF-8")))?;
        s.strings.push(text.to_owned());
    }

    if let Some(t) = root.table(field::NODES)? {
        use schema::nodes as c;
        let n = &mut s.nodes;
        n.parent = i32s(&t, c::PARENT)?;
        n.kind = enums(&t, c::KIND, "nodes.kind", NodeKind::from_byte)?;
        n.name = u32s(&t, c::NAME)?;
        n.id_attr = i32s(&t, c::ID_ATTR)?;
        n.class_attr = i32s(&t, c::CLASS_ATTR)?;
        n.text = i32s(&t, c::TEXT)?;
        n.attr_first = u32s(&t, c::ATTR_FIRST)?;
        n.attr_count = u32s(&t, c::ATTR_COUNT)?;
        n.attr_name = u32s(&t, c::ATTR_NAME)?;
        n.attr_value = u32s(&t, c::ATTR_VALUE)?;
        n.principal_box = i32s(&t, c::BOX)?;
    }

    if let Some(t) = root.table(field::BOXES)? {
        use schema::boxes as c;
        let x = &mut s.boxes;
        x.parent = i32s(&t, c::PARENT)?;
        x.node = i32s(&t, c::NODE)?;
        x.pseudo = enums(&t, c::PSEUDO, "boxes.pseudo", Pseudo::from_byte)?;
        x.class_name = u32s(&t, c::CLASS_NAME)?;
        x.anonymous = bools(&t, c::ANONYMOUS)?;
        x.style = i32s(&t, c::STYLE)?;
        x.border_box = rects(&t, c::BORDER_BOX)?;
        x.local_box = rects(&t, c::LOCAL_BOX)?;
        x.bounding = rects(&t, c::BOUNDING)?;
        x.padding = insets(&t, c::PADDING)?;
        x.border = insets(&t, c::BORDER)?;
        x.margin = insets(&t, c::MARGIN)?;
        x.transform = i32s(&t, c::TRANSFORM)?;
        x.clip = i32s(&t, c::CLIP)?;
        x.scroll_width = i32s(&t, c::SCROLL_WIDTH)?;
        x.scroll_height = i32s(&t, c::SCROLL_HEIGHT)?;
    }

    if let Some(t) = root.table(field::LINES)? {
        use schema::lines as c;
        s.lines.owner_box = u32s(&t, c::OWNER_BOX)?;
        s.lines.rect = rects(&t, c::RECT)?;
        s.lines.baseline = f32s(&t, c::BASELINE)?;
    }

    if let Some(t) = root.table(field::FRAGMENTS)? {
        use schema::fragments as c;
        let f = &mut s.fragments;
        f.text_box = u32s(&t, c::BOX)?;
        f.line = i32s(&t, c::LINE)?;
        f.rect = rects(&t, c::RECT)?;
        f.text = u32s(&t, c::TEXT)?;
        f.start = u32s(&t, c::START)?;
        f.end = u32s(&t, c::END)?;
        f.font_family = u32s(&t, c::FONT_FAMILY)?;
        f.font_size = f32s(&t, c::FONT_SIZE)?;
        f.font_weight = u16s(&t, c::FONT_WEIGHT)?;
        f.rtl = bools(&t, c::RTL)?;
    }

    if let Some(t) = root.table(field::STYLES)? {
        use schema::styles as c;
        let st = &mut s.styles;
        st.first = u32s(&t, c::FIRST)?;
        st.count = u32s(&t, c::COUNT)?;
        st.prop = u32s(&t, c::PROP)?;
        st.value = u32s(&t, c::VALUE)?;
        st.used = bools(&t, c::USED)?;
    }

    if let Some(t) = root.table(field::IMAGES)? {
        use schema::images as c;
        let im = &mut s.images;
        im.owner_box = u32s(&t, c::OWNER_BOX)?;
        im.kind = enums(&t, c::KIND, "images.kind", ImageKind::from_byte)?;
        im.rect = rects(&t, c::RECT)?;
        im.source = i32s(&t, c::SOURCE)?;
        im.natural_width = f32s(&t, c::NATURAL_WIDTH)?;
        im.natural_height = f32s(&t, c::NATURAL_HEIGHT)?;
    }

    let flat = f32s(&root, field::TRANSFORMS)?;
    if flat.len() % 16 != 0 {
        return Err(DecodeError::Malformed(format!(
            "transforms holds {} floats, not a whole number of 4x4 matrices",
            flat.len()
        )));
    }
    s.transforms = flat.chunks_exact(16).map(|m| Matrix::try_from(m).expect("16 floats")).collect();
    s.clips = rects(&root, field::CLIPS)?;

    s.validate().map_err(DecodeError::Invalid)?;
    Ok(s)
}
