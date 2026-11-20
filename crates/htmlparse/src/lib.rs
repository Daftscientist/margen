//! HTML tokenizer from WebKit, usable on its own.
//!
//! Implements the HTML Standard's tokenization stage (character references, comments, DOCTYPEs, raw text
//! elements) without a tree builder or DOM: the crate compiles only the tokenizer, the entity table, the
//! segmented input string and the WTF support library.
//!
//! ```
//! use htmlparse::{tokenize, Token};
//! let tokens = tokenize("<p class=a>Hi &amp; bye</p>");
//! assert!(matches!(&tokens[0], Token::StartTag { name, .. } if name == "p"));
//! assert!(tokens.iter().any(|t| matches!(t, Token::Characters(s) if s == "Hi & bye")));
//! ```

use std::os::raw::c_char;

// The tokenizer's native code needs WTF; make sure its static library is part of the link.
extern crate margen_wtf;

/// A token of the HTML tokenization stage.
#[derive(Clone, Debug, PartialEq)]
pub enum Token {
    Doctype { name: String, public_id: Option<String>, system_id: Option<String>, force_quirks: bool },
    StartTag { name: String, attributes: Vec<(String, String)>, self_closing: bool },
    EndTag { name: String },
    Comment(String),
    /// A run of character data (adjacent character tokens are merged).
    Characters(String),
    Eof,
}

#[repr(C)]
struct RawAttr {
    name: *const c_char,
    name_len: usize,
    value: *const c_char,
    value_len: usize,
}

#[repr(C)]
struct RawToken {
    kind: u32,
    self_closing: u32,
    force_quirks: u32,
    has_public_id: u32,
    has_system_id: u32,
    reserved: u32,
    name: *const c_char,
    name_len: usize,
    data: *const c_char,
    data_len: usize,
    system_id: *const c_char,
    system_id_len: usize,
    attrs: *const RawAttr,
    attr_count: usize,
}

#[repr(C)]
struct RawTokens {
    _private: [u8; 0],
}

extern "C" {
    fn margen_html_tokenize(bytes: *const c_char, len: usize) -> *mut RawTokens;
    fn margen_html_tokens_len(list: *const RawTokens) -> usize;
    fn margen_html_tokens_at(list: *const RawTokens, index: usize) -> *const RawToken;
    fn margen_html_tokens_free(list: *mut RawTokens);
}

unsafe fn text(ptr: *const c_char, len: usize) -> String {
    if len == 0 {
        return String::new();
    }
    String::from_utf8_lossy(std::slice::from_raw_parts(ptr as *const u8, len)).into_owned()
}

/// Tokenize an HTML document or fragment. The last token is always [`Token::Eof`].
///
/// Raw-text elements (`script`, `style`, `title`, `textarea`, `xmp`, `iframe`, `noembed`, `noframes`,
/// `plaintext`) switch the tokenizer state as the tree builder would, so their contents are not tokenized
/// as markup.
pub fn tokenize(html: &str) -> Vec<Token> {
    // SAFETY: the engine copies the input; the list and every pointer into it are used only inside this
    // function while the list is alive.
    unsafe {
        let list = margen_html_tokenize(html.as_ptr() as *const c_char, html.len());
        assert!(!list.is_null());
        let n = margen_html_tokens_len(list);
        let mut out: Vec<Token> = Vec::with_capacity(n);
        for i in 0..n {
            let raw = &*margen_html_tokens_at(list, i);
            match raw.kind {
                1 => out.push(Token::Doctype {
                    name: text(raw.name, raw.name_len),
                    public_id: (raw.has_public_id != 0).then(|| text(raw.data, raw.data_len)),
                    system_id: (raw.has_system_id != 0).then(|| text(raw.system_id, raw.system_id_len)),
                    force_quirks: raw.force_quirks != 0,
                }),
                2 => {
                    // An empty std::vector has a null data pointer, which from_raw_parts rejects.
                    let attrs: &[RawAttr] =
                        if raw.attr_count == 0 { &[] } else { std::slice::from_raw_parts(raw.attrs, raw.attr_count) };
                    out.push(Token::StartTag {
                        name: text(raw.name, raw.name_len),
                        attributes: attrs.iter().map(|a| (text(a.name, a.name_len), text(a.value, a.value_len))).collect(),
                        self_closing: raw.self_closing != 0,
                    })
                }
                3 => out.push(Token::EndTag { name: text(raw.name, raw.name_len) }),
                4 => out.push(Token::Comment(text(raw.data, raw.data_len))),
                5 => {
                    let s = text(raw.data, raw.data_len);
                    if let Some(Token::Characters(prev)) = out.last_mut() {
                        prev.push_str(&s);
                    } else {
                        out.push(Token::Characters(s));
                    }
                }
                6 => out.push(Token::Eof),
                _ => {}
            }
        }
        margen_html_tokens_free(list);
        if out.last() != Some(&Token::Eof) {
            out.push(Token::Eof);
        }
        out
    }
}
