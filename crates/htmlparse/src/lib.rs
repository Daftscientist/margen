//! HTML tokenizer from WebKit, usable on its own.
//!
//! Implements the HTML Standard's tokenization stage (character references, comments, processing
//! instructions, DOCTYPEs, raw text elements) without a tree builder or DOM: the crate compiles only the
//! tokenizer, the entity table, the segmented input string and the WTF support library.
//!
//! ```
//! use htmlparse::{tokenize, Token};
//! let tokens = tokenize("<p class=a>Hi &amp; bye</p>");
//! assert!(matches!(&tokens[0], Token::StartTag { name, .. } if name == "p"));
//! assert!(tokens.iter().any(|t| matches!(t, Token::Characters(s) if s == "Hi & bye")));
//! ```

#![no_std]

extern crate alloc;

use alloc::{string::String, vec::Vec};
use core::ffi::c_char;

// The tokenizer's native code needs WTF; make sure its static library is part of the link.
extern crate margen_wtf;

/// A token of the HTML tokenization stage.
#[derive(Clone, Debug, PartialEq)]
pub enum Token {
    Doctype { name: String, public_id: Option<String>, system_id: Option<String>, force_quirks: bool },
    StartTag { name: String, attributes: Vec<(String, String)>, self_closing: bool },
    EndTag { name: String },
    Comment(String),
    /// A processing instruction, `<?target data>`. The `data` has no leading white space and no `?` at its
    /// end, so `<?hey   there?>` gives the target `hey` and the data `there`. Markup that does not fit
    /// (`<?1st>`, `<?a$>`, a target starting with `xml`) is a [`Token::Comment`] instead.
    ProcessingInstruction { target: String, data: String },
    /// A run of character data (adjacent character tokens are merged).
    Characters(String),
    Eof,
}

/// The crate's C functions, generated from `include/margen/htmlparse.h` (see `margen_build::Ffi`). The safe API is
/// built on them; they are public for the crates above, whose generated declarations name the types they share.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}
use sys::*;

unsafe fn text(ptr: *const c_char, len: usize) -> String {
    if len == 0 {
        return String::new();
    }
    String::from_utf8_lossy(core::slice::from_raw_parts(ptr as *const u8, len)).into_owned()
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
                    let attrs: &[margen_html_attr] =
                        if raw.attr_count == 0 { &[] } else { core::slice::from_raw_parts(raw.attrs, raw.attr_count) };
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
                7 => out.push(Token::ProcessingInstruction {
                    target: text(raw.name, raw.name_len),
                    data: text(raw.data, raw.data_len),
                }),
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
