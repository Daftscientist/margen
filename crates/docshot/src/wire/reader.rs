//! A minimal, fully bounds-checked FlatBuffers reader for the shapes the snapshot schema uses.
//!
//! Every offset is checked before it is followed, so malformed or hostile input produces an
//! error, never a panic or an out-of-bounds read. The checks match what the reference C++
//! `flatbuffers::Verifier` enforces for these shapes: objects inside the buffer, 4-byte alignment of
//! offsets, vector lengths and tables, vtables inside the buffer with an even size of at least
//! 4 bytes, fields inside their table, and strings terminated by a zero byte.

use alloc::{format, string::String, vec::Vec};
use core::fmt;

/// A structural problem in the FlatBuffers bytes.
#[derive(Clone, Debug, PartialEq, Eq)]
pub(crate) struct WireError(pub(crate) String);

impl fmt::Display for WireError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(&self.0)
    }
}

pub(crate) type Result<T> = core::result::Result<T, WireError>;

fn err<T>(message: impl Into<String>) -> Result<T> {
    Err(WireError(message.into()))
}

fn read_array<const N: usize>(buf: &[u8], at: usize) -> Result<[u8; N]> {
    match at.checked_add(N).and_then(|end| buf.get(at..end)) {
        Some(bytes) => Ok(bytes.try_into().expect("slice has length N")),
        None => err(format!("read of {N} bytes at {at} is outside the {}-byte buffer", buf.len())),
    }
}

fn read_u16(buf: &[u8], at: usize) -> Result<u16> {
    Ok(u16::from_le_bytes(read_array(buf, at)?))
}

fn read_u32(buf: &[u8], at: usize) -> Result<u32> {
    Ok(u32::from_le_bytes(read_array(buf, at)?))
}

fn check_aligned(at: usize, align: usize, what: &str) -> Result<()> {
    if at % align == 0 {
        Ok(())
    } else {
        err(format!("{what} at {at} is not {align}-byte aligned"))
    }
}

/// Follow the unsigned offset stored at `at` (relative to `at`), returning the target position.
fn follow(buf: &[u8], at: usize, what: &str) -> Result<usize> {
    check_aligned(at, 4, what)?;
    let relative = read_u32(buf, at)? as usize;
    match at.checked_add(relative) {
        Some(target) if target < buf.len() => Ok(target),
        _ => err(format!("{what} at {at} points outside the buffer")),
    }
}

/// The position of the root table, after checking the 4-byte file identifier.
pub(crate) fn root<'a>(buf: &'a [u8], identifier: &[u8; 4]) -> Result<Table<'a>> {
    if buf.len() < 8 {
        return err(format!("{} bytes is too short for a FlatBuffer", buf.len()));
    }
    if &buf[4..8] != identifier {
        return err("file identifier does not match");
    }
    let at = follow(buf, 0, "root offset")?;
    Table::at(buf, at)
}

/// A table: a position in the buffer plus its vtable.
#[derive(Clone, Copy)]
pub(crate) struct Table<'a> {
    buf: &'a [u8],
    at: usize,
    vtable: usize,
    vtable_size: usize,
    object_size: usize,
}

/// A vector of fixed-size elements: where its first element is and how many there are.
#[derive(Clone, Copy)]
pub(crate) struct VectorRef<'a> {
    pub(crate) bytes: &'a [u8],
    pub(crate) count: usize,
}

impl<'a> Table<'a> {
    fn at(buf: &'a [u8], at: usize) -> Result<Table<'a>> {
        check_aligned(at, 4, "table")?;
        let soffset = i32::from_le_bytes(read_array(buf, at)?) as i64;
        let vtable = at as i64 - soffset;
        if vtable < 0 || vtable as usize >= buf.len() {
            return err(format!("vtable of the table at {at} is outside the buffer"));
        }
        let vtable = vtable as usize;
        check_aligned(vtable, 2, "vtable")?;
        let vtable_size = read_u16(buf, vtable)? as usize;
        let object_size = read_u16(buf, vtable + 2)? as usize;
        if vtable_size < 4 || vtable_size % 2 != 0 || vtable + vtable_size > buf.len() {
            return err(format!("vtable at {vtable} has an invalid size {vtable_size}"));
        }
        if object_size < 4 || at + object_size > buf.len() {
            return err(format!("table at {at} has an invalid size {object_size}"));
        }
        Ok(Table { buf, at, vtable, vtable_size, object_size })
    }

    /// The position of field `id` and checks that `size` bytes of it are inside the table, or
    /// `None` if the field is absent.
    fn field(&self, id: u16, size: usize) -> Result<Option<usize>> {
        let slot = 4 + 2 * id as usize;
        if slot + 2 > self.vtable_size {
            return Ok(None);
        }
        let offset = read_u16(self.buf, self.vtable + slot)? as usize;
        if offset == 0 {
            return Ok(None);
        }
        if offset + size > self.object_size {
            return err(format!("field {id} of the table at {} lies outside the table", self.at));
        }
        let at = self.at + offset;
        check_aligned(at, size, "field")?;
        Ok(Some(at))
    }

    pub(crate) fn u16(&self, id: u16, default: u16) -> Result<u16> {
        match self.field(id, 2)? {
            Some(at) => read_u16(self.buf, at),
            None => Ok(default),
        }
    }

    pub(crate) fn u32(&self, id: u16, default: u32) -> Result<u32> {
        match self.field(id, 4)? {
            Some(at) => read_u32(self.buf, at),
            None => Ok(default),
        }
    }

    pub(crate) fn f32(&self, id: u16, default: f32) -> Result<f32> {
        match self.field(id, 4)? {
            Some(at) => Ok(f32::from_bits(read_u32(self.buf, at)?)),
            None => Ok(default),
        }
    }

    pub(crate) fn table(&self, id: u16) -> Result<Option<Table<'a>>> {
        match self.field(id, 4)? {
            Some(at) => Ok(Some(Table::at(self.buf, follow(self.buf, at, "table offset")?)?)),
            None => Ok(None),
        }
    }

    /// A vector of `elem_size`-byte elements; `None` if the field is absent.
    pub(crate) fn vector(&self, id: u16, elem_size: usize) -> Result<Option<VectorRef<'a>>> {
        let Some(at) = self.field(id, 4)? else { return Ok(None) };
        let target = follow(self.buf, at, "vector offset")?;
        Ok(Some(vector_at(self.buf, target, elem_size)?))
    }

    /// A vector of strings; `None` if the field is absent.
    pub(crate) fn strings(&self, id: u16) -> Result<Option<Vec<&'a [u8]>>> {
        let Some(offsets) = self.vector(id, 4)? else { return Ok(None) };
        let base = offsets.bytes.as_ptr() as usize - self.buf.as_ptr() as usize;
        let mut out = Vec::with_capacity(offsets.count);
        for i in 0..offsets.count {
            let target = follow(self.buf, base + 4 * i, "string offset")?;
            let string = vector_at(self.buf, target, 1)?;
            match self.buf.get(target + 4 + string.count) {
                Some(0) => {}
                _ => return err(format!("string at {target} is not terminated by a zero byte")),
            }
            out.push(string.bytes);
        }
        Ok(Some(out))
    }
}

fn vector_at(buf: &[u8], at: usize, elem_size: usize) -> Result<VectorRef<'_>> {
    check_aligned(at, 4, "vector")?;
    let count = read_u32(buf, at)? as usize;
    let start = at + 4;
    let bytes = count
        .checked_mul(elem_size)
        .and_then(|len| start.checked_add(len))
        .and_then(|end| buf.get(start..end));
    match bytes {
        Some(bytes) => Ok(VectorRef { bytes, count }),
        None => err(format!("vector at {at} with {count} elements runs past the end of the buffer")),
    }
}
