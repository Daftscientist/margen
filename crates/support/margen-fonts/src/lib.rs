// SPDX-License-Identifier: MIT OR Apache-2.0
//! Ordered font sources. Only an explicit host source asks for the host's catalogue.
#![no_std]
#![deny(unsafe_op_in_unsafe_fn)]

extern crate alloc;
use alloc::vec::Vec;
use margen_platform::{FontData, FontFace, Fonts};

mod ffi;

/// The OFL faces in fallback order.
///
/// Liberation Serif is the default font and the generic `serif`. It has the
/// metrics of Times, which browsers use for their default serif and which the
/// CSS tests are made with: at 16px an ascent of 14px, a descent of 3px and a
/// line gap of 1px. It is the unmodified release file, because its licence
/// reserves the name for unmodified copies. It comes last so that it only
/// supplies the characters no Noto face has (some symbols and phonetic letters).
pub const BUNDLED: &[&[u8]] = &[
    include_bytes!("../fonts/NotoSans.ttf"),
    include_bytes!("../fonts/NotoSansMono.ttf"),
    include_bytes!("../fonts/NotoSansArabic.ttf"),
    include_bytes!("../fonts/NotoSansHebrew.ttf"),
    include_bytes!("../fonts/NotoSansDevanagari.ttf"),
    include_bytes!("../fonts/NotoSansCJK.otf"),
    include_bytes!("../fonts/NotoEmoji.ttf"),
    include_bytes!("../fonts/Poppins_400Regular.ttf"),
    include_bytes!("../fonts/Poppins_700Bold.ttf"),
    include_bytes!("../fonts/LiberationSerif.ttf"),
];

// Ahem is a public-domain measuring tool. Keep it available for explicit
// family requests without ever substituting its squares for missing text.
const AHEM: &[u8] = include_bytes!("../fonts/Ahem.ttf");

fn bundled() -> impl Iterator<Item = (&'static [u8], bool)> {
    BUNDLED
        .iter()
        .map(|&bytes| (bytes, false))
        .chain(core::iter::once((AHEM, true)))
}

#[derive(Clone, Debug)]
struct Entry {
    data: FontData,
    // None includes every face of a collection, in file order.
    index: Option<u32>,
    named_only: bool,
}

/// An ordered snapshot. Appending a source never implicitly adds other sources.
/// The font backend validates the data when it opens the list.
#[derive(Clone, Debug)]
pub struct FontList(Vec<Entry>);

impl Default for FontList {
    fn default() -> Self {
        let mut list = Self::empty();
        list.add_bundled();
        list
    }
}

impl FontList {
    /// An explicit empty list has no fallback.
    pub const fn empty() -> Self {
        Self(Vec::new())
    }

    /// Number of entries, before opening collections or discarding invalid data.
    pub fn len(&self) -> usize {
        self.0.len()
    }

    pub fn is_empty(&self) -> bool {
        self.0.is_empty()
    }

    /// Append the whole bundle here.
    pub fn add_bundled(&mut self) {
        self.0.extend(bundled().map(|(bytes, named_only)| Entry {
            data: FontData::new(bytes),
            index: Some(0),
            named_only,
        }));
    }

    /// Append a TrueType or OpenType file, including every face of a collection.
    pub fn add_bytes(&mut self, bytes: impl AsRef<[u8]> + Send + Sync + 'static) {
        self.0.push(Entry {
            data: FontData::new(bytes),
            index: None,
            named_only: false,
        });
    }

    /// Append every readable face of the installed host. Returns the number added.
    pub fn add_system(&mut self) -> usize {
        margen_platform::installed()
            .and_then(|host| host.fonts())
            .map_or(0, |service| self.add_from(service, |_| true))
    }

    /// Append all faces at this exact host locator.
    pub fn add_file(&mut self, service: &dyn Fonts, locator: &str) -> usize {
        self.add_from(service, |face| face.locator == locator)
    }

    /// Append files below a directory in a path-based host catalogue, including subdirectories.
    /// Use the host's spelling. A directory can end in either separator.
    pub fn add_directory(&mut self, service: &dyn Fonts, directory: &str) -> usize {
        self.add_from(service, |face| {
            !directory.is_empty()
                && face.locator.strip_prefix(directory).is_some_and(|tail| {
                    !tail.is_empty()
                        && (directory.ends_with(['/', '\\']) || tail.starts_with(['/', '\\']))
                })
        })
    }

    /// Take a snapshot from a caller-selected platform font service. Order within
    /// a source is locator then collection index, independent of enumeration order.
    pub fn add_from(&mut self, service: &dyn Fonts, select: impl Fn(&FontFace) -> bool) -> usize {
        let mut faces = service.faces();
        faces.retain(select);
        faces.sort_by(|a, b| (&a.locator, a.index).cmp(&(&b.locator, b.index)));
        let start = self.len();
        // Each collection is one file even if it supplies many faces.
        let mut previous: Option<(&str, FontData)> = None;
        for face in &faces {
            let data = match &previous {
                Some((locator, bytes)) if *locator == face.locator => Some(bytes.clone()),
                _ => service.load(face),
            };
            if let Some(data) = data {
                previous = Some((&face.locator, data.clone()));
                self.0.push(Entry {
                    data,
                    index: Some(face.index),
                    named_only: false,
                });
            }
        }
        self.len() - start
    }
}
