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

use std::os::raw::c_char;

// The tokenizer's native code needs WTF; make sure its static library is part of the link.
extern crate margen_wtf;
// The CSS font values, and the code above them that measures text, call the font layer, which loads its fonts through
// Skia: naming the crate links its library together with Skia and the system font libraries.
extern crate textshape;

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

// MARK: - Parsing and serialization

#[repr(C)]
struct RawRules {
    _private: [u8; 0],
}

extern "C" {
    fn margen_css_string_free(s: *mut c_char);
    fn margen_css_parse_value(prop: *const c_char, prop_len: usize, value: *const c_char, value_len: usize, out_len: *mut usize) -> *mut c_char;
    fn margen_css_parse_declarations(css: *const c_char, len: usize, out_len: *mut usize) -> *mut c_char;
    fn margen_css_parse_selector_list(css: *const c_char, len: usize, out_len: *mut usize) -> *mut c_char;
    fn margen_css_parse_stylesheet(css: *const c_char, len: usize) -> *mut RawRules;
    fn margen_css_rules_len(rules: *const RawRules) -> usize;
    fn margen_css_rules_type(rules: *const RawRules, index: usize) -> u32;
    fn margen_css_rules_selector(rules: *const RawRules, index: usize, len: *mut usize) -> *const c_char;
    fn margen_css_rules_declarations(rules: *const RawRules, index: usize, len: *mut usize) -> *const c_char;
    fn margen_css_rules_field(rules: *const RawRules, index: usize, field: u32, len: *mut usize) -> *const c_char;
    fn margen_css_rules_layer_count(rules: *const RawRules, index: usize) -> usize;
    fn margen_css_rules_has_import_layer(rules: *const RawRules, index: usize) -> u32;
    fn margen_css_rules_layer_segment_count(rules: *const RawRules, index: usize, layer: usize) -> usize;
    fn margen_css_rules_layer_segment(rules: *const RawRules, index: usize, layer: usize, segment: usize, len: *mut usize) -> *const c_char;
    fn margen_css_rules_free(rules: *mut RawRules);
}

/// WebCore atoms and name tables belong to the thread that creates them, so every parser call runs on one dedicated engine thread.
fn on_engine_thread<T: Send + 'static>(job: impl FnOnce() -> T + Send + 'static) -> T {
    use std::sync::{mpsc, Mutex, OnceLock};
    type Job = Box<dyn FnOnce() + Send>;
    static ENGINE: OnceLock<Mutex<mpsc::Sender<Job>>> = OnceLock::new();
    let sender = ENGINE.get_or_init(|| {
        let (tx, rx) = mpsc::channel::<Job>();
        std::thread::Builder::new()
            .name("cssparse-engine".into())
            .stack_size(64 << 20)
            .spawn(move || {
                for job in rx {
                    job();
                }
            })
            .expect("spawn the cssparse engine thread");
        Mutex::new(tx)
    });
    let (done_tx, done_rx) = mpsc::channel();
    sender.lock().unwrap().send(Box::new(move || {
        let _ = done_tx.send(job());
    })).expect("the cssparse engine thread is running");
    done_rx.recv().expect("the cssparse engine thread answered")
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
    pub const STYLE: u32 = 1;
    pub const IMPORT: u32 = 3;
    pub const MEDIA: u32 = 4;
    pub const NAMESPACE: u32 = 10;
    pub const SUPPORTS: u32 = 12;
    pub const LAYER_BLOCK: u32 = 16;
    pub const LAYER_STATEMENT: u32 = 17;
}

/// A top-level rule of a parsed style sheet.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Rule {
    /// WebCore's `StyleRuleType` (1 style, 3 import, 4 media, 10 namespace, 12 supports, 16 layer block, 17 layer statement, ...; see [`rule_type`]).
    pub rule_type: u32,
    /// For style rules: the serialized selector list, else empty.
    pub selector: String,
    /// For style rules: the serialized declaration block, else empty.
    pub declarations: String,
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

/// Parse a style sheet and return its top-level rules in source order, exactly as the engine's parser retains them for a standalone sheet:
/// leading `@layer` statements, then `@import`, then `@namespace`, then the other rules. `@charset` is not a rule (it only selects the encoding).
/// As in the engine, an `@import` after any other rule (leading `@layer` statements and `@charset` excepted) and an `@namespace` after any rule other
/// than `@import`/leading `@layer` are invalid and dropped by the parser. An `@import` is returned as a rule and never fetched.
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
        let mut out = Vec::with_capacity(n);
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
            out.push(Rule {
                rule_type: margen_css_rules_type(rules, i),
                selector: to_string(sp, sl),
                declarations: to_string(dp, dl),
                href: field(i, 0),
                namespace_prefix: field(i, 1),
                namespace_uri: field(i, 2),
                layers,
                import_layer: margen_css_rules_has_import_layer(rules, i) != 0,
            });
        }
        margen_css_rules_free(rules);
        out
    }
}
