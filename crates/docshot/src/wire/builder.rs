//! A minimal FlatBuffers writer: tables with scalar and offset fields, vectors of scalars, vectors of
//! structs and vectors of strings. That is everything the snapshot schema uses.
//!
//! It follows the algorithm of the reference C++ `flatbuffers::FlatBufferBuilder` step by step
//! (back-to-front building, the same alignment and padding rules, default values left out,
//! vtable de-duplication), so for the same sequence of calls it writes the same bytes as the C++
//! builder. That is what lets the crate's tests compare its output byte for byte with the engine's
//! C++ encoder.
//!
//! Offsets returned by the builder are "distances from the end of the buffer", as in the C++
//! builder; they are only meaningful to the builder that returned them.

/// FlatBuffers `voffset_t` of field number `id` in a table's vtable.
use alloc::{vec, vec::Vec};

const fn field_voffset(id: u16) -> u16 {
    4 + 2 * id
}

/// Bytes of padding needed so that, after the buffer has grown to `size` bytes, the next write is
/// aligned to `align` (a power of two).
const fn padding(size: usize, align: usize) -> usize {
    size.wrapping_neg() & (align - 1)
}

/// The location of a finished object, as a distance from the end of the buffer.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(crate) struct Offset(u32);

pub(crate) struct Builder {
    /// Data occupies `buf[head..]`; the buffer grows towards the front.
    buf: Vec<u8>,
    head: usize,
    min_align: usize,
    /// Fields of the table being built: (location, vtable slot).
    fields: Vec<(u32, u16)>,
    max_voffset: u16,
    /// Locations of the vtables written so far, for de-duplication.
    vtables: Vec<u32>,
    /// Start of the table being built, if any.
    table_start: Option<u32>,
}

impl Builder {
    pub(crate) fn new(capacity: usize) -> Builder {
        let capacity = capacity.max(64);
        Builder {
            buf: vec![0; capacity],
            head: capacity,
            min_align: 1,
            fields: Vec::new(),
            max_voffset: 0,
            vtables: Vec::new(),
            table_start: None,
        }
    }

    fn size(&self) -> usize {
        self.buf.len() - self.head
    }

    fn size_u32(&self) -> u32 {
        u32::try_from(self.size()).expect("snapshot larger than 4 GiB cannot be written as a FlatBuffer")
    }

    fn reserve(&mut self, n: usize) {
        if self.head >= n {
            return;
        }
        let used = self.size();
        let new_len = (self.buf.len() * 2).max(used + n);
        let mut grown = vec![0; new_len];
        grown[new_len - used..].copy_from_slice(&self.buf[self.head..]);
        self.head = new_len - used;
        self.buf = grown;
    }

    fn fill(&mut self, n: usize) {
        self.reserve(n);
        self.head -= n;
        self.buf[self.head..self.head + n].fill(0);
    }

    fn push_bytes(&mut self, bytes: &[u8]) {
        self.reserve(bytes.len());
        self.head -= bytes.len();
        self.buf[self.head..self.head + bytes.len()].copy_from_slice(bytes);
    }

    fn track_min_align(&mut self, align: usize) {
        self.min_align = self.min_align.max(align);
    }

    fn align(&mut self, align: usize) {
        self.track_min_align(align);
        self.fill(padding(self.size(), align));
    }

    /// Pad so that after `len` more bytes the buffer is aligned to `align`.
    fn pre_align(&mut self, len: usize, align: usize) {
        if len == 0 {
            return;
        }
        self.track_min_align(align);
        self.fill(padding(self.size() + len, align));
    }

    fn push_scalar<const N: usize>(&mut self, bytes: [u8; N]) -> u32 {
        self.align(N);
        self.push_bytes(&bytes);
        self.size_u32()
    }

    /// The value to store at the next 4-aligned position to point at `target`.
    fn refer_to(&mut self, target: Offset) -> u32 {
        self.align(4);
        self.size_u32() - target.0 + 4
    }

    fn assert_not_nested(&self) {
        assert!(self.table_start.is_none(), "FlatBuffers objects cannot be created while a table is being built");
    }

    /// A string: length, UTF-8 bytes, then a zero byte.
    pub(crate) fn create_string(&mut self, s: &str) -> Offset {
        self.assert_not_nested();
        self.pre_align(s.len() + 1, 4);
        self.fill(1);
        self.push_bytes(s.as_bytes());
        Offset(self.push_scalar((s.len() as u32).to_le_bytes()))
    }

    /// A vector whose elements are `elem_size` bytes each and whose little-endian bytes are `bytes`.
    /// `align` is the element alignment (the element size for scalars, the largest field for structs).
    pub(crate) fn create_vector_raw(&mut self, bytes: &[u8], elem_size: usize, align: usize) -> Offset {
        self.assert_not_nested();
        debug_assert_eq!(bytes.len() % elem_size, 0);
        self.pre_align(bytes.len(), 4);
        self.pre_align(bytes.len(), align);
        self.push_bytes(bytes);
        let count = (bytes.len() / elem_size) as u32;
        Offset(self.push_scalar(count.to_le_bytes()))
    }

    /// A vector of offsets (for example a vector of strings).
    pub(crate) fn create_offset_vector(&mut self, items: &[Offset]) -> Offset {
        self.assert_not_nested();
        let len = items.len() * 4;
        self.pre_align(len, 4);
        self.pre_align(len, 4);
        for &item in items.iter().rev() {
            let relative = self.refer_to(item);
            self.push_scalar(relative.to_le_bytes());
        }
        Offset(self.push_scalar((items.len() as u32).to_le_bytes()))
    }

    pub(crate) fn start_table(&mut self) {
        self.assert_not_nested();
        self.table_start = Some(self.size_u32());
    }

    fn track_field(&mut self, id: u16, location: u32) {
        let slot = field_voffset(id);
        self.fields.push((location, slot));
        self.max_voffset = self.max_voffset.max(slot);
    }

    pub(crate) fn add_u16(&mut self, id: u16, value: u16, default: u16) {
        if value != default {
            let location = self.push_scalar(value.to_le_bytes());
            self.track_field(id, location);
        }
    }

    pub(crate) fn add_u32(&mut self, id: u16, value: u32, default: u32) {
        if value != default {
            let location = self.push_scalar(value.to_le_bytes());
            self.track_field(id, location);
        }
    }

    /// A float field. As in the C++ builder, a value that compares equal to the default (so also
    /// `-0.0` against `0.0`) is left out.
    pub(crate) fn add_f32(&mut self, id: u16, value: f32, default: f32) {
        if value != default {
            let location = self.push_scalar(value.to_le_bytes());
            self.track_field(id, location);
        }
    }

    pub(crate) fn add_offset(&mut self, id: u16, target: Option<Offset>) {
        if let Some(target) = target {
            let relative = self.refer_to(target);
            let location = self.push_scalar(relative.to_le_bytes());
            self.track_field(id, location);
        }
    }

    /// Finish the table: write its vtable (or reuse an identical earlier one) and return the table.
    pub(crate) fn end_table(&mut self) -> Offset {
        let start = self.table_start.take().expect("end_table without start_table");
        let table = self.push_scalar(0i32.to_le_bytes());
        let vtable_size = (self.max_voffset + 2).max(field_voffset(0));
        self.fill(vtable_size as usize);
        let object_size = u16::try_from(table - start).expect("table larger than 64 KiB");
        let head = self.head;
        self.buf[head..head + 2].copy_from_slice(&vtable_size.to_le_bytes());
        self.buf[head + 2..head + 4].copy_from_slice(&object_size.to_le_bytes());
        for &(location, slot) in &self.fields {
            let position = (table - location) as u16;
            let at = head + slot as usize;
            self.buf[at..at + 2].copy_from_slice(&position.to_le_bytes());
        }
        self.fields.clear();
        self.max_voffset = 0;

        let mut vtable_location = self.size_u32();
        let new_vtable = head..head + vtable_size as usize;
        for &earlier in &self.vtables {
            let at = self.buf.len() - earlier as usize;
            let earlier_size = u16::from_le_bytes([self.buf[at], self.buf[at + 1]]) as usize;
            if earlier_size == vtable_size as usize && self.buf[at..at + earlier_size] == self.buf[new_vtable.clone()] {
                vtable_location = earlier;
                // Drop the new vtable; the buffer ends at the table again.
                self.head += self.size() - table as usize;
                break;
            }
        }
        if vtable_location == self.size_u32() {
            self.vtables.push(vtable_location);
        }
        let at = self.buf.len() - table as usize;
        let soffset = vtable_location as i32 - table as i32;
        self.buf[at..at + 4].copy_from_slice(&soffset.to_le_bytes());
        Offset(table)
    }

    /// Finish the buffer with `root` as its root table and a 4-byte file identifier, and return the bytes.
    pub(crate) fn finish(mut self, root: Offset, identifier: &[u8; 4]) -> Vec<u8> {
        self.assert_not_nested();
        self.vtables.clear();
        self.pre_align(4 + identifier.len(), self.min_align);
        self.push_bytes(identifier);
        let relative = self.refer_to(root);
        self.push_scalar(relative.to_le_bytes());
        self.buf.split_off(self.head)
    }
}
