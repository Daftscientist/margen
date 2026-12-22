//! Document snapshots: a structured, versioned record of a laid-out document.
//!
//! A [`Snapshot`] holds what a laid-out page contains and where everything ended up: the DOM tree,
//! the box tree with its geometry, line boxes, text runs with their fonts, computed styles and the
//! images boxes paint. It is plain columnar data with no pointers into an engine, so it can be
//! stored, sent to another process or machine, compared in tests, or read from any language.
//!
//! The crate gives three forms of a snapshot:
//!
//! - **Binary**: [`Snapshot::encode`] and [`Snapshot::decode`]. FlatBuffers bytes following
//!   `schema/snapshot.fbs`, readable without copying by any language FlatBuffers supports.
//! - **JSON**: [`Snapshot::to_json`], the same tables as text, for debugging and tools.
//! - **Layout text**: [`Snapshot::to_layout_text`], the box tree as indented text, for tests.
//!
//! This crate is the model and its codecs only, in pure Rust, with no dependencies and no engine
//! code. Filling a snapshot from a live document (the capture) needs the layout crates and will
//! arrive behind an optional `capture` feature once they exist; see the crate's README.
//!
//! ```
//! use docshot::{BoxRow, Pseudo, Rect, Sections, Snapshot, StringTable, Viewport, NONE};
//!
//! let mut strings = StringTable::new();
//! let mut shot = Snapshot::new(Sections::BOXES, Viewport { width: 800.0, height: 600.0, device_pixel_ratio: 1.0 });
//! shot.boxes.push(BoxRow {
//!     parent: NONE,
//!     node: NONE,
//!     pseudo: Pseudo::None,
//!     class_name: strings.intern("RenderView"),
//!     anonymous: true,
//!     style: NONE,
//!     border_box: Rect::new(0.0, 0.0, 800.0, 600.0),
//!     local_box: Rect::new(0.0, 0.0, 800.0, 600.0),
//!     bounding: Rect::new(0.0, 0.0, 800.0, 600.0),
//!     padding: Default::default(),
//!     border: Default::default(),
//!     margin: Default::default(),
//!     transform: NONE,
//!     clip: NONE,
//!     scroll_width: 0,
//!     scroll_height: 0,
//! });
//! shot.strings = strings.into_strings();
//!
//! let bytes = shot.encode().unwrap();
//! let back = docshot::Snapshot::decode(&bytes).unwrap();
//! assert_eq!(back, shot);
//! assert_eq!(back.to_layout_text(), "RenderView (anonymous) at (0,0) size 800x600\n");
//! ```

#![no_std]

extern crate alloc;

mod decode;
mod encode;
mod json;
mod layout_text;
mod model;
mod schema;
mod sections;
mod strings;
mod validate;
mod wire {
    pub(crate) mod builder;
    pub(crate) mod reader;
}

use alloc::{string::String, vec::Vec};
use core::fmt;

pub use model::{
    BoxRow, Boxes, Fragment, Fragments, Image, ImageKind, Images, Insets, Line, Lines, Matrix, Node, NodeKind, Nodes,
    Pseudo, Rect, Snapshot, StyleProperty, Styles, Viewport, NONE,
};
pub use sections::Sections;
pub use strings::StringTable;
pub use validate::ValidationError;

/// A snapshot format version.
///
/// Within one major version the format only grows: new optional fields and tables, never a
/// changed meaning. A reader accepts a snapshot when the major versions are equal and the
/// snapshot's minor version is not newer than the reader's ([`Version::can_read`]). A newer minor
/// version is refused rather than read partially, because its additions would be silently lost.
#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub struct Version {
    pub major: u16,
    pub minor: u16,
}

impl Version {
    /// The version this crate writes.
    ///
    /// - 0.1: nodes, boxes, lines, text runs, styles, transforms, clips (the engine's first format).
    /// - 0.2: adds the `images` table and section bit 16.
    pub const CURRENT: Version = Version { major: 0, minor: 2 };

    /// True if a reader of version `self` can read a snapshot written as `found`.
    pub const fn can_read(self, found: Version) -> bool {
        found.major == self.major && found.minor <= self.minor
    }
}

impl fmt::Display for Version {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{}.{}", self.major, self.minor)
    }
}

/// Why bytes could not be decoded as a snapshot.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum DecodeError {
    /// The bytes do not start like a snapshot (too short, or not the `MSNP` file identifier).
    NotASnapshot,
    /// A snapshot of a version this crate cannot read ([`Version::can_read`]).
    UnsupportedVersion { found: Version },
    /// The FlatBuffers structure is broken: an offset or length outside the buffer, a misaligned
    /// object, a string that is not UTF-8, an enum value or section bit the format does not define.
    Malformed(String),
    /// The structure is sound but the columns do not agree with each other.
    Invalid(ValidationError),
}

impl fmt::Display for DecodeError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            DecodeError::NotASnapshot => f.write_str("not a snapshot (no MSNP file identifier)"),
            DecodeError::UnsupportedVersion { found } => {
                write!(f, "snapshot format {found} cannot be read by this reader (format {})", Version::CURRENT)
            }
            DecodeError::Malformed(why) => write!(f, "malformed snapshot: {why}"),
            DecodeError::Invalid(e) => e.fmt(f),
        }
    }
}

impl core::error::Error for DecodeError {
    fn source(&self) -> Option<&(dyn core::error::Error + 'static)> {
        match self {
            DecodeError::Invalid(e) => Some(e),
            _ => None,
        }
    }
}

impl Snapshot {
    /// Encode as FlatBuffers bytes of format [`Version::CURRENT`]. Fails only if the snapshot is
    /// inconsistent ([`Snapshot::validate`]); then the bytes could not be decoded again.
    ///
    /// Tables of sections that are not in [`Snapshot::sections`] are not written. The output is
    /// deterministic: equal snapshots give equal bytes.
    pub fn encode(&self) -> Result<Vec<u8>, ValidationError> {
        self.validate()?;
        Ok(encode::encode(self, Version::CURRENT))
    }

    /// Decode FlatBuffers bytes. Every offset is bounds-checked and the result is validated, so any
    /// input either decodes to a consistent snapshot or returns an error; it never panics.
    pub fn decode(bytes: &[u8]) -> Result<Snapshot, DecodeError> {
        decode::decode(bytes)
    }

    /// The JSON view (see the crate README for its shape).
    pub fn to_json(&self) -> String {
        json::to_json(self)
    }

    /// The layout text view: the box tree as indented text with text runs.
    pub fn to_layout_text(&self) -> String {
        layout_text::to_layout_text(self)
    }
}

/// The format version of snapshot bytes, read without decoding the rest. Fails with
/// [`DecodeError::NotASnapshot`] or [`DecodeError::Malformed`]; any version is returned, readable
/// or not.
pub fn read_version(bytes: &[u8]) -> Result<Version, DecodeError> {
    decode::read_version(bytes)
}

/// Decode snapshot bytes and return their JSON view.
pub fn json_from_bytes(bytes: &[u8]) -> Result<String, DecodeError> {
    Snapshot::decode(bytes).map(|s| s.to_json())
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Encode with an arbitrary version written in the header, to test the reader's version check.
    fn encode_as(s: &Snapshot, version: Version) -> Vec<u8> {
        encode::encode(s, version)
    }

    #[test]
    fn version_rule() {
        let reader = Version::CURRENT;
        assert!(reader.can_read(Version { major: 0, minor: 1 }));
        assert!(reader.can_read(Version { major: 0, minor: 2 }));
        assert!(!reader.can_read(Version { major: 0, minor: 3 }));
        assert!(!reader.can_read(Version { major: 1, minor: 0 }));
    }

    #[test]
    fn decode_checks_the_version() {
        let s = Snapshot::new(Sections::NONE, Viewport::default());
        for (major, minor, ok) in [(0, 0, true), (0, 1, true), (0, 2, true), (0, 3, false), (1, 0, false), (1, 2, false), (65535, 65535, false)] {
            let version = Version { major, minor };
            let bytes = encode_as(&s, version);
            assert_eq!(read_version(&bytes), Ok(version));
            match Snapshot::decode(&bytes) {
                Ok(back) => assert!(ok, "{version} was accepted: {back:?}"),
                Err(e) => {
                    assert!(!ok, "{version} was refused: {e}");
                    assert_eq!(e, DecodeError::UnsupportedVersion { found: version });
                }
            }
        }
    }
}
