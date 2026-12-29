// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! Finds the encoding an HTML document declares: the HTML Standard's "prescan a byte stream to determine its encoding"
//! (<https://html.spec.whatwg.org/multipage/parsing.html#prescan-a-byte-stream-to-determine-its-encoding>).

use alloc::{string::String, vec::Vec};

/// Runs the algorithm over `bytes`. `name_of` gives the name of the encoding a label stands for, or `None` when there is
/// none.
pub(crate) fn prescan(bytes: &[u8], name_of: impl Fn(&str) -> Option<String>) -> Option<String> {
    // "<?x" in UTF-16: only then can a document without a byte order mark be UTF-16.
    if bytes.starts_with(b"<\0?\0x\0") {
        return name_of("utf-16le");
    }
    if bytes.starts_with(b"\0<\0?\0x") {
        return name_of("utf-16be");
    }
    // The label came out of bytes that were read as ASCII, so the document is not UTF-16.
    let ascii_compatible = |label: &[u8]| {
        let name = name_of(core::str::from_utf8(label).ok()?)?;
        match name.as_str() {
            "UTF-16LE" | "UTF-16BE" => name_of("utf-8"),
            _ => Some(name),
        }
    };

    let mut input = Input { bytes, position: 0 };
    while input.position < bytes.len() {
        let rest = &bytes[input.position..];
        if rest.starts_with(b"<!--") {
            // The dashes of "-->" can be those of "<!--".
            input.position += 2;
            input.skip_past(b"-->");
        } else if rest.len() > 5 && rest[..5].eq_ignore_ascii_case(b"<meta") && (is_space(rest[5]) || rest[5] == b'/') {
            input.position += 5;
            if let Some(name) = input.meta_encoding(&ascii_compatible) {
                return Some(name);
            }
        } else if is_tag_start(rest) {
            while input.current().is_some_and(|byte| !is_space(byte) && byte != b'>') {
                input.position += 1;
            }
            while input.attribute().is_some() {}
            input.position += 1;
        } else if rest.starts_with(b"<!") || rest.starts_with(b"</") || rest.starts_with(b"<?") {
            input.skip_past(b">");
        } else {
            input.position += 1;
        }
    }
    xml_declaration_label(bytes).and_then(ascii_compatible)
}

/// `<` or `</` with a letter after it.
fn is_tag_start(bytes: &[u8]) -> bool {
    let name = bytes.strip_prefix(b"</").or_else(|| bytes.strip_prefix(b"<"));
    name.and_then(<[u8]>::first).is_some_and(u8::is_ascii_alphabetic)
}

fn is_space(byte: u8) -> bool {
    matches!(byte, b'\t' | b'\n' | 0x0C | b'\r' | b' ')
}

struct Input<'a> {
    bytes: &'a [u8],
    position: usize,
}

struct Attribute {
    /// Lower case.
    name: Vec<u8>,
    /// Lower case.
    value: Vec<u8>,
}

impl Input<'_> {
    fn current(&self) -> Option<u8> {
        self.bytes.get(self.position).copied()
    }

    fn skip_spaces(&mut self) {
        while self.current().is_some_and(is_space) {
            self.position += 1;
        }
    }

    /// Moves behind the next `end`, or to the end of the input when there is none.
    fn skip_past(&mut self, end: &[u8]) {
        let rest = &self.bytes[self.position..];
        self.position += rest.windows(end.len()).position(|window| window == end).map_or(rest.len(), |at| at + end.len());
    }

    /// The encoding of the `<meta>` whose attributes come next.
    fn meta_encoding(&mut self, name_of: &impl Fn(&[u8]) -> Option<String>) -> Option<String> {
        let mut seen: Vec<Vec<u8>> = Vec::new();
        let mut is_content_type = false;
        // A charset in `content` counts only next to http-equiv=content-type.
        let mut needs_content_type = false;
        let mut label: Option<Vec<u8>> = None;
        while let Some(attribute) = self.attribute() {
            if seen.contains(&attribute.name) {
                continue;
            }
            match attribute.name.as_slice() {
                b"http-equiv" => is_content_type = attribute.value == b"content-type",
                b"content" if label.is_none() => {
                    if let Some(charset) = charset_of_content(&attribute.value) {
                        label = Some(charset.to_vec());
                        needs_content_type = true;
                    }
                }
                b"charset" => {
                    label = Some(attribute.value);
                    needs_content_type = false;
                }
                _ => {}
            }
            seen.push(attribute.name);
        }
        if needs_content_type && !is_content_type {
            return None;
        }
        match name_of(&label?)? {
            // Nobody writes this label and means it.
            name if name == "x-user-defined" => Some("windows-1252".into()),
            name => Some(name),
        }
    }

    /// The standard's "get an attribute". `None` at the end of the tag, with the position on its `>`.
    fn attribute(&mut self) -> Option<Attribute> {
        while self.current().is_some_and(|byte| is_space(byte) || byte == b'/') {
            self.position += 1;
        }
        if self.current()? == b'>' {
            return None;
        }
        let mut attribute = Attribute { name: Vec::new(), value: Vec::new() };
        loop {
            match self.current()? {
                // An "=" at the start is part of the name.
                b'=' if !attribute.name.is_empty() => break,
                byte if is_space(byte) => {
                    self.skip_spaces();
                    if self.current()? != b'=' {
                        return Some(attribute);
                    }
                    break;
                }
                b'/' | b'>' => return Some(attribute),
                byte => attribute.name.push(byte.to_ascii_lowercase()),
            }
            self.position += 1;
        }
        // Behind the "=".
        self.position += 1;
        self.skip_spaces();
        match self.current()? {
            quote @ (b'"' | b'\'') => loop {
                self.position += 1;
                match self.current()? {
                    byte if byte == quote => {
                        self.position += 1;
                        return Some(attribute);
                    }
                    byte => attribute.value.push(byte.to_ascii_lowercase()),
                }
            },
            b'>' => Some(attribute),
            _ => {
                while let Some(byte) = self.current() {
                    if is_space(byte) || byte == b'>' {
                        return Some(attribute);
                    }
                    attribute.value.push(byte.to_ascii_lowercase());
                    self.position += 1;
                }
                // The input ends inside the value.
                None
            }
        }
    }
}

/// The label in the `content` of a `<meta http-equiv=content-type>`, which is already in lower case: the standard's
/// "extracting a character encoding from a meta element".
fn charset_of_content(content: &[u8]) -> Option<&[u8]> {
    let mut rest = content;
    loop {
        let at = rest.windows(7).position(|window| window == b"charset")?;
        rest = skip_leading_spaces(&rest[at + 7..]);
        if let Some(value) = rest.strip_prefix(b"=") {
            let value = skip_leading_spaces(value);
            return match value.first()? {
                quote @ (b'"' | b'\'') => {
                    let value = &value[1..];
                    value.iter().position(|byte| byte == quote).map(|end| &value[..end])
                }
                _ => {
                    let end = value.iter().position(|&byte| is_space(byte) || byte == b';').unwrap_or(value.len());
                    Some(&value[..end])
                }
            };
        }
    }
}

fn skip_leading_spaces(bytes: &[u8]) -> &[u8] {
    &bytes[bytes.iter().position(|&byte| !is_space(byte)).unwrap_or(bytes.len())..]
}

/// The label in `<?xml ... encoding="...">` at the start of the bytes: the standard's "get an XML encoding".
fn xml_declaration_label(bytes: &[u8]) -> Option<&[u8]> {
    if !bytes.starts_with(b"<?xml") {
        return None;
    }
    let declaration = &bytes[..bytes.iter().position(|&byte| byte == b'>')?];
    // The control characters count as white space here.
    let skip = |bytes: &'_ [u8]| bytes.iter().position(|&byte| byte > 0x20).unwrap_or(bytes.len());
    let rest = &declaration[declaration.windows(8).position(|window| window == b"encoding")? + 8..];
    let rest = rest[skip(rest)..].strip_prefix(b"=")?;
    let rest = &rest[skip(rest)..];
    let quote = *rest.first().filter(|byte| matches!(byte, b'"' | b'\''))?;
    let label = &rest[1..];
    let label = &label[..label.iter().position(|&byte| byte == quote)?];
    (!label.iter().any(|&byte| byte <= 0x20)).then_some(label)
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A few encodings, named as the engine names them.
    fn name_of(label: &str) -> Option<String> {
        Some(match label.trim() {
            "utf-8" | "utf8" => "UTF-8".into(),
            "latin1" => "windows-1252".into(),
            "sjis" => "Shift_JIS".into(),
            "utf-16" | "utf-16le" => "UTF-16LE".into(),
            "utf-16be" => "UTF-16BE".into(),
            "x-user-defined" => "x-user-defined".into(),
            _ => return None,
        })
    }

    fn found(html: &[u8]) -> Option<String> {
        prescan(html, name_of)
    }

    #[test]
    fn meta_charset() {
        for html in [
            "<meta charset=utf8>",
            "<META CHARSET='UTF8'>",
            "<meta/charset=\"utf8\"/>",
            "<!doctype html><html lang=en><head><title>a > b</title><meta name=x charset = utf8 >",
            "<!-- <meta charset=sjis> --><meta charset=utf8>",
            "<!--><meta charset=utf8>",
            "<a title='<meta charset=sjis>'></a x='>'><meta charset=utf8>",
            "<meta charset=nonsense><meta charset=utf8>",
            "<meta charset=utf8 charset=sjis>",
            "<?php > <meta charset=utf8>",
            "< meta charset=sjis><meta charset=utf8>",
        ] {
            assert_eq!(found(html.as_bytes()).as_deref(), Some("UTF-8"), "{html}");
        }
        for html in ["", "<meta", "<meta charset", "<meta charset=", "<meta charset=utf8", "<metal charset=utf8>", "<meta charset='utf8>", "charset=utf8", "<!-- <meta charset=utf8>"] {
            assert_eq!(found(html.as_bytes()), None, "{html}");
        }
    }

    #[test]
    fn meta_http_equiv() {
        for html in [
            "<meta http-equiv=content-type content='text/html; charset=sjis'>",
            "<meta content='text/html; charset = \"sjis\"' http-equiv=Content-Type>",
            "<meta http-equiv=content-type content='charset charset=sjis; x'>",
        ] {
            assert_eq!(found(html.as_bytes()).as_deref(), Some("Shift_JIS"), "{html}");
        }
        assert_eq!(found(b"<meta content='text/html; charset=sjis'>"), None);
        assert_eq!(found(b"<meta http-equiv=refresh content='text/html; charset=sjis'>"), None);
        assert_eq!(found(b"<meta http-equiv=content-type content='charset=\"sjis'>"), None);
        // charset wins over content, whatever the order.
        assert_eq!(found(b"<meta charset=utf8 http-equiv=content-type content='charset=sjis'>").as_deref(), Some("UTF-8"));
        assert_eq!(found(b"<meta http-equiv=content-type content='charset=sjis' charset=utf8>").as_deref(), Some("UTF-8"));
    }

    #[test]
    fn encodings_that_cannot_be_meant() {
        assert_eq!(found(b"<meta charset=utf-16>").as_deref(), Some("UTF-8"));
        assert_eq!(found(b"<meta charset=x-user-defined>").as_deref(), Some("windows-1252"));
    }

    #[test]
    fn xml_declaration() {
        assert_eq!(found(b"<?xml version='1.0' encoding='sjis'?><html>").as_deref(), Some("Shift_JIS"));
        assert_eq!(found(b"<?xml encoding=\"utf-16\"?>").as_deref(), Some("UTF-8"));
        // A <meta> comes first.
        assert_eq!(found(b"<?xml encoding='sjis'?><meta charset=utf8>").as_deref(), Some("UTF-8"));
        assert_eq!(found(b" <?xml encoding='sjis'?>"), None);
        assert_eq!(found(b"<?xml encoding='s jis'?>"), None);
        assert_eq!(found(b"<\0?\0x\0m\0l\0").as_deref(), Some("UTF-16LE"));
        assert_eq!(found(b"\0<\0?\0x\0m\0l").as_deref(), Some("UTF-16BE"));
    }
}
