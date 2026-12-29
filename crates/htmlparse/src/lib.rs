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
use core::{ffi::c_char, ops::Range};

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

/// A token and the part of the input it came from.
#[derive(Clone, Debug, PartialEq)]
pub struct SpannedToken {
    pub token: Token,
    /// The bytes of the input the token was read from: `&html[span]` is its source text, with character references as
    /// written.
    ///
    /// The spans follow each other without a gap, from 0 to the length of the input. Markup that gives no token (`</>`, or
    /// a tag that the input cuts off) belongs to the span of the token after it, which can be [`Token::Eof`].
    pub span: Range<usize>,
}

/// Tokenize an HTML document or fragment. The last token is always [`Token::Eof`].
///
/// Raw-text elements (`script`, `style`, `title`, `textarea`, `xmp`, `iframe`, `noembed`, `noframes`,
/// `plaintext`) switch the tokenizer state as the tree builder would, so their contents are not tokenized
/// as markup.
pub fn tokenize(html: &str) -> Vec<Token> {
    tokenize_spanned(html).into_iter().map(|spanned| spanned.token).collect()
}

/// [`tokenize`], with the place of every token in the input.
///
/// ```
/// use htmlparse::{tokenize_spanned, Token};
/// let html = "<p>Hi &amp; bye</p>";
/// let tokens = tokenize_spanned(html);
/// assert_eq!(tokens[1].token, Token::Characters("Hi & bye".into()));
/// assert_eq!(&html[tokens[1].span.clone()], "Hi &amp; bye");
/// ```
pub fn tokenize_spanned(html: &str) -> Vec<SpannedToken> {
    // SAFETY: the engine copies the input; the list and every pointer into it are used only inside this
    // function while the list is alive.
    unsafe {
        let list = margen_html_tokenize(html.as_ptr() as *const c_char, html.len());
        assert!(!list.is_null());
        let n = margen_html_tokens_len(list);
        let mut out: Vec<SpannedToken> = Vec::with_capacity(n);
        let mut position = Position::new(html);
        // The raw text element that is open: its text ends at its own end tag and nowhere else.
        let mut raw_text_element: Option<String> = None;
        for i in 0..n {
            let raw = &*margen_html_tokens_at(list, i);
            let mut start = out.last().map_or(0, |previous| previous.span.end);
            let end = position.advance_to(raw.end);
            let token = match raw.kind {
                1 => Token::Doctype {
                    name: text(raw.name, raw.name_len),
                    public_id: (raw.has_public_id != 0).then(|| text(raw.data, raw.data_len)),
                    system_id: (raw.has_system_id != 0).then(|| text(raw.system_id, raw.system_id_len)),
                    force_quirks: raw.force_quirks != 0,
                },
                2 => {
                    // An empty std::vector has a null data pointer, which from_raw_parts rejects.
                    let attrs: &[margen_html_attr] =
                        if raw.attr_count == 0 { &[] } else { core::slice::from_raw_parts(raw.attrs, raw.attr_count) };
                    let name = text(raw.name, raw.name_len);
                    raw_text_element = is_raw_text_element(&name).then(|| name.clone());
                    Token::StartTag {
                        name,
                        attributes: attrs.iter().map(|a| (text(a.name, a.name_len), text(a.value, a.value_len))).collect(),
                        self_closing: raw.self_closing != 0,
                    }
                }
                3 => {
                    let name = text(raw.name, raw.name_len);
                    if raw_text_element.take().as_deref() == Some(name.as_str()) {
                        // The text before this end tag was given out after the tokenizer had read the tag's name.
                        if let Some(SpannedToken { token: Token::Characters(_), span }) = out.last_mut() {
                            if let Some(tag) = html[span.clone()].rfind("</") {
                                span.end = span.start + tag;
                                start = span.end;
                            }
                        }
                    }
                    Token::EndTag { name }
                }
                4 => Token::Comment(text(raw.data, raw.data_len)),
                5 => {
                    let characters = text(raw.data, raw.data_len);
                    if let Some(SpannedToken { token: Token::Characters(previous), span }) = out.last_mut() {
                        previous.push_str(&characters);
                        span.end = end;
                        continue;
                    }
                    Token::Characters(characters)
                }
                6 => {
                    // An end tag that the input cuts off gives no token, but the text before it was given out after the
                    // tag's name too.
                    if let (Some(name), Some(SpannedToken { token: Token::Characters(characters), span })) =
                        (raw_text_element.take(), out.last_mut())
                    {
                        if let Some(tag) = cut_off_end_tag(&html[span.clone()], characters, &name) {
                            span.end = span.start + tag;
                            start = span.end;
                        }
                    }
                    Token::Eof
                }
                7 => Token::ProcessingInstruction { target: text(raw.name, raw.name_len), data: text(raw.data, raw.data_len) },
                _ => continue,
            };
            out.push(SpannedToken { token, span: start..end });
        }
        margen_html_tokens_free(list);
        match out.last_mut() {
            // The end-of-file marker is one more character than the input has; the position stops at the input's end.
            Some(last) if last.token == Token::Eof => last.span.end = html.len(),
            last => {
                let start = last.map_or(0, |last| last.span.end);
                out.push(SpannedToken { token: Token::Eof, span: start..html.len() });
            }
        }
        out
    }
}

/// Whether the content of the element is text up to its own end tag (the shim switches the tokenizer for these names).
fn is_raw_text_element(name: &str) -> bool {
    matches!(name, "script" | "style" | "xmp" | "iframe" | "noembed" | "noframes" | "title" | "textarea")
}

/// Where the unfinished end tag of the raw text element `name` starts in `source`, if `source` ends in one. `source` is
/// the part of the input that the tokenizer had read when it gave out `characters`, the last text of the element.
fn cut_off_end_tag(source: &str, characters: &str, name: &str) -> Option<usize> {
    let tag = source.rfind("</")?;
    // The tokenizer knows the end tag by the white space or "/" after its name. Without one, the name is still text.
    let after_name = source[tag + 2..].get(..name.len()).filter(|found| found.eq_ignore_ascii_case(name))?.len() + tag + 2;
    if !matches!(&source[after_name..], " " | "\t" | "\n" | "\r" | "\x0C" | "/") {
        return None;
    }
    // In a script, the end tag of a `<script>` inside `<!--` is text. Every "</" of the source is then in the text too:
    // a script has no character references that could add or hide one.
    let is_text = name == "script" && characters.matches("</").count() == source.matches("</").count();
    (!is_text).then_some(tag)
}

/// Follows the engine's position in the input. The engine counts UTF-16 code units, Rust strings are UTF-8.
struct Position<'a> {
    rest: core::str::Chars<'a>,
    length: usize,
    units: usize,
}

impl<'a> Position<'a> {
    fn new(html: &'a str) -> Position<'a> {
        Position { rest: html.chars(), length: html.len(), units: 0 }
    }

    /// The byte offset of the character `units` UTF-16 code units from the start. Offsets only grow from call to call.
    fn advance_to(&mut self, units: usize) -> usize {
        while self.units < units {
            match self.rest.next() {
                Some(character) => self.units += character.len_utf16(),
                None => break,
            }
        }
        self.length - self.rest.as_str().len()
    }
}
