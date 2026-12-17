//! PAL's text codecs (`PAL/pal/text/`): encoding names, and encode/decode round trips through the registry.

extern crate margen_wtf;

use std::os::raw::c_char;

#[repr(C)]
struct Bytes {
    data: *mut u8,
    length: usize,
}

extern "C" {
    fn margen_wtf_text_encoding_name(label: *const c_char, length: usize) -> Bytes;
    fn margen_wtf_text_encode(label: *const c_char, label_length: usize, utf8: *const c_char, length: usize, out: *mut Bytes) -> bool;
    fn margen_wtf_text_decode(
        label: *const c_char,
        label_length: usize,
        bytes: *const u8,
        length: usize,
        out: *mut Bytes,
        saw_error: *mut bool,
    ) -> bool;
    fn margen_wtf_bytes_free(bytes: Bytes);
}

/// Copy a buffer from the C side into a Vec and free it.
fn take(bytes: Bytes) -> Vec<u8> {
    let out = if bytes.length == 0 {
        Vec::new()
    } else {
        // SAFETY: data points to `length` bytes owned by the buffer until it is freed below.
        unsafe { std::slice::from_raw_parts(bytes.data, bytes.length) }.to_vec()
    };
    // SAFETY: the buffer came from the C side and is freed once.
    unsafe { margen_wtf_bytes_free(bytes) };
    out
}

/// The canonical name WebKit gives an encoding label, or None for an unknown label.
fn canonical_name(label: &str) -> Option<String> {
    // SAFETY: pointer and length describe `label`.
    let name = take(unsafe { margen_wtf_text_encoding_name(label.as_ptr().cast(), label.len()) });
    (!name.is_empty()).then(|| String::from_utf8(name).unwrap())
}

fn encode(label: &str, text: &str) -> Vec<u8> {
    let mut out = Bytes { data: std::ptr::null_mut(), length: 0 };
    // SAFETY: pointers and lengths describe `label` and `text`; `out` is written on success.
    let known = unsafe { margen_wtf_text_encode(label.as_ptr().cast(), label.len(), text.as_ptr().cast(), text.len(), &mut out) };
    assert!(known, "{label} is not a known encoding");
    take(out)
}

/// Decoded text and whether the decoder saw malformed input.
fn decode(label: &str, bytes: &[u8]) -> (String, bool) {
    let mut out = Bytes { data: std::ptr::null_mut(), length: 0 };
    let mut saw_error = false;
    // SAFETY: pointers and lengths describe `label` and `bytes`; `out` and `saw_error` are written on success.
    let known = unsafe {
        margen_wtf_text_decode(label.as_ptr().cast(), label.len(), bytes.as_ptr(), bytes.len(), &mut out, &mut saw_error)
    };
    assert!(known, "{label} is not a known encoding");
    (String::from_utf8(take(out)).expect("the C side returns UTF-8"), saw_error)
}

/// `text` encodes to exactly `bytes` and `bytes` decodes back to `text` without errors.
fn assert_round_trip(label: &str, text: &str, bytes: &[u8]) {
    assert_eq!(encode(label, text), bytes, "encoding {text:?} as {label}");
    assert_eq!(decode(label, bytes), (text.to_string(), false), "decoding {bytes:02x?} as {label}");
}

#[test]
fn codec_utf8_roundtrip() {
    assert_eq!(canonical_name("utf8").as_deref(), Some("UTF-8"));
    let text = "h\u{e9}llo, \u{4e16}\u{754c} \u{1f389}";
    assert_round_trip("UTF-8", text, text.as_bytes());
    // A lone continuation byte is malformed: it decodes to U+FFFD and is reported.
    assert_eq!(decode("UTF-8", b"a\x80b"), ("a\u{fffd}b".to_string(), true));
}

#[test]
fn codec_windows_1252_roundtrip() {
    // The Encoding Standard maps the Latin-1 labels to windows-1252.
    assert_eq!(canonical_name("latin1").as_deref(), Some("windows-1252"));
    assert_eq!(canonical_name("ISO-8859-1").as_deref(), Some("windows-1252"));
    // 0x80 is the euro sign in windows-1252 (a C1 control in ISO-8859-1).
    assert_round_trip("windows-1252", "caf\u{e9} \u{20ac}", &[0x63, 0x61, 0x66, 0xe9, 0x20, 0x80]);
}

#[test]
fn codec_shift_jis_roundtrip() {
    assert_eq!(canonical_name("sjis").as_deref(), Some("Shift_JIS"));
    // 日本語
    assert_round_trip("Shift_JIS", "\u{65e5}\u{672c}\u{8a9e}", &[0x93, 0xfa, 0x96, 0x7b, 0x8c, 0xea]);
}

#[test]
fn codec_gbk_roundtrip() {
    assert_eq!(canonical_name("gb2312").as_deref(), Some("GBK"));
    // 中文
    assert_round_trip("GBK", "\u{4e2d}\u{6587}", &[0xd6, 0xd0, 0xce, 0xc4]);
}

#[test]
fn codec_utf16le_roundtrip() {
    assert_eq!(canonical_name("utf-16").as_deref(), Some("UTF-16LE"));
    // A, the euro sign, and U+1F600 as a surrogate pair; no byte order mark.
    assert_round_trip("UTF-16LE", "A\u{20ac}\u{1f600}", &[0x41, 0x00, 0xac, 0x20, 0x3d, 0xd8, 0x00, 0xde]);
}

#[test]
fn codec_replacement() {
    // Encodings that are unsafe to decode map to the replacement encoding.
    assert_eq!(canonical_name("iso-2022-kr").as_deref(), Some("replacement"));
    assert_eq!(canonical_name("hz-gb-2312").as_deref(), Some("replacement"));
    // Any input decodes to a single U+FFFD, reported as an error.
    assert_eq!(decode("replacement", b"\x0e\x21\x21 any bytes"), ("\u{fffd}".to_string(), true));
    // It encodes as UTF-8.
    assert_eq!(encode("replacement", "\u{e9}"), "\u{e9}".as_bytes());
    // An unknown label names no encoding.
    assert_eq!(canonical_name("no-such-encoding"), None);
}
