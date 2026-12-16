//! Field numbers of `schema/snapshot.fbs`. A field's number is its position in its table's
//! declaration; numbers are part of the format and never change.

/// The 4-byte FlatBuffers file identifier: bytes 4 to 7 of every snapshot.
pub(crate) const FILE_IDENTIFIER: &[u8; 4] = b"MSNP";

/// Root table `Snapshot`.
pub(crate) mod snapshot {
    pub const VERSION_MAJOR: u16 = 0;
    pub const VERSION_MINOR: u16 = 1;
    pub const SECTIONS: u16 = 2;
    pub const VIEWPORT_WIDTH: u16 = 3;
    pub const VIEWPORT_HEIGHT: u16 = 4;
    pub const DEVICE_PIXEL_RATIO: u16 = 5;
    pub const STRINGS: u16 = 6;
    pub const NODES: u16 = 7;
    pub const BOXES: u16 = 8;
    pub const STYLES: u16 = 9;
    pub const LINES: u16 = 10;
    pub const FRAGMENTS: u16 = 11;
    pub const TRANSFORMS: u16 = 12;
    pub const CLIPS: u16 = 13;
    /// Since format 0.2.
    pub const IMAGES: u16 = 14;
}

/// Table `Nodes`.
pub(crate) mod nodes {
    pub const PARENT: u16 = 0;
    pub const KIND: u16 = 1;
    pub const NAME: u16 = 2;
    pub const ID_ATTR: u16 = 3;
    pub const CLASS_ATTR: u16 = 4;
    pub const TEXT: u16 = 5;
    pub const ATTR_FIRST: u16 = 6;
    pub const ATTR_COUNT: u16 = 7;
    pub const ATTR_NAME: u16 = 8;
    pub const ATTR_VALUE: u16 = 9;
    pub const BOX: u16 = 10;
}

/// Table `Boxes`.
pub(crate) mod boxes {
    pub const PARENT: u16 = 0;
    pub const NODE: u16 = 1;
    pub const PSEUDO: u16 = 2;
    pub const CLASS_NAME: u16 = 3;
    pub const ANONYMOUS: u16 = 4;
    pub const STYLE: u16 = 5;
    pub const BORDER_BOX: u16 = 6;
    pub const LOCAL_BOX: u16 = 7;
    pub const BOUNDING: u16 = 8;
    pub const PADDING: u16 = 9;
    pub const BORDER: u16 = 10;
    pub const MARGIN: u16 = 11;
    pub const TRANSFORM: u16 = 12;
    pub const CLIP: u16 = 13;
    pub const SCROLL_WIDTH: u16 = 14;
    pub const SCROLL_HEIGHT: u16 = 15;
}

/// Table `Lines`.
pub(crate) mod lines {
    pub const OWNER_BOX: u16 = 0;
    pub const RECT: u16 = 1;
    pub const BASELINE: u16 = 2;
}

/// Table `Fragments`.
pub(crate) mod fragments {
    pub const BOX: u16 = 0;
    pub const LINE: u16 = 1;
    pub const RECT: u16 = 2;
    pub const TEXT: u16 = 3;
    pub const START: u16 = 4;
    pub const END: u16 = 5;
    pub const FONT_FAMILY: u16 = 6;
    pub const FONT_SIZE: u16 = 7;
    pub const FONT_WEIGHT: u16 = 8;
    pub const RTL: u16 = 9;
}

/// Table `Styles`.
pub(crate) mod styles {
    pub const FIRST: u16 = 0;
    pub const COUNT: u16 = 1;
    pub const PROP: u16 = 2;
    pub const VALUE: u16 = 3;
    pub const USED: u16 = 4;
}

/// Table `Images` (since format 0.2).
pub(crate) mod images {
    pub const OWNER_BOX: u16 = 0;
    pub const KIND: u16 = 1;
    pub const RECT: u16 = 2;
    pub const SOURCE: u16 = 3;
    pub const NATURAL_WIDTH: u16 = 4;
    pub const NATURAL_HEIGHT: u16 = 5;
}
