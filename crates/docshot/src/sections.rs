//! Which parts of a document a snapshot holds.

use alloc::vec::Vec;
use core::fmt;
use core::ops::{BitAnd, BitOr, BitOrAssign};

/// A set of snapshot sections, stored as the bit mask written in the `sections` header field.
///
/// The bit values are part of the format and never change:
///
/// | Bit | Section | Tables it fills |
/// |---|---|---|
/// | 1 | [`TREE`](Sections::TREE) | `nodes` |
/// | 2 | [`BOXES`](Sections::BOXES) | `boxes`, `lines`, `transforms`, `clips` |
/// | 4 | [`STYLES`](Sections::STYLES) | `styles` |
/// | 8 | [`FRAGMENTS`](Sections::FRAGMENTS) | `fragments` (text runs) |
/// | 16 | [`IMAGES`](Sections::IMAGES) | `images` (since format 0.2) |
///
/// `STYLES`, `FRAGMENTS` and `IMAGES` describe boxes, so they require `BOXES`;
/// [`Sections::normalized`] adds it.
#[derive(Clone, Copy, PartialEq, Eq, Hash, Default)]
pub struct Sections(u32);

impl Sections {
    /// No sections: only the header (version, viewport) and the string table.
    pub const NONE: Sections = Sections(0);
    /// The DOM tree (`nodes`).
    pub const TREE: Sections = Sections(1);
    /// The box tree and its geometry (`boxes`, `lines`, `transforms`, `clips`).
    pub const BOXES: Sections = Sections(2);
    /// Computed styles (`styles`).
    pub const STYLES: Sections = Sections(4);
    /// Text runs (`fragments`).
    pub const FRAGMENTS: Sections = Sections(8);
    /// Images painted by boxes (`images`). New in format 0.2.
    pub const IMAGES: Sections = Sections(16);
    /// Every section this version of the format knows.
    pub const ALL: Sections = Sections(31);

    /// The bit mask as written in the file.
    pub const fn bits(self) -> u32 {
        self.0
    }

    /// The set for a bit mask, or `None` if the mask has a bit this format version does not define.
    pub const fn from_bits(bits: u32) -> Option<Sections> {
        if bits & !Self::ALL.0 == 0 {
            Some(Sections(bits))
        } else {
            None
        }
    }

    /// True if every section in `other` is also in `self`.
    pub const fn contains(self, other: Sections) -> bool {
        self.0 & other.0 == other.0
    }

    /// True if `self` and `other` have at least one section in common.
    pub const fn intersects(self, other: Sections) -> bool {
        self.0 & other.0 != 0
    }

    /// True if the set is empty.
    pub const fn is_empty(self) -> bool {
        self.0 == 0
    }

    /// The set with `BOXES` added when a section that describes boxes (styles, fragments, images) is in it.
    pub const fn normalized(self) -> Sections {
        if self.intersects(Sections(Self::STYLES.0 | Self::FRAGMENTS.0 | Self::IMAGES.0)) {
            Sections(self.0 | Self::BOXES.0)
        } else {
            self
        }
    }
}

impl BitOr for Sections {
    type Output = Sections;
    fn bitor(self, other: Sections) -> Sections {
        Sections(self.0 | other.0)
    }
}

impl BitOrAssign for Sections {
    fn bitor_assign(&mut self, other: Sections) {
        self.0 |= other.0;
    }
}

impl BitAnd for Sections {
    type Output = Sections;
    fn bitand(self, other: Sections) -> Sections {
        Sections(self.0 & other.0)
    }
}

impl fmt::Debug for Sections {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        const NAMES: [(Sections, &str); 5] = [
            (Sections::TREE, "TREE"),
            (Sections::BOXES, "BOXES"),
            (Sections::STYLES, "STYLES"),
            (Sections::FRAGMENTS, "FRAGMENTS"),
            (Sections::IMAGES, "IMAGES"),
        ];
        let names: Vec<&str> = NAMES.iter().filter(|(s, _)| self.contains(*s)).map(|(_, n)| *n).collect();
        if names.is_empty() {
            f.write_str("Sections(NONE)")
        } else {
            write!(f, "Sections({})", names.join(" | "))
        }
    }
}
