//! Text encodings of the WHATWG Encoding Standard (`encoding_rs`): finding an encoding by label, decoding bytes to
//! text and encoding text to bytes.
//!
//! Everything here is the Encoding Standard's algorithm and nothing else: no operating system converter is called, so
//! the same bytes decode to the same text on every platform.

use alloc::borrow::Cow;
use alloc::string::String;
use alloc::vec::Vec;

/// One of the encodings the Encoding Standard defines (`UTF-8`, `windows-1252`, `Shift_JIS`, `GBK`, ...).
#[derive(Clone, Copy, PartialEq, Eq)]
pub struct Encoding(&'static encoding_rs::Encoding);

impl core::fmt::Debug for Encoding {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.debug_tuple("Encoding").field(&self.name()).finish()
    }
}

/// The result of decoding.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Decoded<'a> {
    pub text: Cow<'a, str>,
    /// The encoding that was used: the one asked for, unless the bytes began with a byte order mark.
    pub encoding: Encoding,
    /// Whether any byte sequence was malformed (each became U+FFFD).
    pub had_errors: bool,
}

impl Encoding {
    /// UTF-8, the encoding of the web platform.
    pub const UTF_8: Encoding = Encoding(encoding_rs::UTF_8);

    /// The encoding a label names, per the standard's "get an encoding": surrounding ASCII whitespace is ignored and
    /// the match is case-insensitive. `None` for an unknown label.
    pub fn for_label(label: &str) -> Option<Encoding> {
        encoding_rs::Encoding::for_label(label.as_bytes()).map(Encoding)
    }

    /// The encoding's name (`windows-1252`, `Shift_JIS`, ...), as `TextDecoder.encoding` reports it in lowercase.
    pub fn name(&self) -> &'static str {
        self.0.name()
    }

    /// Whether ASCII bytes decode to themselves (false for UTF-16 and ISO-2022-JP).
    pub fn is_ascii_compatible(&self) -> bool {
        self.0.is_ascii_compatible()
    }

    /// Decode a whole byte string. A leading byte order mark selects UTF-8, UTF-16LE or UTF-16BE whatever this
    /// encoding is, and is removed ("decode" in the standard). Malformed input becomes U+FFFD.
    pub fn decode<'a>(&self, bytes: &'a [u8]) -> Decoded<'a> {
        let (text, encoding, had_errors) = self.0.decode(bytes);
        Decoded {
            text,
            encoding: Encoding(encoding),
            had_errors,
        }
    }

    /// Like `decode`, but a byte order mark is not looked for ("UTF-8 decode without BOM" for UTF-8).
    pub fn decode_without_bom_handling<'a>(&self, bytes: &'a [u8]) -> Decoded<'a> {
        let (text, had_errors) = self.0.decode_without_bom_handling(bytes);
        Decoded {
            text,
            encoding: *self,
            had_errors,
        }
    }

    /// Encode text. A character the encoding cannot represent becomes a decimal numeric character reference
    /// (`&#9731;`), as the standard's encoder does for HTML form submission. The UTF-16 encodings and `replacement`
    /// encode as UTF-8, as the standard says. The second value is the encoding that was actually used.
    pub fn encode<'a>(&self, text: &'a str) -> (Cow<'a, [u8]>, Encoding) {
        let (bytes, encoding, _unmappable) = self.0.encode(text);
        (bytes, Encoding(encoding))
    }
}

/// Decode `bytes` as UTF-8 with a byte order mark honoured, the way a page of unknown origin is read by default.
pub fn decode_utf8(bytes: &[u8]) -> String {
    Encoding::UTF_8.decode(bytes).text.into_owned()
}

/// The names of every encoding the standard defines, in the standard's order.
pub fn all_encoding_names() -> Vec<&'static str> {
    use encoding_rs::*;
    [
        UTF_8,
        IBM866,
        ISO_8859_2,
        ISO_8859_3,
        ISO_8859_4,
        ISO_8859_5,
        ISO_8859_6,
        ISO_8859_7,
        ISO_8859_8,
        ISO_8859_8_I,
        ISO_8859_10,
        ISO_8859_13,
        ISO_8859_14,
        ISO_8859_15,
        ISO_8859_16,
        KOI8_R,
        KOI8_U,
        MACINTOSH,
        WINDOWS_874,
        WINDOWS_1250,
        WINDOWS_1251,
        WINDOWS_1252,
        WINDOWS_1253,
        WINDOWS_1254,
        WINDOWS_1255,
        WINDOWS_1256,
        WINDOWS_1257,
        WINDOWS_1258,
        X_MAC_CYRILLIC,
        GBK,
        GB18030,
        BIG5,
        EUC_JP,
        ISO_2022_JP,
        SHIFT_JIS,
        EUC_KR,
        REPLACEMENT,
        UTF_16BE,
        UTF_16LE,
        X_USER_DEFINED,
    ]
    .iter()
    .map(|e| e.name())
    .collect()
}
