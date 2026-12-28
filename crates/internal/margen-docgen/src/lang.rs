//! The five supported languages and the signature of every member in each.
//!
//! - **C** signatures are margen-bindgen's own prototypes (`emit_c::prototype`), the text of the generated headers.
//! - **Rust** follows margen-bindgen's Rust emitter type for type; a test compares every signature with the generated
//!   wrappers.
//! - **C++**, **Python** and **Bun** follow docs/BINDINGS.md ("Supported languages" and "The public API"): snake_case
//!   names in C++ and Python, the web's names in JavaScript, idiomatic types in each.

use crate::api::{Api, IfaceKind, Interface, Member, MemberKind};
use margen_bindgen::emit_c;
use margen_bindgen::emit_rust;
use margen_bindgen::groups;
use margen_bindgen::idl::Value;
use margen_bindgen::naming;
use margen_bindgen::plan::{FnKind, Function, Param};
use margen_bindgen::types::{Ty, Union};

#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub enum Lang {
    Rust,
    C,
    Cpp,
    Python,
    Bun,
}

impl Lang {
    pub const ALL: [Lang; 5] = [Lang::Rust, Lang::C, Lang::Cpp, Lang::Python, Lang::Bun];

    /// The order the site shows them in.
    pub const SHOWN: [Lang; 5] = [Lang::Python, Lang::Bun, Lang::Rust, Lang::Cpp, Lang::C];

    /// The path segment of the language's pages (`/python/reference/Element.html`).
    pub fn slug(self) -> &'static str {
        match self {
            Lang::Rust => "rust",
            Lang::C => "c",
            Lang::Cpp => "cpp",
            Lang::Python => "python",
            Lang::Bun => "bun",
        }
    }
    pub fn title(self) -> &'static str {
        match self {
            Lang::Rust => "Rust",
            Lang::C => "C",
            Lang::Cpp => "C++",
            Lang::Python => "Python",
            Lang::Bun => "Bun",
        }
    }
    /// The info string of the language's code blocks.
    pub fn code(self) -> &'static str {
        match self {
            Lang::Rust => "rust",
            Lang::C => "c",
            Lang::Cpp => "cpp",
            Lang::Python => "python",
            Lang::Bun => "ts",
        }
    }
    pub fn from_slug(s: &str) -> Option<Lang> {
        Lang::ALL.into_iter().find(|l| l.slug() == s)
    }
    /// The language of a code block's info string, if it names one.
    pub fn from_code_tag(tag: &str) -> Option<Lang> {
        match tag {
            "rust" | "rs" => Some(Lang::Rust),
            "c" => Some(Lang::C),
            "cpp" | "c++" | "cxx" => Some(Lang::Cpp),
            "python" | "py" => Some(Lang::Python),
            "ts" | "typescript" | "js" | "javascript" | "bun" => Some(Lang::Bun),
            _ => None,
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Names

const PYTHON_KEYWORDS: &[&str] = &[
    "False", "None", "True", "and", "as", "assert", "async", "await", "break", "class", "continue", "def", "del", "elif", "else", "except", "finally", "for",
    "from", "global", "if", "import", "in", "is", "lambda", "nonlocal", "not", "or", "pass", "raise", "return", "try", "while", "with", "yield",
];

const CPP_KEYWORDS: &[&str] = &[
    "alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch", "char", "class", "concept", "const", "consteval", "constexpr", "continue",
    "default", "delete", "do", "double", "else", "enum", "explicit", "export", "extern", "false", "float", "for", "friend", "goto", "if", "inline", "int",
    "long", "mutable", "namespace", "new", "noexcept", "not", "nullptr", "operator", "or", "private", "protected", "public", "register", "requires", "return",
    "short", "signed", "sizeof", "static", "struct", "switch", "template", "this", "throw", "true", "try", "typedef", "typeid", "typename", "union",
    "unsigned", "using", "virtual", "void", "volatile", "while", "xor",
];

const JS_RESERVED: &[&str] = &[
    "break", "case", "catch", "class", "const", "continue", "debugger", "default", "delete", "do", "else", "enum", "export", "extends", "false", "finally",
    "for", "function", "if", "import", "in", "instanceof", "new", "null", "return", "super", "switch", "this", "throw", "true", "try", "typeof", "var",
    "void", "while", "with", "yield", "let", "static", "implements", "interface", "package", "private", "protected", "public", "await",
];

/// A web name in Python: snake case, with a trailing underscore for keywords.
pub fn py_ident(name: &str) -> String {
    let s = naming::snake(name);
    if PYTHON_KEYWORDS.contains(&s.as_str()) {
        format!("{s}_")
    } else {
        s
    }
}

/// A web name in C++: snake case, with a trailing underscore for keywords.
pub fn cpp_ident(name: &str) -> String {
    let s = naming::snake(name);
    if CPP_KEYWORDS.contains(&s.as_str()) {
        format!("{s}_")
    } else {
        s
    }
}

/// A parameter name in TypeScript: the web's, with a trailing underscore for reserved words.
pub fn js_param(name: &str) -> String {
    if JS_RESERVED.contains(&name) {
        format!("{name}_")
    } else {
        name.to_string()
    }
}

/// The type name of an interface, dictionary or enumeration in a language.
pub fn type_name(lang: Lang, name: &str) -> String {
    match lang {
        Lang::Rust => naming::rust_type(name),
        Lang::C => format!("margen_{}", naming::snake(name)),
        Lang::Cpp | Lang::Python | Lang::Bun => name.to_string(),
    }
}

/// How a member is called in a language, for headings, tables and search: `get_attribute`, `getAttribute`,
/// `margen_element_get_attribute`, `new MutationObserver`.
pub fn member_name(lang: Lang, iface: &Interface, m: &Member) -> String {
    let first = m.functions.first();
    match (lang, m.kind) {
        (_, MemberKind::Constant) => match lang {
            Lang::C => m.constant.as_ref().map(|c| c.c_name.clone()).unwrap_or_else(|| format!("MARGEN_{}_{}", naming::upper_snake(&iface.name), m.name)),
            Lang::Python | Lang::Bun | Lang::Rust | Lang::Cpp => m.name.clone(),
        },
        (Lang::C, _) => first.map(|f| f.c_name.clone()).unwrap_or_else(|| default_c_name(iface, m)),
        (Lang::Rust, MemberKind::Constructor) => "new".to_string(),
        (Lang::Rust, _) => first.map(emit_rust::method_name).unwrap_or_else(|| naming::rust_ident(&m.name)),
        (Lang::Cpp, MemberKind::Constructor) => type_name(Lang::Cpp, &iface.name),
        (Lang::Cpp, _) => cpp_ident(&m.name),
        (Lang::Python, MemberKind::Constructor) => iface.name.clone(),
        (Lang::Python, _) if m.name == "toString" => "__str__".to_string(),
        (Lang::Python, _) => py_ident(&m.name),
        (Lang::Bun, MemberKind::Constructor) => format!("new {}", iface.name),
        (Lang::Bun, _) => m.name.clone(),
    }
}

/// The C name a member would have, for members the generator skipped (so the page can say what is missing).
fn default_c_name(iface: &Interface, m: &Member) -> String {
    let p = format!("margen_{}", naming::snake(&iface.name));
    match m.kind {
        MemberKind::Constructor => format!("{p}_new"),
        _ => format!("{p}_{}", naming::snake(&m.name)),
    }
}

/// How a member reads on its own in a language, qualified by its type: `Element::get_attribute`,
/// `element.getAttribute`, `Element.get_attribute`, `margen::Element::get_attribute`.
pub fn qualified_name(lang: Lang, iface: &Interface, m: &Member) -> String {
    let n = member_name(lang, iface, m);
    let ctor = m.kind == MemberKind::Constructor;
    match lang {
        Lang::C => n,
        Lang::Rust => format!("{}::{n}", type_name(lang, &iface.name)),
        Lang::Cpp if ctor => format!("margen::{n}"),
        Lang::Cpp => format!("margen::{}::{n}", type_name(lang, &iface.name)),
        Lang::Python | Lang::Bun if ctor => n,
        Lang::Python | Lang::Bun => format!("{}.{n}", iface.name),
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Rust: margen-bindgen's Rust emitter, type for type (see tests/signatures.rs, which compares the two).

fn rty(name: &str) -> String {
    naming::rust_type(name)
}

pub fn rust_union(u: &Union) -> String {
    naming::rust_type(&u.name.split('_').map(naming::wk_ucfirst).collect::<String>())
}

fn rust_scalar(t: &Ty) -> String {
    match t {
        Ty::Bool => "bool".into(),
        Ty::Int(k) => k.rust().into(),
        Ty::Float { double: true, .. } => "f64".into(),
        Ty::Float { double: false, .. } => "f32".into(),
        Ty::Enum(e) => rty(e),
        _ => format!("/* {t} */"),
    }
}

fn rust_cb_arg(t: &Ty) -> String {
    match t {
        Ty::Nullable(x) if x.is_plain() => format!("Option<{}>", rust_scalar(x)),
        Ty::Nullable(x) => match &**x {
            Ty::Interface(n) => format!("Option<&{}>", rty(n)),
            Ty::Str { .. } => "Option<&str>".into(),
            other => rust_cb_arg(other),
        },
        x if x.is_plain() => rust_scalar(x),
        Ty::Str { .. } => "&str".into(),
        Ty::Interface(n) | Ty::Dictionary(n) => format!("&{}", rty(n)),
        Ty::Sequence(e) => match e.inner() {
            Ty::Interface(n) => format!("&[{}]", rty(n)),
            Ty::Str { .. } => "&[String]".into(),
            x => format!("&[{}]", rust_scalar(x)),
        },
        other => format!("/* {other} */"),
    }
}

fn rust_callback_trait(api: &Api, c: &str) -> String {
    let (args, ret) = api.callback_signature(c).unwrap_or((Vec::new(), Ty::Undefined));
    let args: Vec<String> = args.iter().map(|(_, t)| rust_cb_arg(t)).collect();
    let ret = match ret {
        Ty::Undefined => String::new(),
        // A dictionary result is returned by value.
        Ty::Dictionary(d) => format!(" -> {}", rty(&d)),
        t => format!(" -> {}", rust_scalar(&t)),
    };
    format!("Fn({}){ret}", args.join(", "))
}

fn rust_elem_in(e: &Ty) -> String {
    match e {
        Ty::Nullable(x) if matches!(**x, Ty::Interface(_)) => {
            let Ty::Interface(n) = &**x else { unreachable!() };
            format!("Option<&{}>", rty(n))
        }
        Ty::Interface(n) => format!("&{}", rty(n)),
        Ty::Str { .. } => "&str".into(),
        Ty::Dictionary(d) => rty(d),
        Ty::Union(u) => rust_union(u),
        p if p.is_plain() => rust_scalar(p),
        other => format!("/* {other} */"),
    }
}

pub fn rust_in(api: &Api, t: &Ty, omittable: bool) -> String {
    match t {
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => format!("Option<{}>", rust_scalar(p)),
            Ty::Str { .. } => "Option<&str>".into(),
            Ty::Interface(n) | Ty::CallbackInterface(n) => format!("Option<&{}>", rty(n)),
            Ty::Dictionary(d) => format!("Option<&{}>", rty(d)),
            Ty::Union(u) => format!("Option<&{}>", rust_union(u)),
            Ty::Callback(c) => format!("Option<Box<dyn {}>>", rust_callback_trait(api, c)),
            Ty::Sequence(e) => format!("Option<&[{}]>", rust_elem_in(e)),
            other => rust_in(api, other, omittable),
        },
        p if p.is_plain() && omittable => format!("Option<{}>", rust_scalar(p)),
        p if p.is_plain() => rust_scalar(p),
        Ty::Str { .. } if omittable => "Option<&str>".into(),
        Ty::Str { .. } => "&str".into(),
        Ty::Interface(n) | Ty::CallbackInterface(n) if omittable => format!("Option<&{}>", rty(n)),
        Ty::Interface(n) | Ty::CallbackInterface(n) => format!("&{}", rty(n)),
        Ty::Dictionary(d) if omittable => format!("Option<&{}>", rty(d)),
        Ty::Dictionary(d) => format!("&{}", rty(d)),
        Ty::Union(u) if omittable => format!("Option<&{}>", rust_union(u)),
        Ty::Union(u) => format!("&{}", rust_union(u)),
        Ty::Callback(c) => format!("impl {} + Send + 'static", rust_callback_trait(api, c)),
        Ty::Sequence(e) => format!("&[{}]", rust_elem_in(e)),
        Ty::Undefined => "()".into(),
        other => format!("/* {other} */"),
    }
}

fn rust_elem_out(e: &Ty) -> String {
    match e {
        Ty::Nullable(x) if matches!(**x, Ty::Interface(_)) => {
            let Ty::Interface(n) = &**x else { unreachable!() };
            format!("Option<{}>", rty(n))
        }
        Ty::Interface(n) => rty(n),
        Ty::Str { .. } => "String".into(),
        Ty::Dictionary(d) => rty(d),
        p if p.is_plain() => rust_scalar(p),
        other => format!("/* {other} */"),
    }
}

pub fn rust_out(t: &Ty) -> String {
    match t {
        Ty::Undefined => "()".into(),
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => format!("Option<{}>", rust_scalar(p)),
            Ty::Str { .. } => "Option<String>".into(),
            Ty::Interface(n) => format!("Option<{}>", rty(n)),
            Ty::Sequence(e) => format!("Option<Vec<{}>>", rust_elem_out(e)),
            Ty::Union(u) => format!("Option<{}>", rust_union(u)),
            other => rust_out(other),
        },
        p if p.is_plain() => rust_scalar(p),
        Ty::Str { .. } => "String".into(),
        Ty::Interface(n) => rty(n),
        Ty::Sequence(e) => format!("Vec<{}>", rust_elem_out(e)),
        Ty::Dictionary(d) => rty(d),
        Ty::Union(u) => rust_union(u),
        other => format!("/* {other} */"),
    }
}

/// Is `f` a method of an extension trait in Rust (a member another group adds to the interface)?
pub fn rust_trait(api: &Api, f: &Function) -> Option<String> {
    let home = api.model().group_of_name(&f.iface)?;
    if api.interfaces.get(&f.iface).is_some_and(|i| i.margen_only) || home == f.group {
        return None;
    }
    Some(emit_rust::extension_trait(&f.iface, f.group))
}

/// The Rust signature of one function, as the generated wrapper declares it.
pub fn rust_signature(api: &Api, f: &Function) -> String {
    let mut params: Vec<String> = Vec::new();
    let has_self = !f.is_static && f.kind != FnKind::Constructor;
    if has_self {
        params.push("&self".into());
    }
    if f.explicit_document {
        params.push("document: &Document".into());
    }
    for p in &f.params {
        params.push(format!("{}: {}", naming::rust_ident(&naming::snake(&p.idl_name)), rust_in(api, &p.ty, p.omittable())));
    }
    let ret = rust_out(&f.ret);
    let ret = if f.status { format!("Result<{ret}, DomException>") } else { ret };
    let name = if api.interfaces.get(&f.iface).is_some_and(|i| i.margen_only) {
        match f.kind {
            FnKind::Constructor => "new".to_string(),
            FnKind::Setter => format!("set_{}", naming::rust_ident(&f.idl_name)),
            _ => naming::rust_ident(&f.idl_name),
        }
    } else {
        emit_rust::method_name(f)
    };
    let vis = if rust_trait(api, f).is_some() { "" } else { "pub " };
    format!("{vis}fn {name}({}) -> {ret}", params.join(", "))
}

// ---------------------------------------------------------------------------------------------------------------------
// C++: a header-only C++20 layer over the C API (docs/BINDINGS.md, "Supported languages").

/// Types keep the web's names in C++ (`CSSStyleSheet`), where Rust writes `CssStyleSheet`.
fn cpp_ty(name: &str) -> String {
    type_name(Lang::Cpp, name)
}

fn cpp_scalar(t: &Ty) -> String {
    match t {
        Ty::Bool => "bool".into(),
        Ty::Int(k) => format!("std::{}", k.c()),
        Ty::Float { double: true, .. } => "double".into(),
        Ty::Float { double: false, .. } => "float".into(),
        Ty::Enum(e) => cpp_ty(e),
        other => format!("/* {other} */"),
    }
}

fn cpp_union(api: &Api, u: &Union, input: bool) -> String {
    // Objects passed in a union are borrowed: a pointer, as for a nullable object argument.
    let ms: Vec<String> = u
        .members
        .iter()
        .map(|m| match m {
            Ty::Interface(n) | Ty::CallbackInterface(n) if input => format!("const {}*", cpp_ty(n)),
            m if input => cpp_value_in(api, m),
            m => cpp_out(api, m),
        })
        .collect();
    format!("std::variant<{}>", ms.join(", "))
}

/// A C++ value type for a union member or sequence element passed in.
fn cpp_value_in(api: &Api, t: &Ty) -> String {
    match t {
        Ty::Str { .. } => "std::string_view".into(),
        Ty::Interface(n) | Ty::CallbackInterface(n) => cpp_ty(n),
        Ty::Dictionary(d) => cpp_ty(d),
        Ty::Nullable(x) => format!("std::optional<{}>", cpp_value_in(api, x)),
        Ty::Sequence(e) => format!("std::vector<{}>", cpp_value_in(api, e)),
        Ty::Union(u) => cpp_union(api, u, true),
        p if p.is_plain() => cpp_scalar(p),
        other => format!("/* {other} */"),
    }
}

fn cpp_callback(api: &Api, c: &str) -> String {
    let (args, ret) = api.callback_signature(c).unwrap_or((Vec::new(), Ty::Undefined));
    let args: Vec<String> = args
        .iter()
        .map(|(_, t)| match t {
            Ty::Str { .. } => "std::string_view".into(),
            Ty::Interface(n) | Ty::Dictionary(n) => format!("const {}&", cpp_ty(n)),
            Ty::Sequence(e) => format!("std::span<const {}>", cpp_value_in(api, e)),
            other => cpp_value_in(api, other),
        })
        .collect();
    let ret = match ret {
        Ty::Undefined => "void".to_string(),
        Ty::Dictionary(d) => cpp_ty(&d),
        t => cpp_scalar(&t),
    };
    format!("std::function<{ret}({})>", args.join(", "))
}

pub fn cpp_in(api: &Api, p: &Param) -> String {
    let omittable = p.omittable();
    let t = &p.ty;
    let base = match t {
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => format!("std::optional<{}>", cpp_scalar(p)),
            Ty::Str { .. } => "std::optional<std::string_view>".into(),
            Ty::Interface(n) | Ty::CallbackInterface(n) => format!("const {}*", cpp_ty(n)),
            Ty::Dictionary(d) => format!("const {}*", cpp_ty(d)),
            Ty::Union(u) => format!("std::optional<{}>", cpp_union(api, u, true)),
            Ty::Callback(c) => cpp_callback(api, c),
            Ty::Sequence(e) => format!("std::optional<std::span<const {}>>", cpp_value_in(api, e)),
            other => cpp_value_in(api, other),
        },
        x if x.is_plain() && omittable => format!("std::optional<{}>", cpp_scalar(x)),
        x if x.is_plain() => cpp_scalar(x),
        Ty::Str { .. } if omittable => "std::optional<std::string_view>".into(),
        Ty::Str { .. } => "std::string_view".into(),
        Ty::Interface(n) | Ty::CallbackInterface(n) if omittable => format!("const {}*", cpp_ty(n)),
        Ty::Interface(n) | Ty::CallbackInterface(n) => format!("const {}&", cpp_ty(n)),
        Ty::Dictionary(d) => format!("const {}&", cpp_ty(d)),
        Ty::Union(u) if omittable => format!("std::optional<{}>", cpp_union(api, u, true)),
        Ty::Union(u) => format!("const {}&", cpp_union(api, u, true)),
        Ty::Callback(c) => cpp_callback(api, c),
        Ty::Sequence(e) if p.variadic => format!("std::initializer_list<{}>", cpp_value_in(api, e)),
        Ty::Sequence(e) => format!("std::span<const {}>", cpp_value_in(api, e)),
        other => format!("/* {other} */"),
    };
    base
}

fn cpp_default(api: &Api, p: &Param) -> Option<String> {
    if p.variadic {
        return Some("{}".into());
    }
    if !p.optional {
        return None;
    }
    if p.omittable() {
        return Some(match p.ty.inner() {
            Ty::Interface(_) | Ty::CallbackInterface(_) => "nullptr".into(),
            Ty::Dictionary(_) if !p.ty.is_nullable() => "{}".into(),
            Ty::Dictionary(_) => "nullptr".into(),
            Ty::Sequence(_) if p.variadic => "{}".into(),
            Ty::Callback(_) => "nullptr".into(),
            _ => "std::nullopt".into(),
        });
    }
    let _ = api;
    p.default.as_ref().map(|v| match (&p.ty, v) {
        (Ty::Enum(e), Value::Str(s)) => format!("{}::{}", cpp_ty(e), naming::enum_value_rust(s)),
        (_, Value::Str(s)) => format!("\"{s}\""),
        (Ty::Float { .. }, Value::Int(i)) => format!("{i}.0"),
        (Ty::Float { .. }, Value::Ident(i)) if i == "NaN" => "NAN".into(),
        (_, v) => v.to_string(),
    })
}

fn cpp_out(api: &Api, t: &Ty) -> String {
    match t {
        Ty::Undefined => "void".into(),
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => format!("std::optional<{}>", cpp_scalar(p)),
            other => format!("std::optional<{}>", cpp_out(api, other)),
        },
        p if p.is_plain() => cpp_scalar(p),
        Ty::Str { .. } => "std::string".into(),
        Ty::Interface(n) => cpp_ty(n),
        Ty::Sequence(e) => format!("std::vector<{}>", cpp_out(api, e)),
        Ty::Dictionary(d) => cpp_ty(d),
        Ty::Union(u) => cpp_union(api, u, false),
        other => format!("/* {other} */"),
    }
}

pub fn cpp_signature(api: &Api, iface: &Interface, f: &Function) -> String {
    let mut params: Vec<String> = Vec::new();
    if f.explicit_document {
        params.push("const Document& document".into());
    }
    for p in &f.params {
        let mut s = format!("{} {}", cpp_in(api, p), cpp_ident(&p.idl_name));
        if let Some(d) = cpp_default(api, p) {
            s.push_str(&format!(" = {d}"));
        }
        params.push(s);
    }
    let class = cpp_ty(&iface.name);
    match f.kind {
        FnKind::Constructor => format!("{}{class}({})", if params.len() == 1 { "explicit " } else { "" }, params.join(", ")),
        // Reading an attribute does not change the handle, so a getter can be called on a `const` one (an event
        // passed to a listener as `const Event&`).
        FnKind::Getter if f.is_static => format!("static {} {}()", cpp_out(api, &f.ret), cpp_ident(&f.idl_name)),
        FnKind::Getter => format!("{} {}() const", cpp_out(api, &f.ret), cpp_ident(&f.idl_name)),
        FnKind::Setter => format!("{}void set_{}({})", if f.is_static { "static " } else { "" }, cpp_ident(&f.idl_name), params.join(", ")),
        FnKind::Operation => {
            let name = if f.idl_name == "toString" { "to_string".into() } else { cpp_ident(&f.idl_name) };
            let st = if f.is_static && iface.kind != IfaceKind::Namespace { "static " } else { "" };
            format!("{st}{} {name}({})", cpp_out(api, &f.ret), params.join(", "))
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Python

fn py_scalar(t: &Ty) -> String {
    match t {
        Ty::Bool => "bool".into(),
        Ty::Int(_) => "int".into(),
        Ty::Float { .. } => "float".into(),
        Ty::Enum(e) => e.clone(),
        other => format!("Any  # {other}"),
    }
}

fn py_callable(api: &Api, args: &[(String, Ty)], ret: &Ty) -> String {
    let a: Vec<String> = args.iter().map(|(_, t)| py_in_type(api, t)).collect();
    let r = match ret {
        Ty::Undefined => "None".to_string(),
        t => py_out(api, t),
    };
    format!("Callable[[{}], {r}]", a.join(", "))
}

pub fn py_in_type(api: &Api, t: &Ty) -> String {
    match t {
        Ty::Nullable(x) => format!("{} | None", py_in_type(api, x)),
        p if p.is_plain() => py_scalar(p),
        Ty::Str { .. } => "str".into(),
        Ty::Interface(n) | Ty::Dictionary(n) => n.clone(),
        Ty::CallbackInterface(n) => match api.callback_interface_operation(n) {
            Some((_, args, ret)) => py_callable(api, &args, &ret),
            None => n.clone(),
        },
        Ty::Callback(c) => match api.callback_signature(c) {
            Some((args, ret)) => py_callable(api, &args, &ret),
            None => c.clone(),
        },
        Ty::Sequence(e) => format!("Sequence[{}]", py_in_type(api, e)),
        Ty::Union(u) => u.members.iter().map(|m| py_in_type(api, m)).collect::<Vec<_>>().join(" | "),
        Ty::Undefined => "None".into(),
        other => py_scalar(other),
    }
}

pub fn py_out(api: &Api, t: &Ty) -> String {
    match t {
        Ty::Undefined => "None".into(),
        Ty::Nullable(x) => format!("{} | None", py_out(api, x)),
        p if p.is_plain() => py_scalar(p),
        Ty::Str { .. } => "str".into(),
        Ty::Interface(n) | Ty::Dictionary(n) | Ty::CallbackInterface(n) | Ty::Callback(n) => n.clone(),
        Ty::Sequence(e) if matches!(e.inner(), Ty::Int(margen_bindgen::types::IntKind::U8)) => "bytes".into(),
        Ty::Sequence(e) => format!("list[{}]", py_out(api, e)),
        Ty::Union(u) => u.members.iter().map(|m| py_out(api, m)).collect::<Vec<_>>().join(" | "),
        other => py_scalar(other),
    }
}

/// A WebIDL default value written in Python.
pub fn py_value(v: &Value) -> String {
    match v {
        Value::Bool(true) => "True".into(),
        Value::Bool(false) => "False".into(),
        Value::Null => "None".into(),
        Value::Str(s) => format!("\"{s}\""),
        Value::EmptySeq => "()".into(),
        Value::EmptyDict => "None".into(),
        Value::Ident(i) if i == "NaN" => "float(\"nan\")".into(),
        other => other.to_string(),
    }
}

fn py_param(api: &Api, p: &Param) -> String {
    let name = py_ident(&p.idl_name);
    if p.variadic {
        let e = match &p.ty {
            Ty::Sequence(e) => &**e,
            t => t,
        };
        return format!("*{name}: {}", py_in_type(api, e));
    }
    let ty = py_in_type(api, &p.ty);
    if !p.optional {
        return format!("{name}: {ty}");
    }
    if p.omittable() {
        let ty = if p.ty.is_nullable() { ty } else { format!("{ty} | None") };
        return format!("{name}: {ty} = None");
    }
    format!("{name}: {ty} = {}", p.default.as_ref().map(py_value).unwrap_or_else(|| "None".into()))
}

/// Keyword arguments for a constructor that takes only a dictionary (`Window(html=..., width=...)`).
fn py_dict_kwargs(api: &Api, dict: &str) -> Vec<String> {
    api.dictionary_fields(dict)
        .into_iter()
        .map(|(n, t, d, required)| {
            let name = py_ident(&n);
            let ty = py_in_type(api, &t);
            if required {
                format!("{name}: {ty}")
            } else if let Some(v) = d {
                format!("{name}: {ty} = {}", py_value(&v))
            } else {
                format!("{name}: {ty} | None = None")
            }
        })
        .collect()
}

/// The Python signature, as a `.pyi` stub writes it (without the trailing `: ...`).
pub fn py_signature(api: &Api, iface: &Interface, f: &Function) -> String {
    let mut params: Vec<String> = Vec::new();
    let module_function = iface.kind == IfaceKind::Namespace && iface.margen_only;
    if !module_function && (!f.is_static || f.kind == FnKind::Constructor) {
        params.push("self".into());
    }
    if f.explicit_document {
        params.push("document: Document".into());
    }
    // An options dictionary becomes keyword arguments: the only argument of a constructor (`Window(html=...)`), or a
    // trailing optional one (`rasterize(display_list, scale=2)`, `node.get_root_node(composed=True)`).
    // The last of several like dictionaries is one of them, not the options: `DOMQuad(p1, p2, p3, p4)`.
    let kwargs = match f.params.split_last() {
        Some((p, rest)) => {
            matches!(p.ty, Ty::Dictionary(_))
                && ((f.kind == FnKind::Constructor && rest.is_empty()) || p.optional)
                && rest.iter().all(|earlier| earlier.ty != p.ty)
        }
        None => false,
    };
    if kwargs {
        let (last, rest) = f.params.split_last().expect("checked above");
        let Ty::Dictionary(d) = &last.ty else { unreachable!() };
        params.extend(rest.iter().map(|p| py_param(api, p)));
        params.push("*".into());
        params.extend(py_dict_kwargs(api, d));
    } else {
        params.extend(f.params.iter().map(|p| py_param(api, p)));
    }
    let st = if f.is_static && !module_function && f.kind != FnKind::Constructor { "@staticmethod\n" } else { "" };
    match f.kind {
        FnKind::Constructor => format!("def __init__({}) -> None", params.join(", ")),
        FnKind::Getter => format!("{st}@property\ndef {}(self) -> {}", py_ident(&f.idl_name), py_out(api, &f.ret)),
        FnKind::Setter => format!("@{0}.setter\ndef {0}(self, value: {1}) -> None", py_ident(&f.idl_name), py_in_type(api, &f.params[0].ty)),
        FnKind::Operation => {
            let name = if f.idl_name == "toString" { "__str__".into() } else { py_ident(&f.idl_name) };
            format!("{st}def {name}({}) -> {}", params.join(", "), py_out(api, &f.ret))
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Bun (TypeScript declarations, matching lib.dom.d.ts)

fn ts_scalar(t: &Ty) -> String {
    match t {
        Ty::Bool => "boolean".into(),
        Ty::Int(_) | Ty::Float { .. } => "number".into(),
        Ty::Enum(e) => e.clone(),
        other => format!("unknown /* {other} */"),
    }
}

fn ts_paren(s: String) -> String {
    if s.contains(" | ") || s.contains("=>") {
        format!("({s})")
    } else {
        s
    }
}

pub fn ts_type(api: &Api, t: &Ty) -> String {
    match t {
        Ty::Undefined => "void".into(),
        Ty::Nullable(x) => format!("{} | null", ts_type(api, x)),
        p if p.is_plain() => ts_scalar(p),
        Ty::Str { .. } => "string".into(),
        Ty::Interface(n) | Ty::Dictionary(n) | Ty::CallbackInterface(n) | Ty::Callback(n) => n.clone(),
        Ty::Sequence(e) if matches!(e.inner(), Ty::Int(margen_bindgen::types::IntKind::U8)) => "Uint8Array".into(),
        Ty::Sequence(e) => format!("{}[]", ts_paren(ts_type(api, e))),
        Ty::Union(u) => u.members.iter().map(|m| ts_type(api, m)).collect::<Vec<_>>().join(" | "),
        other => ts_scalar(other),
    }
}

fn ts_param(api: &Api, p: &Param) -> String {
    let name = js_param(&p.idl_name);
    if p.variadic {
        let e = match &p.ty {
            Ty::Sequence(e) => &**e,
            t => t,
        };
        return format!("...{name}: {}[]", ts_paren(ts_type(api, e)));
    }
    let q = if p.optional { "?" } else { "" };
    format!("{name}{q}: {}", ts_type(api, &p.ty))
}

pub fn ts_signature(api: &Api, iface: &Interface, f: &Function) -> String {
    let mut params: Vec<String> = Vec::new();
    if f.explicit_document {
        params.push("document: Document".into());
    }
    params.extend(f.params.iter().map(|p| ts_param(api, p)));
    let module_function = iface.kind == IfaceKind::Namespace;
    match f.kind {
        FnKind::Constructor => format!("constructor({})", params.join(", ")),
        FnKind::Getter | FnKind::Setter => {
            let ro = if iface.members.iter().any(|m| m.name == f.idl_name && matches!(m.kind, MemberKind::Attribute { readonly: true, .. })) { "readonly " } else { "" };
            format!("{}{ro}{}: {}", if f.is_static { "static " } else { "" }, f.idl_name, ts_type(api, if f.kind == FnKind::Getter { &f.ret } else { &f.params[0].ty }))
        }
        FnKind::Operation if module_function => format!("function {}({}): {}", f.idl_name, params.join(", "), ts_type(api, &f.ret)),
        FnKind::Operation => format!("{}{}({}): {}", if f.is_static { "static " } else { "" }, f.idl_name, params.join(", "), ts_type(api, &f.ret)),
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// All languages

/// The signatures of a member in a language, one per declaration (an attribute's getter and setter are one declaration
/// in every language but C and Rust, where they are two functions).
pub fn signatures(api: &Api, lang: Lang, iface: &Interface, m: &Member) -> Vec<String> {
    if m.kind == MemberKind::Constant {
        return constant_signature(lang, m).into_iter().collect();
    }
    let mut fs: Vec<&Function> = m.functions.iter().collect();
    match lang {
        Lang::C => fs.iter().map(|f| format!("{};", emit_c::prototype(f))).collect(),
        Lang::Rust => fs.iter().map(|f| rust_signature(api, f)).collect(),
        Lang::Cpp => fs.iter().map(|f| format!("{};", cpp_signature(api, iface, f))).collect(),
        Lang::Python => {
            // A read-write attribute is one property with a setter.
            let overload = fs.iter().filter(|f| f.kind == FnKind::Operation || f.kind == FnKind::Constructor).count() > 1;
            fs.iter()
                .map(|f| {
                    let s = py_signature(api, iface, f);
                    let s = if overload { format!("@overload\n{s}") } else { s };
                    format!("{s}: ...")
                })
                .collect()
        }
        Lang::Bun => {
            // An attribute is one property; its readonly-ness says whether it has a setter.
            fs.retain(|f| f.kind != FnKind::Setter);
            fs.iter().map(|f| format!("{};", ts_signature(api, iface, f))).collect()
        }
    }
}

fn constant_signature(lang: Lang, m: &Member) -> Option<String> {
    let c = m.constant.as_ref()?;
    let v = c.value.to_string();
    Some(match lang {
        Lang::C => format!("#define {} (({}){v})", c.c_name, if c.ty.is_plain() { margen_bindgen::abi::scalar(&c.ty) } else { "int64_t".into() }),
        // A Rust float literal needs its point: `1.0`, not `1`.
        Lang::Rust if matches!(c.ty, Ty::Float { .. }) && !v.contains(['.', 'e', 'E']) => format!("pub const {}: {} = {v}.0;", m.name, rust_scalar(&c.ty)),
        Lang::Rust => format!("pub const {}: {} = {v};", m.name, if c.ty.is_plain() { rust_scalar(&c.ty) } else { "i64".into() }),
        Lang::Cpp => format!("static constexpr {} {} = {v};", if c.ty.is_plain() { cpp_scalar(&c.ty) } else { "std::int64_t".into() }, m.name),
        Lang::Python => format!("{}: Final = {v}", m.name),
        Lang::Bun => format!("readonly {}: {v};", m.name),
    })
}

/// The group, crate and package line of an interface or member, per language: what to install and import.
pub fn import_hint(lang: Lang, iface: &Interface, f: Option<&Function>, api: &Api) -> String {
    let pkg = match f.filter(|_| !iface.margen_only) {
        Some(f) => crate::api::package_of_group(f.group),
        None => iface.package.clone(),
    };
    let short = pkg.strip_prefix("margen-").unwrap_or("");
    match lang {
        Lang::Rust => {
            let krate = pkg.replace('-', "_");
            match f.and_then(|f| rust_trait(api, f)) {
                Some(tr) => format!("use {krate}::{tr};"),
                None if iface.kind == IfaceKind::Namespace && iface.margen_only => format!("use {krate}::{};", f.map(|f| naming::rust_ident(&f.idl_name)).unwrap_or_default()),
                None => format!("use {krate}::{};", rty(&iface.name)),
            }
        }
        Lang::C => {
            let header = match f.filter(|_| !iface.margen_only) {
                Some(f) => format!("margen/{}.h", groups::info(f.group).name),
                None => format!("margen/{}.h", if short.is_empty() { "window" } else { short }),
            };
            format!("#include <{header}>")
        }
        Lang::Cpp => {
            let header = match f.filter(|_| !iface.margen_only) {
                Some(f) => format!("margen/{}.hpp", groups::info(f.group).name),
                None => format!("margen/{}.hpp", if short.is_empty() { "window" } else { short }),
            };
            format!("#include <{header}>")
        }
        Lang::Python => {
            let module = if short.is_empty() { "margen".to_string() } else { format!("margen.{short}") };
            let name = if iface.kind == IfaceKind::Namespace && iface.margen_only { f.map(|f| py_ident(&f.idl_name)).unwrap_or_default() } else { iface.name.clone() };
            format!("from {module} import {name}")
        }
        Lang::Bun => {
            let module = if short.is_empty() { "margen".to_string() } else { format!("@margen/{short}") };
            let name = if iface.kind == IfaceKind::Namespace && iface.margen_only { f.map(|f| f.idl_name.clone()).unwrap_or_default() } else { iface.name.clone() };
            format!("import {{ {name} }} from \"{module}\";")
        }
    }
}
