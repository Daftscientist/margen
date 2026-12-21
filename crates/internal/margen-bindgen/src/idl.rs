//! A parser for WebKit's dialect of WebIDL.
//!
//! WebKit's `.idl` files are standard WebIDL plus a few things browsers' own generators accept:
//!
//! - C preprocessor blocks (`#if defined(ENABLE_WEBGL) && ENABLE_WEBGL ... #endif`), evaluated here against the engine's
//!   feature list (see [`Features`]);
//! - extended attributes with values standard WebIDL does not allow, such as `[Conditional=A&B]`, `[EnabledBySetting=A|B]`,
//!   `[Reflect="aria-label"]` or `[ConstantsEnum="Node::DocumentPosition"]`;
//! - extended attributes inside types (`sequence<[AtomString] DOMString>`).
//!
//! The parser keeps extended attribute values as text; their meaning is decided later (see `model.rs`).

use std::collections::BTreeSet;
use std::fmt;

/// An extended attribute list: `[Name, Name=Value, Name=(A, B)]`, in source order.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct ExtAttrs(pub Vec<(String, Option<String>)>);

impl ExtAttrs {
    /// The value of `name`, or `Some("")` if it is present without a value.
    pub fn get(&self, name: &str) -> Option<&str> {
        self.0.iter().find(|(n, _)| n == name).map(|(_, v)| v.as_deref().unwrap_or(""))
    }
    pub fn has(&self, name: &str) -> bool {
        self.0.iter().any(|(n, _)| n == name)
    }
    /// The value with surrounding quotes removed (`"aria-label"` becomes `aria-label`).
    pub fn get_unquoted(&self, name: &str) -> Option<String> {
        self.get(name).map(unquote)
    }
    /// Adds the attributes of `other` that `self` does not already have (members inherit their partial interface's attributes).
    pub fn inherit(&mut self, other: &ExtAttrs) {
        for (n, v) in &other.0 {
            if !self.has(n) {
                self.0.push((n.clone(), v.clone()));
            }
        }
    }
}

pub fn unquote(s: &str) -> String {
    let s = s.trim();
    if s.len() >= 2 && (s.starts_with('"') && s.ends_with('"') || s.starts_with('\'') && s.ends_with('\'')) {
        s[1..s.len() - 1].to_string()
    } else {
        s.to_string()
    }
}

/// A WebIDL type as written.
#[derive(Clone, Debug, PartialEq)]
pub struct Type {
    /// For a named type, its name (`DOMString`, `unsigned long long`, `Node`, `sequence`, `Promise`); for a union, `""`.
    pub name: String,
    /// Type arguments of generic types (`sequence<T>`, `FrozenArray<T>`, `Promise<T>`, `record<K, V>`) or the members of a union.
    pub args: Vec<Type>,
    pub union: bool,
    pub nullable: bool,
    pub ext: ExtAttrs,
}

impl Type {
    pub fn named(name: &str) -> Type {
        Type { name: name.to_string(), args: Vec::new(), union: false, nullable: false, ext: ExtAttrs::default() }
    }
}

impl fmt::Display for Type {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        if self.union {
            write!(f, "(")?;
            for (i, t) in self.args.iter().enumerate() {
                if i > 0 {
                    write!(f, " or ")?;
                }
                write!(f, "{t}")?;
            }
            write!(f, ")")?;
        } else {
            write!(f, "{}", self.name)?;
            if !self.args.is_empty() {
                write!(f, "<")?;
                for (i, t) in self.args.iter().enumerate() {
                    if i > 0 {
                        write!(f, ", ")?;
                    }
                    write!(f, "{t}")?;
                }
                write!(f, ">")?;
            }
        }
        if self.nullable {
            write!(f, "?")?;
        }
        Ok(())
    }
}

/// A default value or constant value as written (`false`, `0`, `"auto"`, `null`, `{}`, `[]`, `-Infinity`).
#[derive(Clone, Debug, PartialEq)]
pub enum Value {
    Bool(bool),
    Int(i64),
    Float(f64),
    Str(String),
    Null,
    EmptyDict,
    EmptySeq,
    Ident(String),
}

impl fmt::Display for Value {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Value::Bool(b) => write!(f, "{b}"),
            Value::Int(i) => write!(f, "{i}"),
            Value::Float(x) => write!(f, "{x}"),
            Value::Str(s) => write!(f, "\"{s}\""),
            Value::Null => write!(f, "null"),
            Value::EmptyDict => write!(f, "{{}}"),
            Value::EmptySeq => write!(f, "[]"),
            Value::Ident(s) => write!(f, "{s}"),
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct Argument {
    pub name: String,
    pub ty: Type,
    pub optional: bool,
    pub variadic: bool,
    pub default: Option<Value>,
    pub ext: ExtAttrs,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Special {
    Getter,
    Setter,
    Deleter,
    LegacyCaller,
}

#[derive(Clone, Debug, PartialEq)]
pub enum MemberKind {
    Const {
        ty: Type,
        name: String,
        value: Value,
    },
    Attribute {
        ty: Type,
        name: String,
        readonly: bool,
        is_static: bool,
        stringifier: bool,
        inherit: bool,
    },
    Operation {
        ret: Type,
        name: String,
        args: Vec<Argument>,
        is_static: bool,
        specials: Vec<Special>,
        stringifier: bool,
    },
    Constructor {
        args: Vec<Argument>,
    },
    /// A bare `stringifier;`.
    Stringifier,
    /// `iterable<...>`, `async iterable<...>`, `maplike<...>`, `setlike<...>`: kept so the coverage report can name them.
    Declaration {
        keyword: String,
        types: Vec<Type>,
        readonly: bool,
    },
}

#[derive(Clone, Debug, PartialEq)]
pub struct Member {
    pub kind: MemberKind,
    pub ext: ExtAttrs,
}

#[derive(Clone, Debug, PartialEq)]
pub struct DictMember {
    pub name: String,
    pub ty: Type,
    pub required: bool,
    pub default: Option<Value>,
    pub ext: ExtAttrs,
}

#[derive(Clone, Debug, PartialEq)]
pub enum DefKind {
    Interface { parent: Option<String>, members: Vec<Member>, partial: bool, mixin: bool },
    CallbackInterface { members: Vec<Member> },
    Namespace { members: Vec<Member>, partial: bool },
    Dictionary { parent: Option<String>, members: Vec<DictMember>, partial: bool },
    Enum { values: Vec<String> },
    Callback { ret: Type, args: Vec<Argument> },
    Typedef { ty: Type },
    Includes { mixin: String },
}

/// One top-level definition. For `A includes B;`, `name` is `A`.
#[derive(Clone, Debug, PartialEq)]
pub struct Definition {
    pub name: String,
    pub kind: DefKind,
    pub ext: ExtAttrs,
}

/// The set of `ENABLE_*` (and other) macros that are true in the engine build, for `#if` blocks and `[Conditional]`.
#[derive(Clone, Debug, Default)]
pub struct Features {
    pub enabled: BTreeSet<String>,
    pub disabled: BTreeSet<String>,
}

impl Features {
    /// Reads `#define NAME 0|1` lines (the format of WebKit's generated `cmakeconfig.h`).
    pub fn from_cmakeconfig(text: &str) -> Features {
        let mut f = Features::default();
        for line in text.lines() {
            let mut it = line.split_whitespace();
            if it.next() != Some("#define") {
                continue;
            }
            let (Some(name), Some(value)) = (it.next(), it.next()) else { continue };
            match value {
                "1" => {
                    f.disabled.remove(name);
                    f.enabled.insert(name.to_string());
                }
                "0" => {
                    f.enabled.remove(name);
                    f.disabled.insert(name.to_string());
                }
                _ => {}
            }
        }
        f
    }

    /// Is `ENABLE(name)` true? `name` is the part after `ENABLE_`.
    pub fn enable(&self, name: &str) -> Option<bool> {
        let key = format!("ENABLE_{name}");
        if self.enabled.contains(&key) {
            Some(true)
        } else if self.disabled.contains(&key) {
            Some(false)
        } else {
            None
        }
    }
}

#[derive(Debug)]
pub struct ParseError {
    pub file: String,
    pub line: usize,
    pub message: String,
}

impl fmt::Display for ParseError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{}:{}: {}", self.file, self.line, self.message)
    }
}

impl std::error::Error for ParseError {}

/// Evaluates `#if` / `#ifdef` / `#ifndef` / `#elif` / `#else` / `#endif` lines, blanking excluded lines (so line numbers stay
/// right). A condition that names an unknown macro is false, as in the C preprocessor.
pub fn preprocess(text: &str, features: &Features) -> String {
    // Each stack entry: (this branch is active, some earlier branch of this #if was taken, parent active).
    let mut stack: Vec<(bool, bool, bool)> = Vec::new();
    let mut out = String::with_capacity(text.len());
    for line in text.lines() {
        let t = line.trim_start();
        let active = stack.last().map(|s| s.0).unwrap_or(true);
        if let Some(rest) = t.strip_prefix('#') {
            let rest = rest.trim_start();
            let (word, expr) = rest.split_once(char::is_whitespace).unwrap_or((rest, ""));
            match word {
                "if" | "ifdef" | "ifndef" => {
                    let v = match word {
                        "if" => eval_condition(expr, features),
                        "ifdef" => macro_value(expr.trim(), features).is_some(),
                        _ => macro_value(expr.trim(), features).is_none(),
                    };
                    stack.push((active && v, v, active));
                }
                "elif" => {
                    if let Some(top) = stack.last_mut() {
                        let v = !top.1 && eval_condition(expr, features);
                        top.0 = top.2 && v;
                        top.1 |= v;
                    }
                }
                "else" => {
                    if let Some(top) = stack.last_mut() {
                        top.0 = top.2 && !top.1;
                        top.1 = true;
                    }
                }
                "endif" => {
                    stack.pop();
                }
                _ => {}
            }
            out.push('\n');
            continue;
        }
        if active {
            out.push_str(line);
        }
        out.push('\n');
    }
    out
}

fn macro_value(name: &str, features: &Features) -> Option<i64> {
    if features.enabled.contains(name) {
        Some(1)
    } else if features.disabled.contains(name) {
        Some(0)
    } else {
        None
    }
}

/// Evaluates a preprocessor condition made of `defined(X)`, `defined X`, `ENABLE(X)`, `X`, `!`, `&&`, `||`, parentheses and
/// integer literals.
pub fn eval_condition(expr: &str, features: &Features) -> bool {
    let tokens = cond_tokens(expr);
    let mut pos = 0;
    cond_or(&tokens, &mut pos, features) != 0
}

fn cond_tokens(expr: &str) -> Vec<String> {
    let mut out = Vec::new();
    let chars: Vec<char> = expr.chars().collect();
    let mut i = 0;
    while i < chars.len() {
        let c = chars[i];
        if c.is_whitespace() {
            i += 1;
        } else if c == '/' && chars.get(i + 1) == Some(&'/') {
            break;
        } else if c.is_alphanumeric() || c == '_' {
            let s = i;
            while i < chars.len() && (chars[i].is_alphanumeric() || chars[i] == '_') {
                i += 1;
            }
            out.push(chars[s..i].iter().collect());
        } else if (c == '&' || c == '|') && chars.get(i + 1) == Some(&c) {
            out.push(format!("{c}{c}"));
            i += 2;
        } else {
            out.push(c.to_string());
            i += 1;
        }
    }
    out
}

fn cond_or(t: &[String], pos: &mut usize, f: &Features) -> i64 {
    let mut v = cond_and(t, pos, f);
    while t.get(*pos).map(String::as_str) == Some("||") {
        *pos += 1;
        let r = cond_and(t, pos, f);
        v = (v != 0 || r != 0) as i64;
    }
    v
}

fn cond_and(t: &[String], pos: &mut usize, f: &Features) -> i64 {
    let mut v = cond_unary(t, pos, f);
    while t.get(*pos).map(String::as_str) == Some("&&") {
        *pos += 1;
        let r = cond_unary(t, pos, f);
        v = (v != 0 && r != 0) as i64;
    }
    v
}

fn cond_unary(t: &[String], pos: &mut usize, f: &Features) -> i64 {
    let Some(tok) = t.get(*pos).cloned() else { return 0 };
    *pos += 1;
    match tok.as_str() {
        "!" => (cond_unary(t, pos, f) == 0) as i64,
        "(" => {
            let v = cond_or(t, pos, f);
            if t.get(*pos).map(String::as_str) == Some(")") {
                *pos += 1;
            }
            v
        }
        "defined" | "ENABLE" | "USE" | "PLATFORM" | "OS" | "HAVE" => {
            let paren = t.get(*pos).map(String::as_str) == Some("(");
            if paren {
                *pos += 1;
            }
            let name = t.get(*pos).cloned().unwrap_or_default();
            *pos += 1;
            if paren && t.get(*pos).map(String::as_str) == Some(")") {
                *pos += 1;
            }
            match tok.as_str() {
                "defined" => macro_value(&name, f).is_some() as i64,
                "ENABLE" => f.enable(&name).unwrap_or(false) as i64,
                _ => macro_value(&format!("{tok}_{name}"), f).unwrap_or(0),
            }
        }
        _ => tok.parse::<i64>().ok().or_else(|| macro_value(&tok, f)).unwrap_or(0),
    }
}

#[derive(Clone, Debug, PartialEq)]
enum Tok {
    Ident(String),
    Int(i64),
    Float(f64),
    Str(String),
    Punct(char),
    Ellipsis,
}

struct Lexer;

impl Lexer {
    fn lex(text: &str, file: &str) -> Result<Vec<(Tok, usize)>, ParseError> {
        let b = text.as_bytes();
        let mut i = 0;
        let mut line = 1;
        let mut out = Vec::new();
        let err = |line: usize, message: String| ParseError { file: file.to_string(), line, message };
        while i < b.len() {
            let c = b[i];
            if c == b'\n' {
                line += 1;
                i += 1;
            } else if c.is_ascii_whitespace() {
                i += 1;
            } else if c == b'/' && b.get(i + 1) == Some(&b'/') {
                while i < b.len() && b[i] != b'\n' {
                    i += 1;
                }
            } else if c == b'/' && b.get(i + 1) == Some(&b'*') {
                i += 2;
                while i + 1 < b.len() && !(b[i] == b'*' && b[i + 1] == b'/') {
                    if b[i] == b'\n' {
                        line += 1;
                    }
                    i += 1;
                }
                i += 2;
            } else if c == b'"' || c == b'\'' {
                let s = i + 1;
                i += 1;
                while i < b.len() && b[i] != c {
                    i += 1;
                }
                if i >= b.len() {
                    return Err(err(line, "unterminated string".into()));
                }
                out.push((Tok::Str(text[s..i].to_string()), line));
                i += 1;
            } else if c.is_ascii_digit()
                || (c == b'-' && b.get(i + 1).is_some_and(|d| d.is_ascii_digit() || *d == b'.'))
                || (c == b'.' && b.get(i + 1).is_some_and(|d| d.is_ascii_digit()))
            {
                let s = i;
                if c == b'-' {
                    i += 1;
                }
                if b[i] == b'0' && matches!(b.get(i + 1), Some(b'x') | Some(b'X')) {
                    i += 2;
                    let hs = i;
                    while i < b.len() && b[i].is_ascii_hexdigit() {
                        i += 1;
                    }
                    let v = i64::from_str_radix(&text[hs..i], 16).map_err(|e| err(line, format!("bad number: {e}")))?;
                    out.push((Tok::Int(if c == b'-' { -v } else { v }), line));
                    continue;
                }
                let mut float = false;
                while i < b.len()
                    && (b[i].is_ascii_digit()
                        || b[i] == b'.'
                        || b[i] == b'e'
                        || b[i] == b'E'
                        || ((b[i] == b'-' || b[i] == b'+') && matches!(b[i - 1], b'e' | b'E')))
                {
                    if !b[i].is_ascii_digit() {
                        float = true;
                    }
                    i += 1;
                }
                let s = &text[s..i];
                if float {
                    out.push((Tok::Float(s.parse().map_err(|e| err(line, format!("bad number {s}: {e}")))?), line));
                } else {
                    out.push((Tok::Int(s.parse().map_err(|e| err(line, format!("bad number {s}: {e}")))?), line));
                }
            } else if c.is_ascii_alphabetic() || c == b'_' || (c == b'-' && b.get(i + 1).is_some_and(|d| d.is_ascii_alphabetic())) {
                let s = i;
                i += 1;
                // WebKit's CSS descriptor interfaces use CSS property names (`margin-top`) as attribute names.
                while i < b.len() && (b[i].is_ascii_alphanumeric() || b[i] == b'_' || (b[i] == b'-' && b.get(i + 1).is_some_and(|d| d.is_ascii_alphabetic()))) {
                    i += 1;
                }
                out.push((Tok::Ident(text[s..i].to_string()), line));
            } else if c == b'.' && b.get(i + 1) == Some(&b'.') && b.get(i + 2) == Some(&b'.') {
                out.push((Tok::Ellipsis, line));
                i += 3;
            } else {
                out.push((Tok::Punct(c as char), line));
                i += 1;
            }
        }
        Ok(out)
    }
}

/// Parses one preprocessed IDL file.
pub fn parse(text: &str, file: &str, features: &Features) -> Result<Vec<Definition>, ParseError> {
    let text = preprocess(text, features);
    let toks = Lexer::lex(&text, file)?;
    let mut p = Parser { toks, pos: 0, file: file.to_string() };
    let mut defs = Vec::new();
    while !p.at_end() {
        defs.push(p.definition()?);
    }
    Ok(defs)
}

struct Parser {
    toks: Vec<(Tok, usize)>,
    pos: usize,
    file: String,
}

/// Multi-word primitive type names, longest first.
const MULTI_WORD_TYPES: &[&[&str]] =
    &[&["unsigned", "long", "long"], &["unrestricted", "double"], &["unrestricted", "float"], &["unsigned", "long"], &["unsigned", "short"], &["long", "long"]];

impl Parser {
    fn at_end(&self) -> bool {
        self.pos >= self.toks.len()
    }
    fn peek(&self) -> Option<&Tok> {
        self.toks.get(self.pos).map(|t| &t.0)
    }
    fn peek_at(&self, n: usize) -> Option<&Tok> {
        self.toks.get(self.pos + n).map(|t| &t.0)
    }
    fn line(&self) -> usize {
        self.toks.get(self.pos).or(self.toks.last()).map(|t| t.1).unwrap_or(0)
    }
    fn err<T>(&self, message: impl Into<String>) -> Result<T, ParseError> {
        Err(ParseError { file: self.file.clone(), line: self.line(), message: format!("{} (at {:?})", message.into(), self.peek()) })
    }
    fn next(&mut self) -> Option<Tok> {
        let t = self.toks.get(self.pos).map(|t| t.0.clone());
        self.pos += 1;
        t
    }
    fn is_punct(&self, c: char) -> bool {
        self.peek() == Some(&Tok::Punct(c))
    }
    fn is_word(&self, w: &str) -> bool {
        matches!(self.peek(), Some(Tok::Ident(s)) if s == w)
    }
    fn eat_punct(&mut self, c: char) -> bool {
        if self.is_punct(c) {
            self.pos += 1;
            true
        } else {
            false
        }
    }
    fn eat_word(&mut self, w: &str) -> bool {
        if self.is_word(w) {
            self.pos += 1;
            true
        } else {
            false
        }
    }
    fn expect_punct(&mut self, c: char) -> Result<(), ParseError> {
        if self.eat_punct(c) {
            Ok(())
        } else {
            self.err(format!("expected '{c}'"))
        }
    }
    fn ident(&mut self) -> Result<String, ParseError> {
        match self.next() {
            // WebIDL escapes identifiers that clash with keywords with a leading underscore (`static AbortSignal _any(...)`),
            // which is not part of the name.
            Some(Tok::Ident(s)) => Ok(s.strip_prefix('_').map(str::to_string).unwrap_or(s)),
            _ => {
                self.pos -= 1;
                self.err("expected an identifier")
            }
        }
    }

    fn ext_attrs(&mut self) -> Result<ExtAttrs, ParseError> {
        let mut out = ExtAttrs::default();
        while self.eat_punct('[') {
            loop {
                if self.eat_punct(']') {
                    break;
                }
                let name = self.ident()?;
                let mut value = None;
                if self.eat_punct('=') {
                    value = Some(self.ext_value()?);
                } else if self.is_punct('(') {
                    // [Name(args)]: keep the argument text.
                    value = Some(self.ext_value()?);
                }
                out.0.push((name, value));
                if self.eat_punct(',') {
                    continue;
                }
                self.expect_punct(']')?;
                break;
            }
        }
        Ok(out)
    }

    /// The raw text of an extended attribute value, up to `,` or `]` outside parentheses.
    fn ext_value(&mut self) -> Result<String, ParseError> {
        let mut depth = 0;
        let mut s = String::new();
        loop {
            match self.peek() {
                None => return self.err("unterminated extended attribute"),
                Some(Tok::Punct(',')) | Some(Tok::Punct(']')) if depth == 0 => break,
                Some(Tok::Punct('(')) => depth += 1,
                Some(Tok::Punct(')')) => depth -= 1,
                _ => {}
            }
            let t = self.next().unwrap();
            let piece = match t {
                Tok::Ident(x) => x,
                Tok::Int(i) => i.to_string(),
                Tok::Float(f) => f.to_string(),
                Tok::Str(x) => format!("\"{x}\""),
                Tok::Punct(c) => c.to_string(),
                Tok::Ellipsis => "...".into(),
            };
            let needs_space = !s.is_empty()
                && s.chars().last().is_some_and(|c| c.is_alphanumeric() || c == '_' || c == '"')
                && piece.chars().next().is_some_and(|c| c.is_alphanumeric() || c == '_' || c == '"');
            if needs_space {
                s.push(' ');
            }
            s.push_str(&piece);
        }
        Ok(s)
    }

    fn definition(&mut self) -> Result<Definition, ParseError> {
        let ext = self.ext_attrs()?;
        if self.eat_word("callback") {
            if self.eat_word("interface") {
                let name = self.ident()?;
                self.expect_punct('{')?;
                let members = self.members()?;
                self.expect_punct(';')?;
                return Ok(Definition { name, kind: DefKind::CallbackInterface { members }, ext });
            }
            let name = self.ident()?;
            self.expect_punct('=')?;
            let ret = self.ty()?;
            self.expect_punct('(')?;
            let args = self.arguments()?;
            self.expect_punct(';')?;
            return Ok(Definition { name, kind: DefKind::Callback { ret, args }, ext });
        }
        let partial = self.eat_word("partial");
        if self.eat_word("interface") {
            let mixin = self.eat_word("mixin");
            let name = self.ident()?;
            let parent = if self.eat_punct(':') { Some(self.ident()?) } else { None };
            self.expect_punct('{')?;
            let members = self.members()?;
            self.expect_punct(';')?;
            return Ok(Definition { name, kind: DefKind::Interface { parent, members, partial, mixin }, ext });
        }
        if self.eat_word("namespace") {
            let name = self.ident()?;
            self.expect_punct('{')?;
            let members = self.members()?;
            self.expect_punct(';')?;
            return Ok(Definition { name, kind: DefKind::Namespace { members, partial }, ext });
        }
        if self.eat_word("dictionary") {
            let name = self.ident()?;
            let parent = if self.eat_punct(':') { Some(self.ident()?) } else { None };
            self.expect_punct('{')?;
            let mut members = Vec::new();
            while !self.eat_punct('}') {
                let mext = self.ext_attrs()?;
                let required = self.eat_word("required");
                let ty = self.ty()?;
                let name = self.ident()?;
                let default = if self.eat_punct('=') { Some(self.value()?) } else { None };
                self.expect_punct(';')?;
                members.push(DictMember { name, ty, required, default, ext: mext });
            }
            self.expect_punct(';')?;
            return Ok(Definition { name, kind: DefKind::Dictionary { parent, members, partial }, ext });
        }
        if partial {
            return self.err("expected interface, namespace or dictionary after 'partial'");
        }
        if self.eat_word("enum") {
            let name = self.ident()?;
            self.expect_punct('{')?;
            let mut values = Vec::new();
            while !self.eat_punct('}') {
                match self.next() {
                    Some(Tok::Str(s)) => values.push(s),
                    _ => {
                        self.pos -= 1;
                        return self.err("expected a string in enum");
                    }
                }
                self.eat_punct(',');
            }
            self.expect_punct(';')?;
            return Ok(Definition { name, kind: DefKind::Enum { values }, ext });
        }
        if self.eat_word("typedef") {
            let ty = self.ty()?;
            let name = self.ident()?;
            self.expect_punct(';')?;
            return Ok(Definition { name, kind: DefKind::Typedef { ty }, ext });
        }
        // `A includes B;`
        let name = self.ident()?;
        if self.eat_word("includes") {
            let mixin = self.ident()?;
            self.expect_punct(';')?;
            return Ok(Definition { name, kind: DefKind::Includes { mixin }, ext });
        }
        self.err(format!("unexpected definition starting with '{name}'"))
    }

    fn members(&mut self) -> Result<Vec<Member>, ParseError> {
        let mut out = Vec::new();
        while !self.eat_punct('}') {
            if self.at_end() {
                return self.err("unterminated member list");
            }
            out.push(self.member()?);
        }
        Ok(out)
    }

    fn member(&mut self) -> Result<Member, ParseError> {
        let ext = self.ext_attrs()?;
        if self.eat_word("const") {
            let ty = self.ty()?;
            let name = self.ident()?;
            self.expect_punct('=')?;
            let value = self.value()?;
            self.expect_punct(';')?;
            return Ok(Member { kind: MemberKind::Const { ty, name, value }, ext });
        }
        if self.is_word("constructor") && self.peek_at(1) == Some(&Tok::Punct('(')) {
            self.pos += 2;
            let args = self.arguments()?;
            self.expect_punct(';')?;
            return Ok(Member { kind: MemberKind::Constructor { args }, ext });
        }
        let mut readonly = false;
        if self.is_word("async") && matches!(self.peek_at(1), Some(Tok::Ident(s)) if s == "iterable") {
            self.pos += 1;
        }
        if self.is_word("readonly") && matches!(self.peek_at(1), Some(Tok::Ident(s)) if s == "maplike" || s == "setlike") {
            self.pos += 1;
            readonly = true;
        }
        for kw in ["iterable", "maplike", "setlike"] {
            if self.is_word(kw) && self.peek_at(1) == Some(&Tok::Punct('<')) {
                self.pos += 2;
                let mut types = vec![self.ty()?];
                while self.eat_punct(',') {
                    types.push(self.ty()?);
                }
                self.expect_punct('>')?;
                if self.is_punct('(') {
                    self.pos += 1;
                    self.arguments()?;
                }
                self.expect_punct(';')?;
                return Ok(Member { kind: MemberKind::Declaration { keyword: kw.to_string(), types, readonly }, ext });
            }
        }
        let is_static = self.eat_word("static");
        let mut stringifier = false;
        if self.is_word("stringifier") {
            self.pos += 1;
            stringifier = true;
            if self.eat_punct(';') {
                return Ok(Member { kind: MemberKind::Stringifier, ext });
            }
        }
        let inherit = self.eat_word("inherit");
        let readonly = self.eat_word("readonly");
        if self.eat_word("attribute") {
            let ty = self.ty()?;
            let name = self.ident()?;
            self.expect_punct(';')?;
            return Ok(Member { kind: MemberKind::Attribute { ty, name, readonly, is_static, stringifier, inherit }, ext });
        }
        let mut specials = Vec::new();
        loop {
            // A special keyword can only start a member (an operation named `getter` would have a return type first).
            let sp = match self.peek() {
                Some(Tok::Ident(s)) if s == "getter" => Special::Getter,
                Some(Tok::Ident(s)) if s == "setter" => Special::Setter,
                Some(Tok::Ident(s)) if s == "deleter" => Special::Deleter,
                Some(Tok::Ident(s)) if s == "legacycaller" => Special::LegacyCaller,
                _ => break,
            };
            specials.push(sp);
            self.pos += 1;
        }
        let ret = self.ty()?;
        let name = if self.is_punct('(') { String::new() } else { self.ident()? };
        self.expect_punct('(')?;
        let args = self.arguments()?;
        self.expect_punct(';')?;
        Ok(Member { kind: MemberKind::Operation { ret, name, args, is_static, specials, stringifier }, ext })
    }

    /// Arguments after the opening parenthesis, through the closing one.
    fn arguments(&mut self) -> Result<Vec<Argument>, ParseError> {
        let mut out = Vec::new();
        if self.eat_punct(')') {
            return Ok(out);
        }
        loop {
            let ext = self.ext_attrs()?;
            let optional = self.eat_word("optional");
            let ty = self.ty()?;
            let variadic = self.peek() == Some(&Tok::Ellipsis);
            if variadic {
                self.pos += 1;
            }
            let name = self.ident()?;
            let default = if self.eat_punct('=') { Some(self.value()?) } else { None };
            out.push(Argument { name, ty, optional, variadic, default, ext });
            if self.eat_punct(',') {
                continue;
            }
            self.expect_punct(')')?;
            break;
        }
        Ok(out)
    }

    fn ty(&mut self) -> Result<Type, ParseError> {
        let ext = self.ext_attrs()?;
        let mut t = if self.eat_punct('(') {
            let mut args = vec![self.ty()?];
            while self.eat_word("or") {
                args.push(self.ty()?);
            }
            self.expect_punct(')')?;
            Type { name: String::new(), args, union: true, nullable: false, ext: ExtAttrs::default() }
        } else {
            let mut name = None;
            for words in MULTI_WORD_TYPES {
                if words.iter().enumerate().all(|(i, w)| matches!(self.peek_at(i), Some(Tok::Ident(s)) if s == w)) {
                    self.pos += words.len();
                    name = Some(words.join(" "));
                    break;
                }
            }
            let name = match name {
                Some(n) => n,
                None => self.ident()?,
            };
            let mut args = Vec::new();
            if self.eat_punct('<') {
                args.push(self.ty()?);
                while self.eat_punct(',') {
                    args.push(self.ty()?);
                }
                self.expect_punct('>')?;
            }
            Type { name, args, union: false, nullable: false, ext: ExtAttrs::default() }
        };
        t.ext = ext;
        if self.eat_punct('?') {
            t.nullable = true;
        }
        Ok(t)
    }

    fn value(&mut self) -> Result<Value, ParseError> {
        match self.next() {
            Some(Tok::Int(i)) => Ok(Value::Int(i)),
            Some(Tok::Float(f)) => Ok(Value::Float(f)),
            Some(Tok::Str(s)) => Ok(Value::Str(s)),
            Some(Tok::Punct('{')) => {
                self.expect_punct('}')?;
                Ok(Value::EmptyDict)
            }
            Some(Tok::Punct('[')) => {
                self.expect_punct(']')?;
                Ok(Value::EmptySeq)
            }
            Some(Tok::Ident(s)) => Ok(match s.as_str() {
                "true" => Value::Bool(true),
                "false" => Value::Bool(false),
                "null" => Value::Null,
                _ => Value::Ident(s),
            }),
            _ => {
                self.pos -= 1;
                self.err("expected a value")
            }
        }
    }
}
