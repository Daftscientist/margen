//! CSS Syntax Level 3 tokenizer, from WebKit's `CSSTokenizer`.
//!
//! The crate compiles only the tokenizer and the WTF support library: no DOM, no style system, no layout.
//! Results are plain Rust values.
//!
//! ```
//! use cssparse::{tokenize, TokenKind};
//! let tokens = tokenize("a { width: 10px }");
//! assert!(tokens.iter().any(|t| t.kind == TokenKind::Dimension && t.unit.as_deref() == Some("px")));
//! ```

use std::os::raw::c_char;

// The tokenizer's native code needs WTF; make sure its static library is part of the link.
extern crate margen_wtf;

/// Token types of the CSS Syntax specification (same order as WebKit's `CSSParserTokenType`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u32)]
pub enum TokenKind {
    Ident = 0,
    Function,
    AtKeyword,
    Hash,
    Url,
    BadUrl,
    Delimiter,
    Number,
    Percentage,
    Dimension,
    IncludeMatch,
    DashMatch,
    PrefixMatch,
    SuffixMatch,
    SubstringMatch,
    Column,
    Whitespace,
    Newline,
    Cdo,
    Cdc,
    Colon,
    Semicolon,
    Comma,
    LeftParenthesis,
    RightParenthesis,
    LeftBracket,
    RightBracket,
    LeftBrace,
    RightBrace,
    String,
    BadString,
    Eof,
    Comment,
}

impl TokenKind {
    fn from_raw(raw: u32) -> TokenKind {
        assert!(raw <= TokenKind::Comment as u32, "unknown token kind {raw}");
        // SAFETY: repr(u32) enum with contiguous discriminants 0..=Comment, checked above.
        unsafe { std::mem::transmute::<u32, TokenKind>(raw) }
    }
}

/// One token with its payload copied out of the engine.
#[derive(Clone, Debug, PartialEq)]
pub struct Token {
    pub kind: TokenKind,
    /// Identifier, string, url, function name or at-keyword name (without the `@`/`#`), else empty.
    pub text: String,
    /// Numeric value for number, percentage and dimension tokens.
    pub number: Option<f64>,
    /// For numeric tokens: the value was written as an integer.
    pub is_integer: bool,
    /// Unit of a dimension token.
    pub unit: Option<String>,
    /// The delimiter character of a delimiter token.
    pub delimiter: Option<char>,
    /// For hash tokens: the hash is a valid identifier (an id selector).
    pub hash_is_id: bool,
}

#[repr(C)]
struct RawToken {
    kind: u32,
    delimiter: u32,
    number_kind: u32,
    sign: u32,
    hash_kind: u32,
    reserved: u32,
    number: f64,
    text: *const c_char,
    text_len: usize,
    unit: *const c_char,
    unit_len: usize,
}

#[repr(C)]
struct RawTokens {
    _private: [u8; 0],
}

extern "C" {
    fn margen_css_tokenize(utf8: *const c_char, len: usize) -> *mut RawTokens;
    fn margen_css_tokens_len(list: *const RawTokens) -> usize;
    fn margen_css_tokens_at(list: *const RawTokens, index: usize) -> *const RawToken;
    fn margen_css_tokens_free(list: *mut RawTokens);
}

unsafe fn to_string(ptr: *const c_char, len: usize) -> String {
    if len == 0 {
        return String::new();
    }
    String::from_utf8_lossy(std::slice::from_raw_parts(ptr as *const u8, len)).into_owned()
}

/// Tokenize a CSS string. The final token is always [`TokenKind::Eof`].
pub fn tokenize(css: &str) -> Vec<Token> {
    // SAFETY: the engine copies the input; the returned list is freed below and every pointer read stays
    // inside this function while the list is alive.
    unsafe {
        let list = margen_css_tokenize(css.as_ptr() as *const c_char, css.len());
        assert!(!list.is_null());
        let n = margen_css_tokens_len(list);
        let mut out = Vec::with_capacity(n);
        for i in 0..n {
            let raw = &*margen_css_tokens_at(list, i);
            let kind = TokenKind::from_raw(raw.kind);
            let numeric = matches!(kind, TokenKind::Number | TokenKind::Percentage | TokenKind::Dimension);
            out.push(Token {
                kind,
                text: to_string(raw.text, raw.text_len),
                number: numeric.then_some(raw.number),
                is_integer: numeric && raw.number_kind == 0,
                unit: (kind == TokenKind::Dimension).then(|| to_string(raw.unit, raw.unit_len)),
                delimiter: (kind == TokenKind::Delimiter).then(|| char::from_u32(raw.delimiter).unwrap_or('\u{FFFD}')),
                hash_is_id: kind == TokenKind::Hash && raw.hash_kind == 0,
            });
        }
        margen_css_tokens_free(list);
        out
    }
}
