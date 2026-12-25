//! WebKit's CSS parser, usable on its own: the CSS Syntax Level 3 tokenizer, parsers for property
//! values, declaration lists, selector lists and whole style sheets, and serialization back to
//! canonical CSS text.
//!
//! To parse values correctly the crate compiles WebKit's CSS object model and value types too, but
//! nothing that needs a document: no DOM, no selector matching, no style resolution, no layout, and no
//! loading (`@import` is reported as a rule, never fetched). Results are plain Rust values.
//!
//! ```
//! use cssparse::{tokenize, TokenKind};
//! let tokens = tokenize("a { width: 10px }");
//! assert!(tokens.iter().any(|t| t.kind == TokenKind::Dimension && t.unit.as_deref() == Some("px")));
//! ```

#![no_std]

extern crate alloc;

use alloc::{borrow::ToOwned, string::String, vec::Vec};
use core::ffi::c_char;

mod component_value;
pub use component_value::{parse_component_values, parse_value_components, ComponentValue, MAX_DEPTH};

// The tokenizer's native code needs WTF; make sure its static library is part of the link.
extern crate margen_wtf;
// The CSS font properties and font face rules compute with the font values (font descriptions, feature settings, text
// flags); naming the crate links its library.
extern crate fontvalues;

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
        unsafe { core::mem::transmute::<u32, TokenKind>(raw) }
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

/// The crate's C functions, generated from `include/margen/cssparse.h` (see `margen_build::Ffi`). The safe API is
/// built on them; they are public for the crates above, whose generated declarations name the types they share.
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}
use sys::*;

unsafe fn to_string(ptr: *const c_char, len: usize) -> String {
    if len == 0 {
        return String::new();
    }
    String::from_utf8_lossy(core::slice::from_raw_parts(ptr as *const u8, len)).into_owned()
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

// MARK: - Parsing and serialization

/// WebCore atoms and name tables belong to the thread that creates them, so every parser call runs on the process's
/// [engine thread](margen_wtf::engine), once `webnames` has built the name tables there.
fn on_engine_thread<T: Send>(job: impl FnOnce() -> T + Send) -> T {
    webnames::NAME_TABLES.run(job)
}

unsafe fn take_string(ptr: *mut c_char, len: usize) -> Option<String> {
    if ptr.is_null() {
        return None;
    }
    let s = to_string(ptr, len);
    margen_css_string_free(ptr);
    Some(s)
}

/// Parse `value` as the value of the CSS property `property` and return its serialization, or `None` when the
/// property is unknown or the value does not parse (`parse_value("color", "RED")` is `Some("red")`).
pub fn parse_value(property: &str, value: &str) -> Option<String> {
    let (property, value) = (property.to_owned(), value.to_owned());
    on_engine_thread(move || parse_value_here(&property, &value))
}

fn parse_value_here(property: &str, value: &str) -> Option<String> {
    // SAFETY: the engine copies both inputs; the returned buffer is freed by `take_string`.
    unsafe {
        let mut len = 0usize;
        let ptr = margen_css_parse_value(property.as_ptr() as *const c_char, property.len(), value.as_ptr() as *const c_char, value.len(), &mut len);
        take_string(ptr, len)
    }
}

/// Parse a declaration list (the content of a `style` attribute) and return it serialized, or `None` when
/// nothing in it is a valid declaration.
pub fn parse_declarations(css: &str) -> Option<String> {
    let css = css.to_owned();
    on_engine_thread(move || parse_declarations_here(&css))
}

fn parse_declarations_here(css: &str) -> Option<String> {
    // SAFETY: as for `parse_value`.
    unsafe {
        let mut len = 0usize;
        let ptr = margen_css_parse_declarations(css.as_ptr() as *const c_char, css.len(), &mut len);
        take_string(ptr, len)
    }
}

/// Parse a selector list and return its serialization, or `None` when it is invalid.
pub fn parse_selector_list(css: &str) -> Option<String> {
    let css = css.to_owned();
    on_engine_thread(move || parse_selector_list_here(&css))
}

fn parse_selector_list_here(css: &str) -> Option<String> {
    // SAFETY: as for `parse_value`.
    unsafe {
        let mut len = 0usize;
        let ptr = margen_css_parse_selector_list(css.as_ptr() as *const c_char, css.len(), &mut len);
        take_string(ptr, len)
    }
}

/// WebCore's `StyleRuleType` numbers for the rules `parse_stylesheet` reports.
pub mod rule_type {
    /// A style rule with nothing nested in it.
    pub const STYLE: u32 = 1;
    pub const IMPORT: u32 = 3;
    pub const MEDIA: u32 = 4;
    pub const FONT_FACE: u32 = 5;
    pub const PAGE: u32 = 6;
    pub const KEYFRAMES: u32 = 7;
    /// One keyframe inside `@keyframes`.
    pub const KEYFRAME: u32 = 8;
    pub const NAMESPACE: u32 = 10;
    pub const COUNTER_STYLE: u32 = 11;
    pub const SUPPORTS: u32 = 12;
    pub const FONT_FEATURE_VALUES: u32 = 14;
    pub const VIEW_TRANSITION: u32 = 15;
    pub const LAYER_BLOCK: u32 = 16;
    pub const LAYER_STATEMENT: u32 = 17;
    pub const CONTAINER: u32 = 18;
    pub const FONT_PALETTE_VALUES: u32 = 19;
    pub const PROPERTY: u32 = 21;
    /// A style rule with rules nested in it, or a style rule nested in another (CSS Nesting).
    pub const STYLE_WITH_NESTING: u32 = 22;
    pub const SCOPE: u32 = 23;
    pub const STARTING_STYLE: u32 = 24;
    /// Declarations that stand after a nested rule, or directly in a conditional rule nested in a style rule.
    pub const NESTED_DECLARATIONS: u32 = 25;
    pub const POSITION_TRY: u32 = 26;
    pub const FUNCTION: u32 = 27;
    /// The declarations in the body of `@function`.
    pub const FUNCTION_DECLARATIONS: u32 = 28;
}

/// A rule of a parsed style sheet, with the rules inside it.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Rule {
    /// What kind of rule it is: one of the constants of [`rule_type`], WebCore's own numbers.
    pub rule_type: u32,
    /// For style rules: the serialized selector list, else empty.
    pub selector: String,
    /// What stands between the name of an at-rule and its block, serialized: the condition of `@media`, `@supports`,
    /// `@container` and `@scope`, the name of `@keyframes`, `@property`, `@counter-style` and the like, the name and the
    /// parameters of `@function`, the selector of `@page`, the font families of `@font-feature-values`. For a keyframe its
    /// offsets, and for `@import` the `supports()` condition and the media queries. Empty for style rules, and for `@layer`
    /// and `@namespace`, which have fields of their own.
    pub prelude: String,
    /// The declarations or descriptors directly in the rule, serialized, else empty.
    pub declarations: String,
    /// The rules inside this one, in source order: those of `@media` and the other rules with rules in their block, the
    /// keyframes of `@keyframes`, and the rules nested in a style rule, whose selectors are written as in the source, with
    /// their `&`.
    pub rules: Vec<Rule>,
    /// For `@import`: the specifier as written. Imports are reported, never fetched: the standalone parser has no loader.
    pub href: String,
    /// For `@namespace`: the prefix (empty for the default namespace).
    pub namespace_prefix: String,
    /// For `@namespace`: the namespace URI.
    pub namespace_uri: String,
    /// Cascade layer names, each as its dotted segments: every name of a `@layer a, b.c;` statement, the one name of a `@layer x { }` block, or the
    /// name of an `@import ... layer(x)` (see `import_layer`). Empty for other rules.
    pub layers: Vec<Vec<String>>,
    /// For `@import`: it has a `layer` or `layer(name)` clause. The anonymous `layer` has this set and an empty segment list in `layers[0]`.
    pub import_layer: bool,
}

/// Parse a style sheet and return its rules in source order, each with the rules inside it, exactly as the engine's parser retains them for a standalone sheet:
/// leading `@layer` statements, then `@import`, then `@namespace`, then the other rules. `@charset` is not a rule (it only selects the encoding).
/// As in the engine, an `@import` after any other rule (leading `@layer` statements and `@charset` excepted) and an `@namespace` after any rule other
/// than `@import`/leading `@layer` are invalid and dropped by the parser. An `@import` is returned as a rule and never fetched.
///
/// ```
/// let rules = cssparse::parse_stylesheet("@media (width > 600px) { .a { color: RED } }");
/// assert_eq!(rules[0].prelude, "(width > 600px)");
/// assert_eq!(rules[0].rules[0].selector, ".a");
/// assert_eq!(rules[0].rules[0].declarations, "color: red;");
/// ```
pub fn parse_stylesheet(css: &str) -> Vec<Rule> {
    let css = css.to_owned();
    on_engine_thread(move || parse_stylesheet_here(&css))
}

fn parse_stylesheet_here(css: &str) -> Vec<Rule> {
    // SAFETY: the engine copies the input; the list is freed below and every pointer read stays inside this function.
    unsafe {
        let rules = margen_css_parse_stylesheet(css.as_ptr() as *const c_char, css.len());
        assert!(!rules.is_null());
        let n = margen_css_rules_len(rules);
        // The native list has a rule, then the rules inside it, then the next rule. `open` holds the rules whose inside is
        // being read, the innermost last: its length is the depth of the next rule.
        let mut out = Vec::new();
        let mut open: Vec<Rule> = Vec::new();
        let field = |i: usize, which: u32| {
            let mut len = 0usize;
            let ptr = margen_css_rules_field(rules, i, which, &mut len);
            to_string(ptr, len)
        };
        for i in 0..n {
            let (mut sl, mut dl) = (0usize, 0usize);
            let sp = margen_css_rules_selector(rules, i, &mut sl);
            let dp = margen_css_rules_declarations(rules, i, &mut dl);
            let layers = (0..margen_css_rules_layer_count(rules, i))
                .map(|l| {
                    (0..margen_css_rules_layer_segment_count(rules, i, l))
                        .map(|k| {
                            let mut len = 0usize;
                            let ptr = margen_css_rules_layer_segment(rules, i, l, k, &mut len);
                            to_string(ptr, len)
                        })
                        .collect()
                })
                .collect();
            close_rules(&mut out, &mut open, margen_css_rules_depth(rules, i) as usize);
            open.push(Rule {
                rule_type: margen_css_rules_type(rules, i),
                selector: to_string(sp, sl),
                prelude: field(i, 3),
                declarations: to_string(dp, dl),
                rules: Vec::new(),
                href: field(i, 0),
                namespace_prefix: field(i, 1),
                namespace_uri: field(i, 2),
                layers,
                import_layer: margen_css_rules_has_import_layer(rules, i) != 0,
            });
        }
        close_rules(&mut out, &mut open, 0);
        margen_css_rules_free(rules);
        out
    }
}

/// Moves the open rules at `depth` and deeper to where they belong: into the rule they are in, or to the sheet's own rules.
fn close_rules(sheet: &mut Vec<Rule>, open: &mut Vec<Rule>, depth: usize) {
    while open.len() > depth {
        if let Some(rule) = open.pop() {
            open.last_mut().map_or(&mut *sheet, |parent| &mut parent.rules).push(rule);
        }
    }
}
