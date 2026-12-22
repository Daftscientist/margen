//! The C++ layer: one header, `margen/web.hpp`, with a class for every interface of the groups a crate compiles (docs/BINDINGS.md,
//! section 21). It is header-only and inline over the C functions: RAII handles, `std::string_view` in and `std::string` out,
//! `margen::DomException` for a failed call, dictionaries as structs, unions as `std::variant`, callbacks as `std::function`.
//!
//! One header holds every wired group, because C++ cannot add member functions to a class from another header: members
//! that a higher group adds to an interface (`document.body`, from `html`) are members of the class like the others.
//! Names are snake_case, as in Rust and the C++ standard library; type names are the web's (`HTMLInputElement`).

use crate::abi;
use crate::decls::Decls;
use crate::emit_c;
use crate::groups::{self, Group, UNWIRED_DIR};
use crate::idl::Value;
use crate::model::{InterfaceKind, Model};
use crate::naming;
use crate::plan::{FnKind, Function, Param, Plan};
use crate::types::{self, Ty, Union};
use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write;

/// The output names of the C++ layer (see [`groups::output_path`]).
pub const HEADER: &str = "cpp/web.hpp";
pub const RUNTIME: &str = "cpp/web_runtime.hpp";

const CPP_KEYWORDS: &[&str] = &[
    "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor", "bool", "break", "case", "catch", "char", "char8_t",
    "char16_t", "char32_t", "class", "compl", "concept", "const", "consteval", "constexpr", "constinit", "const_cast", "continue",
    "co_await", "co_return", "co_yield", "decltype", "default", "delete", "do", "double", "dynamic_cast", "else", "enum", "explicit",
    "export", "extern", "false", "float", "for", "friend", "goto", "if", "inline", "int", "long", "mutable", "namespace", "new",
    "noexcept", "not", "not_eq", "nullptr", "operator", "or", "or_eq", "private", "protected", "public", "register",
    "reinterpret_cast", "requires", "return", "short", "signed", "sizeof", "static", "static_assert", "static_cast", "struct",
    "switch", "template", "this", "thread_local", "throw", "true", "try", "typedef", "typeid", "typename", "union", "unsigned",
    "using", "virtual", "void", "volatile", "wchar_t", "while", "xor", "xor_eq",
    // Names of the handle classes' own members, and macros of the C library.
    "as_raw", "from_owned", "from_borrowed", "downcast", "c_type", "assert", "errno",
];

/// A C++ identifier for an IDL or C name: snake_case, with `_` after a keyword.
fn ident(name: &str) -> String {
    let s = naming::snake(name);
    let s = if s.starts_with(|c: char| c.is_ascii_digit()) { format!("_{s}") } else { s };
    if CPP_KEYWORDS.contains(&s.as_str()) {
        format!("{s}_")
    } else {
        s
    }
}

fn union_name(u: &Union) -> String {
    naming::rust_type(&u.name.split('_').map(naming::wk_ucfirst).collect::<String>())
}

/// What the header wraps: the declarations of every wired group, merged.
struct Scope<'a> {
    m: &'a Model,
    plan: &'a Plan,
    handles: Vec<String>,
    handle_set: BTreeSet<String>,
    callback_interfaces: Vec<String>,
    enums: Vec<String>,
    callbacks: Vec<String>,
    unions: BTreeMap<Union, (bool, bool)>,
    dicts: BTreeMap<String, (bool, bool)>,
    /// Unions whose members have the same C++ type twice: not wrapped, nor anything that takes them.
    bad_unions: BTreeSet<Union>,
    functions: Vec<usize>,
    constants: Vec<usize>,
}

/// The groups whose C functions a crate compiles (their files are written to a crate, not to the unwired directory).
pub fn wired_groups() -> Vec<Group> {
    groups::all().filter(|g| groups::output_dir(*g) != UNWIRED_DIR).collect()
}

impl<'a> Scope<'a> {
    fn new(m: &'a Model, plan: &'a Plan, decls: &'a Decls) -> Self {
        let mut s = Scope {
            m,
            plan,
            handles: Vec::new(),
            handle_set: BTreeSet::new(),
            callback_interfaces: Vec::new(),
            enums: Vec::new(),
            callbacks: Vec::new(),
            unions: BTreeMap::new(),
            dicts: BTreeMap::new(),
            bad_unions: BTreeSet::new(),
            functions: Vec::new(),
            constants: Vec::new(),
        };
        for g in wired_groups() {
            let d = &decls.groups[&g];
            s.handles.extend(d.handles.iter().cloned());
            s.callback_interfaces.extend(d.callback_interfaces.iter().cloned());
            s.enums.extend(d.enums.iter().cloned());
            s.callbacks.extend(d.callbacks.iter().cloned());
            for u in &d.unions_in {
                s.unions.entry(u.clone()).or_default().0 = true;
            }
            for u in &d.unions_out {
                s.unions.entry(u.clone()).or_default().1 = true;
            }
            for n in &d.dicts_in {
                s.dicts.entry(n.clone()).or_default().0 = true;
            }
            for n in &d.dicts_out {
                s.dicts.entry(n.clone()).or_default().1 = true;
            }
            s.functions.extend(d.functions.iter().copied());
            s.constants.extend(d.constants.iter().copied());
        }
        s.handle_set = s.handles.iter().cloned().collect();
        let bad: Vec<Union> = s.unions.keys().filter(|u| s.duplicate_members(u)).cloned().collect();
        s.bad_unions.extend(bad);
        s
    }

    fn duplicate_members(&self, u: &Union) -> bool {
        let types: Vec<String> = u.members.iter().filter_map(|x| self.union_member(x)).collect();
        let unique: BTreeSet<&String> = types.iter().collect();
        unique.len() != types.len()
    }

    /// Can the C++ layer express `t`? Only unions with two members of one C++ type cannot.
    fn supported(&self, t: &Ty) -> bool {
        match t {
            Ty::Union(u) => !self.bad_unions.contains(u) && u.members.iter().all(|x| self.supported(x)),
            Ty::Nullable(x) | Ty::Sequence(x) => self.supported(x),
            // A dictionary member the layer cannot express is left out of the struct (it keeps its default).
            _ => true,
        }
    }

    fn function_supported(&self, f: &Function) -> bool {
        self.supported(&f.ret) && f.params.iter().all(|p| self.supported(&p.ty))
    }

    /// The parent class of a handle class: its nearest ancestor that has a handle here.
    fn parent(&self, h: &str) -> Option<String> {
        self.m.ancestors(h).into_iter().find(|a| self.handle_set.contains(a))
    }

    fn root(&self, h: &str) -> String {
        let mut cur = h.to_string();
        while let Some(p) = self.parent(&cur) {
            cur = p;
        }
        cur
    }

    fn dict_fields(&self, d: &str) -> Vec<types::Field> {
        types::dictionary_fields(self.m, d).0
    }

    /// The C++ type of a union member, or `None` if the member is left out (as in Rust).
    fn union_member(&self, t: &Ty) -> Option<String> {
        Some(match t {
            Ty::Sequence(e) => format!("std::vector<{}>", owned_elem(e)),
            Ty::Str { .. } => "std::string".into(),
            Ty::Interface(n) | Ty::CallbackInterface(n) | Ty::Dictionary(n) => n.clone(),
            p if p.is_plain() => scalar(p),
            _ => return None,
        })
    }
}

fn scalar(t: &Ty) -> String {
    match t {
        Ty::Enum(e) => e.clone(),
        p => abi::scalar(p),
    }
}

/// A plain C value as its C++ value.
fn scalar_from_c(t: &Ty, v: &str) -> String {
    match t {
        Ty::Enum(e) => format!("static_cast<{e}>({v})"),
        _ => v.to_string(),
    }
}

/// A plain C++ value as its C value.
fn scalar_to_c(t: &Ty, v: &str) -> String {
    match t {
        Ty::Enum(e) => format!("static_cast<{}>({v})", abi::enum_c(e)),
        _ => v.to_string(),
    }
}

/// Element type of a list argument.
fn elem_in(e: &Ty) -> String {
    match e {
        Ty::Nullable(x) => match &**x {
            Ty::Interface(n) => format!("const {n}*"),
            other => elem_in(other),
        },
        Ty::Interface(n) => n.clone(),
        Ty::Str { .. } => "std::string_view".into(),
        Ty::Dictionary(d) => d.clone(),
        Ty::Union(u) => union_name(u),
        p if p.is_plain() => scalar(p),
        _ => unreachable!("list of {e}"),
    }
}

/// Element type of a returned list, or of a list held by a value (a dictionary member, a union member).
fn owned_elem(e: &Ty) -> String {
    match e {
        Ty::Nullable(x) => match &**x {
            Ty::Interface(n) => format!("std::optional<{n}>"),
            other => owned_elem(other),
        },
        Ty::Interface(n) => n.clone(),
        Ty::Str { .. } => "std::string".into(),
        Ty::Dictionary(d) => d.clone(),
        Ty::Union(u) => union_name(u),
        p if p.is_plain() => scalar(p),
        _ => unreachable!("list of {e}"),
    }
}

/// The C++ type of a parameter.
fn cpp_in(t: &Ty, omittable: bool) -> String {
    match t {
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => format!("std::optional<{}>", scalar(p)),
            Ty::Str { .. } => "std::optional<std::string_view>".into(),
            Ty::Interface(n) | Ty::CallbackInterface(n) => format!("const {n}*"),
            Ty::Dictionary(d) => format!("const std::optional<{d}>&"),
            Ty::Union(u) => format!("const std::optional<{}>&", union_name(u)),
            Ty::Callback(c) => c.clone(),
            Ty::Sequence(e) => format!("std::optional<std::span<const {}>>", elem_in(e)),
            other => cpp_in(other, omittable),
        },
        p if p.is_plain() && omittable => format!("std::optional<{}>", scalar(p)),
        p if p.is_plain() => scalar(p),
        Ty::Str { .. } if omittable => "std::optional<std::string_view>".into(),
        Ty::Str { .. } => "std::string_view".into(),
        Ty::Interface(n) | Ty::CallbackInterface(n) if omittable => format!("const {n}*"),
        Ty::Interface(n) | Ty::CallbackInterface(n) => format!("const {n}&"),
        Ty::Dictionary(d) if omittable => format!("const std::optional<{d}>&"),
        Ty::Dictionary(d) => format!("const {d}&"),
        Ty::Union(u) if omittable => format!("const std::optional<{}>&", union_name(u)),
        Ty::Union(u) => format!("const {}&", union_name(u)),
        Ty::Callback(c) => c.clone(),
        Ty::Sequence(e) => format!("std::span<const {}>", elem_in(e)),
        _ => unreachable!("parameter of type {t}"),
    }
}

/// The value passed for an omitted trailing parameter, or `None` if it cannot be left out.
fn omitted(p: &Param) -> Option<String> {
    if p.omittable() {
        return Some(match &p.ty {
            Ty::Interface(_) | Ty::CallbackInterface(_) => "nullptr".into(),
            Ty::Nullable(x) if matches!(**x, Ty::Interface(_) | Ty::CallbackInterface(_)) => "nullptr".into(),
            Ty::Callback(_) | Ty::Sequence(_) => "{}".into(),
            Ty::Nullable(x) if matches!(**x, Ty::Callback(_)) => "{}".into(),
            _ => "std::nullopt".into(),
        });
    }
    if p.optional && p.ty.is_plain() {
        let v = p.default.as_ref()?;
        let c = abi::c_default(&p.ty, v)?;
        return Some(scalar_from_c(&p.ty, &c));
    }
    None
}

/// Statements that turn the C++ argument `v` into its C form; returns the C expression.
fn to_c(t: &Ty, v: &str, omittable: bool, pre: &mut Vec<String>, n: &mut usize) -> String {
    *n += 1;
    let id = *n;
    match t {
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => optional_to_c(p, v, pre, id),
            Ty::Str { .. } => format!("detail::str({v})"),
            Ty::Interface(_) | Ty::CallbackInterface(_) => format!("({v} ? {v}->as_raw() : nullptr)"),
            Ty::Dictionary(d) => {
                pre.push(format!("std::optional<{}> d{id}_;", abi::dict(d)));
                pre.push(format!("if ({v}) d{id}_ = {v}->to_c(arena_);"));
                format!("(d{id}_ ? &*d{id}_ : nullptr)")
            }
            Ty::Union(u) => {
                pre.push(format!("std::optional<{}> u{id}_;", abi::union_c(u)));
                pre.push(format!("if ({v}) u{id}_ = {v}->to_c(arena_);"));
                format!("(u{id}_ ? &*u{id}_ : nullptr)")
            }
            Ty::Callback(c) => callback_to_c(c, v, true, pre, id),
            Ty::Sequence(e) => {
                let items = format!("items{id}_");
                pre.push(format!("std::span<const {}> {items} = {v} ? *{v} : std::span<const {}>();", elem_in(e), elem_in(e)));
                let s = slice_to_c(e, &items, pre, id);
                pre.push(format!("{} s{id}_ = {s};", abi::slice(e)));
                pre.push(format!("if (!{v}) s{id}_.items = nullptr;"));
                format!("s{id}_")
            }
            other => to_c(other, v, omittable, pre, n),
        },
        p if p.is_plain() && omittable => optional_to_c(p, v, pre, id),
        p if p.is_plain() => scalar_to_c(p, v),
        Ty::Str { .. } => format!("detail::str({v})"),
        Ty::Interface(_) | Ty::CallbackInterface(_) if omittable => format!("({v} ? {v}->as_raw() : nullptr)"),
        Ty::Interface(_) | Ty::CallbackInterface(_) => format!("{v}.as_raw()"),
        Ty::Dictionary(_) if omittable => to_c(&Ty::Nullable(Box::new(t.clone())), v, false, pre, n),
        Ty::Dictionary(d) => {
            pre.push(format!("{} d{id}_ = {v}.to_c(arena_);", abi::dict(d)));
            format!("&d{id}_")
        }
        Ty::Union(_) if omittable => to_c(&Ty::Nullable(Box::new(t.clone())), v, false, pre, n),
        Ty::Union(_) => format!("{v}.to_c(arena_)"),
        Ty::Callback(c) => callback_to_c(c, v, false, pre, id),
        Ty::Sequence(e) => slice_to_c(e, v, pre, id),
        _ => unreachable!("parameter of type {t}"),
    }
}

fn optional_to_c(p: &Ty, v: &str, pre: &mut Vec<String>, id: usize) -> String {
    pre.push(format!("{} o{id}_ {{}};", abi::optional(p)));
    pre.push(format!("if ({v}) {{ o{id}_.has_value = true; o{id}_.value = {}; }}", scalar_to_c(p, &format!("*{v}"))));
    format!("o{id}_")
}

/// The C slice of the span `v`.
fn slice_to_c(e: &Ty, v: &str, pre: &mut Vec<String>, id: usize) -> String {
    let slice = abi::slice(e);
    match e {
        Ty::Interface(n) => format!("{slice} {{ detail::nonNull(detail::handles<{}>({v})), {v}.size() }}", abi::handle(n)),
        Ty::Enum(en) => format!("{slice} {{ detail::nonNull(reinterpret_cast<const {}*>({v}.data())), {v}.size() }}", abi::enum_c(en)),
        p if p.is_plain() => format!("{slice} {{ detail::nonNull({v}.data()), {v}.size() }}"),
        _ => {
            let (item, conv) = match e {
                Ty::Nullable(x) if matches!(**x, Ty::Interface(_)) => {
                    let Ty::Interface(n) = &**x else { unreachable!() };
                    (format!("{}*", abi::handle(n)), "x ? x->as_raw() : nullptr".to_string())
                }
                Ty::Str { .. } => ("margen_str".into(), "detail::str(x)".into()),
                Ty::Dictionary(d) => (abi::dict(d), "x.to_c(arena_)".into()),
                Ty::Union(u) => (abi::union_c(u), "x.to_c(arena_)".into()),
                _ => unreachable!("list of {e}"),
            };
            pre.push(format!("std::vector<{item}> h{id}_;"));
            pre.push(format!("h{id}_.reserve({v}.size());"));
            pre.push(format!("for (const auto& x : {v}) h{id}_.push_back({conv});"));
            format!("{slice} {{ detail::nonNull(h{id}_.data()), h{id}_.size() }}")
        }
    }
}

fn callback_to_c(c: &str, v: &str, nullable: bool, pre: &mut Vec<String>, id: usize) -> String {
    let cty = abi::callback(c);
    pre.push(format!("{cty} cb{id}_ {{}};"));
    if !nullable {
        pre.push(format!("if (!{v}) throw DomException(MARGEN_TYPE_ERROR, \"TypeError\", \"the {c} is empty\");"));
    }
    pre.push(format!(
        "if ({v}) {{ cb{id}_.invoke = &detail::{cty}_trampoline; cb{id}_.user_data = new {c}({v}); cb{id}_.free_user_data = &detail::freeBoxed<{c}>; }}"
    ));
    format!("cb{id}_")
}

/// The C++ return type.
fn cpp_out(t: &Ty) -> String {
    match t {
        Ty::Undefined => "void".into(),
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => format!("std::optional<{}>", scalar(p)),
            Ty::Str { .. } => "std::optional<std::string>".into(),
            Ty::Interface(n) => format!("std::optional<{n}>"),
            Ty::Sequence(e) => format!("std::optional<std::vector<{}>>", owned_elem(e)),
            Ty::Union(u) => format!("std::optional<{}>", union_name(u)),
            other => cpp_out(other),
        },
        p if p.is_plain() => scalar(p),
        Ty::Str { .. } => "std::string".into(),
        Ty::Interface(n) => n.clone(),
        Ty::Sequence(e) => format!("std::vector<{}>", owned_elem(e)),
        Ty::Dictionary(d) => d.clone(),
        Ty::Union(u) => union_name(u),
        _ => unreachable!("result of type {t}"),
    }
}

/// The C++ value of the owned C result `r`.
fn from_c(t: &Ty, r: &str) -> String {
    match t {
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => format!("({r}.has_value ? std::optional<{}>({}) : std::nullopt)", scalar(p), scalar_from_c(p, &format!("{r}.value"))),
            Ty::Str { .. } => format!("detail::takeNullable({r})"),
            Ty::Interface(n) => format!("detail::ownedOrNull<{n}>({r})"),
            Ty::Sequence(e) => format!("({r}.items ? std::optional<std::vector<{}>>({}) : std::nullopt)", owned_elem(e), array_from_c(e, r)),
            Ty::Union(u) => format!("{}::take_result({r})", union_name(u)),
            other => from_c(other, r),
        },
        p if p.is_plain() => scalar_from_c(p, r),
        Ty::Str { .. } => format!("detail::take({r})"),
        Ty::Interface(n) => format!("{n}::from_owned({r})"),
        Ty::Sequence(e) => array_from_c(e, r),
        Ty::Dictionary(d) => format!("{d}::take_result({r})"),
        Ty::Union(u) => format!("{}::take_result({r}).value()", union_name(u)),
        _ => unreachable!("result of type {t}"),
    }
}

/// The items of the returned C array `r` as a vector, freeing the array.
fn array_from_c(e: &Ty, r: &str) -> String {
    if let Ty::Str { .. } = e.inner() {
        return format!("detail::take({r})");
    }
    let item = match e {
        Ty::Nullable(x) if matches!(**x, Ty::Interface(_)) => {
            let Ty::Interface(n) = &**x else { unreachable!() };
            format!("{r}.items[i] ? std::optional<{n}>({n}::from_borrowed({r}.items[i])) : std::nullopt")
        }
        Ty::Interface(n) => format!("{n}::from_borrowed({r}.items[i])"),
        p if p.is_plain() => scalar_from_c(p, &format!("{r}.items[i]")),
        _ => unreachable!("returned list of {e}"),
    };
    format!(
        "[&] {{ std::vector<{}> v; v.reserve({r}.len); for (std::size_t i = 0; i < {r}.len; ++i) v.push_back({item}); {}_free({r}); return v; }}()",
        owned_elem(e),
        abi::array(e)
    )
}

/// The C++ type of a callback argument (borrowed for the duration of the call).
fn cb_arg(t: &Ty) -> String {
    match t {
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => format!("std::optional<{}>", scalar(p)),
            Ty::Interface(n) => format!("const {n}*"),
            Ty::Str { .. } => "std::optional<std::string_view>".into(),
            other => cb_arg(other),
        },
        p if p.is_plain() => scalar(p),
        Ty::Str { .. } => "std::string_view".into(),
        Ty::Interface(n) => format!("const {n}&"),
        Ty::Sequence(e) => match e.inner() {
            Ty::Interface(n) => format!("std::span<const {n}>"),
            Ty::Str { .. } => "std::span<const std::string_view>".into(),
            x => format!("std::span<const {}>", scalar(x)),
        },
        _ => unreachable!("callback argument of type {t}"),
    }
}

/// Statements in a trampoline that turn the C argument `c` into the C++ one; returns the expression.
fn cb_arg_conv(t: &Ty, c: &str, pre: &mut Vec<String>) -> String {
    match t {
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => format!("({c}.has_value ? std::optional<{}>({}) : std::nullopt)", scalar(p), scalar_from_c(p, &format!("{c}.value"))),
            Ty::Interface(n) => {
                pre.push(format!("std::optional<{n}> {c}_h;"));
                pre.push(format!("if ({c}) {c}_h = {n}::from_borrowed({c});"));
                format!("({c}_h ? &*{c}_h : nullptr)")
            }
            Ty::Str { .. } => format!("detail::viewNullable({c})"),
            other => cb_arg_conv(other, c, pre),
        },
        p if p.is_plain() => scalar_from_c(p, c),
        Ty::Str { .. } => format!("detail::view({c})"),
        Ty::Interface(n) => {
            pre.push(format!("{n} {c}_h = {n}::from_borrowed({c});"));
            format!("{c}_h")
        }
        Ty::Sequence(e) => match e.inner() {
            Ty::Interface(n) => format!("std::span<const {n}>(reinterpret_cast<const {n}*>({c}.items), {c}.len)"),
            Ty::Str { .. } => {
                pre.push(format!("std::vector<std::string_view> {c}_v;"));
                pre.push(format!("for (std::size_t i = 0; i < {c}.len; ++i) {c}_v.push_back(detail::view({c}.items[i]));"));
                format!("std::span<const std::string_view>({c}_v)")
            }
            Ty::Enum(en) => {
                pre.push(format!("std::vector<{en}> {c}_v;"));
                pre.push(format!("for (std::size_t i = 0; i < {c}.len; ++i) {c}_v.push_back(static_cast<{en}>({c}.items[i]));"));
                format!("std::span<const {en}>({c}_v)")
            }
            x => format!("std::span<const {}>({c}.items, {c}.len)", scalar(x)),
        },
        _ => unreachable!("callback argument of type {t}"),
    }
}

/// The C++ method name of a function: the C name after the interface's prefix; constructors are `create`.
fn method_name(f: &Function) -> String {
    let p = crate::plan::prefix(&f.iface);
    let tail = f.c_name.strip_prefix(&format!("{p}_")).unwrap_or(&f.c_name);
    if f.kind == FnKind::Constructor {
        let rest = tail.strip_prefix("new").unwrap_or(tail);
        return format!("create{rest}");
    }
    ident(tail)
}

/// One C++ signature of a function: the parameters kept (the others are omitted and get their default).
struct Signature {
    params: Vec<(String, String)>,
    /// `Some(expressions)` for an overload that forwards to the full one with these values for the parameters left out.
    forward: Option<Vec<String>>,
    /// The last parameter, a list, taken as a braced list (`add({"a", "b"})`).
    braced_list: bool,
}

fn signatures(f: &Function) -> Vec<Signature> {
    let mut params: Vec<(String, String)> = Vec::new();
    if f.explicit_document {
        params.push(("const Document&".into(), "document".into()));
    }
    let lead = params.len();
    let mut names = BTreeSet::new();
    for p in &f.params {
        let mut name = ident(&p.idl_name);
        if name == "document" && f.explicit_document {
            name.push('_');
        }
        while !names.insert(name.clone()) {
            name.push('_');
        }
        params.push((cpp_in(&p.ty, p.omittable()), name));
    }
    let mut out = vec![Signature { params: params.clone(), forward: None, braced_list: false }];
    if let Some(last) = f.params.last() {
        if let Ty::Sequence(e) = &last.ty {
            if matches!(**e, Ty::Str { .. } | Ty::Interface(_)) {
                let mut ps = params.clone();
                let l = ps.last_mut().unwrap();
                l.0 = format!("std::initializer_list<{}>", elem_in(e));
                out.push(Signature { params: ps, forward: None, braced_list: true });
            }
        }
    }
    // Overloads without the trailing parameters that can be left out, shortest last.
    let mut values = Vec::new();
    for (i, p) in f.params.iter().enumerate().rev() {
        let Some(v) = omitted(p) else { break };
        values.insert(0, v);
        out.push(Signature { params: params[..lead + i].to_vec(), forward: Some(values.clone()), braced_list: false });
    }
    out
}

/// Where the method is declared and defined.
struct Method {
    decl: String,
    def: String,
}

fn emit_method(s: &Scope, f: &Function, class: &str, name: &str) -> Vec<Method> {
    let is_static = f.is_static || f.kind == FnKind::Constructor;
    let ret = cpp_out(&f.ret);
    let mut out = Vec::new();
    for sig in signatures(f) {
        let params: Vec<String> = sig.params.iter().map(|(t, n)| format!("{t} {n}")).collect();
        let cv = if is_static { "" } else { " const" };
        let comment = f.idl.replace('\n', " ");
        let decl = format!(
            "    // {}.{}\n    {}{ret} {name}({}){cv};\n",
            f.iface,
            comment.trim_end_matches(';'),
            if is_static { "static " } else { "" },
            params.join(", ")
        );
        let mut def = format!("inline {ret} {class}::{name}({}){cv}\n{{\n", params.join(", "));
        if let Some(values) = &sig.forward {
            let mut args: Vec<String> = sig.params.iter().map(|(_, n)| n.clone()).collect();
            args.extend(values.iter().cloned());
            let _ = writeln!(def, "    return {name}({});\n}}", args.join(", "));
        } else if sig.braced_list {
            let mut args: Vec<String> = sig.params.iter().map(|(_, n)| n.clone()).collect();
            let (t, last) = sig.params.last().unwrap();
            let e = t.trim_start_matches("std::initializer_list<").trim_end_matches('>');
            *args.last_mut().unwrap() = format!("std::span<const {e}>({last}.begin(), {last}.size())");
            let _ = writeln!(def, "    return {name}({});\n}}", args.join(", "));
        } else {
            def.push_str(&call_body(s, f, &sig));
            def.push_str("}\n");
        }
        out.push(Method { decl, def });
    }
    out
}

fn call_body(_s: &Scope, f: &Function, sig: &Signature) -> String {
    let mut o = String::new();
    let mut pre = Vec::new();
    let mut args = Vec::new();
    let has_self = !f.is_static && f.kind != FnKind::Constructor;
    if f.explicit_document {
        args.push("document.as_raw()".to_string());
    }
    if has_self {
        args.push("as_raw()".to_string());
    }
    let lead = if f.explicit_document { 1 } else { 0 };
    let mut n = 0;
    for (i, p) in f.params.iter().enumerate() {
        let name = &sig.params[lead + i].1;
        args.push(to_c(&p.ty, name, p.omittable(), &mut pre, &mut n));
    }
    if pre.iter().chain(args.iter()).any(|x| x.contains("arena_")) {
        o.push_str("    detail::Arena arena_;\n");
    }
    for l in &pre {
        let _ = writeln!(o, "    {l}");
    }
    let call = |args: &[String]| format!("{}({})", f.c_name, args.join(", "));
    if f.status {
        if f.ret == Ty::Undefined {
            let _ = writeln!(o, "    detail::check({});", call(&args));
        } else {
            let _ = writeln!(o, "    {} result_;", abi::c_out(&f.ret));
            args.push("&result_".into());
            let _ = writeln!(o, "    detail::check({});", call(&args));
            let _ = writeln!(o, "    return {};", from_c(&f.ret, "result_"));
        }
    } else if f.ret == Ty::Undefined {
        let _ = writeln!(o, "    {};", call(&args));
    } else {
        let _ = writeln!(o, "    auto result_ = {};", call(&args));
        let _ = writeln!(o, "    return {};", from_c(&f.ret, "result_"));
    }
    o
}

fn cpp_default(t: &Ty, v: Option<&Value>) -> Option<String> {
    let v = v?;
    let c = abi::c_default(t, v)?;
    Some(scalar_from_c(t, &c))
}

/// A dictionary member: (C++ name, C++ type, default initializer, field).
fn dict_members(s: &Scope, d: &str) -> Vec<(String, String, String, types::Field)> {
    let mut out = Vec::new();
    for f in s.dict_fields(d) {
        if !s.supported(&f.ty) {
            continue;
        }
        let name = ident(f.c_name.trim_end_matches('_'));
        let optional = !f.required && f.default.is_none();
        let (ty, init) = match &f.ty {
            p if p.is_plain() && optional => (format!("std::optional<{}>", scalar(p)), String::new()),
            p if p.is_plain() => (scalar(p), cpp_default(p, f.default.as_ref()).map(|d| format!(" = {d}")).unwrap_or_else(|| " {}".into())),
            Ty::Nullable(x) if x.is_plain() => (
                format!("std::optional<{}>", scalar(x)),
                match &f.default {
                    Some(v) if !matches!(v, Value::Null) => cpp_default(x, Some(v)).map(|d| format!(" = {d}")).unwrap_or_default(),
                    _ => String::new(),
                },
            ),
            Ty::Str { .. } if optional => ("std::optional<std::string>".into(), String::new()),
            Ty::Str { .. } => (
                "std::string".into(),
                match &f.default {
                    Some(Value::Str(v)) => format!(" = {v:?}"),
                    _ => String::new(),
                },
            ),
            Ty::Nullable(x) if matches!(**x, Ty::Str { .. }) => (
                "std::optional<std::string>".into(),
                match &f.default {
                    Some(Value::Str(v)) => format!(" = std::string({v:?})"),
                    _ => String::new(),
                },
            ),
            Ty::Interface(n) | Ty::CallbackInterface(n) => (format!("std::optional<{n}>"), String::new()),
            Ty::Nullable(x) if matches!(**x, Ty::Interface(_) | Ty::CallbackInterface(_)) => {
                let (Ty::Interface(n) | Ty::CallbackInterface(n)) = &**x else { unreachable!() };
                (format!("std::optional<{n}>"), String::new())
            }
            Ty::Dictionary(n) => (format!("std::shared_ptr<const {n}>"), String::new()),
            Ty::Union(u) => (format!("std::optional<{}>", union_name(u)), String::new()),
            Ty::Nullable(x) if matches!(**x, Ty::Union(_)) => {
                let Ty::Union(u) = &**x else { unreachable!() };
                (format!("std::optional<{}>", union_name(u)), String::new())
            }
            Ty::Sequence(e) => (format!("std::optional<std::vector<{}>>", owned_elem(e)), String::new()),
            Ty::Nullable(x) if matches!(**x, Ty::Sequence(_)) => {
                let Ty::Sequence(e) = &**x else { unreachable!() };
                (format!("std::optional<std::vector<{}>>", owned_elem(e)), String::new())
            }
            // Callbacks inside dictionaries are left at their default (null), as in Rust; see COVERAGE.md.
            _ => continue,
        };
        // Every member has an initializer, so that a designated initializer may name only some (`{ .once = true }`)
        // without -Wmissing-field-initializers.
        let init = if init.is_empty() { " {}".to_string() } else { init };
        out.push((name, ty, init, f));
    }
    out
}

/// The dictionaries and unions a value type holds by value (they must be defined before it).
fn value_deps(s: &Scope, t: &Ty, out: &mut Vec<String>) {
    match t {
        Ty::Dictionary(d) => out.push(format!("dict:{d}")),
        Ty::Union(u) => {
            if s.unions.contains_key(u) {
                out.push(format!("union:{}", u.name));
            }
        }
        Ty::Nullable(x) | Ty::Sequence(x) => value_deps(s, x, out),
        _ => {}
    }
}

fn emit_dict_struct(o: &mut String, s: &Scope, d: &str, input: bool, output: bool) {
    let _ = writeln!(o, "/* dictionary {d}. The member initializers are the IDL defaults; an empty std::optional is a member left out. */\nstruct {d} {{");
    for (n, t, init, f) in dict_members(s, d) {
        let _ = writeln!(o, "    {t} {n}{init};{}", if f.required { " // required" } else { "" });
    }
    if input {
        let _ = writeln!(o, "\n    {} to_c(detail::Arena& arena) const;", abi::dict(d));
    }
    if output {
        let _ = writeln!(o, "    static {d} take_result({} result);", abi::dict_result(d));
    }
    let _ = writeln!(o, "}};\n");
}

fn emit_dict_defs(o: &mut String, s: &Scope, d: &str, input: bool, output: bool) {
    let members = dict_members(s, d);
    if input {
        let c = abi::dict(d);
        let c_fields: BTreeSet<String> = emit_c::dict_fields(s.m, d).into_iter().map(|x| x.1).collect();
        let _ = writeln!(o, "inline {c} {d}::to_c(detail::Arena& arena) const\n{{\n    (void)arena;\n    {c} out_;\n    {c}_default(&out_);");
        for (n, _, _, f) in &members {
            let raw = &f.c_name;
            if !c_fields.contains(raw) {
                continue;
            }
            let optional = !f.required && f.default.is_none();
            let line = match &f.ty {
                p if p.is_plain() && optional => format!("if ({n}) {{ out_.has_{raw} = true; out_.{raw} = {}; }}", scalar_to_c(p, &format!("*{n}"))),
                p if p.is_plain() => format!("out_.{raw} = {};", scalar_to_c(p, n)),
                Ty::Nullable(x) if x.is_plain() => {
                    format!("out_.{raw}.has_value = {n}.has_value(); if ({n}) out_.{raw}.value = {};", scalar_to_c(x, &format!("*{n}")))
                }
                Ty::Str { .. } if optional => format!("if ({n}) out_.{raw} = detail::str(std::string_view(*{n}));"),
                Ty::Str { .. } => format!("out_.{raw} = detail::str(std::string_view({n}));"),
                Ty::Nullable(x) if matches!(**x, Ty::Str { .. }) => format!("out_.{raw} = detail::str({n});"),
                _ if matches!(f.ty.inner(), Ty::Interface(_) | Ty::CallbackInterface(_)) => format!("if ({n}) out_.{raw} = {n}->as_raw();"),
                Ty::Dictionary(_) => format!("if ({n}) out_.{raw} = arena.keep({n}->to_c(arena));"),
                _ if matches!(f.ty.inner(), Ty::Union(_)) => {
                    if optional || f.ty.is_nullable() {
                        format!("if ({n}) out_.{raw} = arena.keep({n}->to_c(arena));")
                    } else {
                        format!("if ({n}) out_.{raw} = {n}->to_c(arena);")
                    }
                }
                _ if matches!(f.ty.inner(), Ty::Sequence(_)) => {
                    let Ty::Sequence(e) = f.ty.inner() else { unreachable!() };
                    let (item, conv) = owned_elem_to_c(e);
                    format!(
                        "if ({n}) {{ std::vector<{item}> items; for (const auto& x : *{n}) items.push_back({conv}); std::size_t size = items.size(); out_.{raw} = {} {{ detail::nonNull(arena.keepVector(std::move(items))), size }}; }}",
                        abi::slice(e)
                    )
                }
                _ => continue,
            };
            let _ = writeln!(o, "    {line}");
        }
        let _ = writeln!(o, "    return out_;\n}}\n");
    }
    if output {
        let r = abi::dict_result(d);
        let _ = writeln!(o, "inline {d} {d}::take_result({r} result)\n{{\n    {d} out_;");
        for (_, cn, f) in emit_c::dict_result_fields(s.m, d) {
            let Some((n, t, _, _)) = members.iter().find(|x| x.3.c_name == cn) else { continue };
            let optional = !f.required && f.default.is_none();
            let v = format!("result.{cn}");
            let line = match &f.ty {
                p if p.is_plain() && optional => format!("if ({v}.has_value) out_.{n} = {};", scalar_from_c(p, &format!("{v}.value"))),
                p if p.is_plain() => format!("out_.{n} = {};", scalar_from_c(p, &v)),
                Ty::Nullable(x) if x.is_plain() => format!("if ({v}.has_value) out_.{n} = {};", scalar_from_c(x, &format!("{v}.value"))),
                _ if matches!(f.ty.inner(), Ty::Str { .. }) => {
                    if t.starts_with("std::optional") {
                        format!("if ({v}.data) out_.{n} = std::string(detail::view({v}));")
                    } else {
                        format!("out_.{n} = std::string(detail::view({v}));")
                    }
                }
                _ if matches!(f.ty.inner(), Ty::Interface(_)) => {
                    let Ty::Interface(i) = f.ty.inner() else { unreachable!() };
                    format!("if ({v}) out_.{n} = {i}::from_borrowed({v});")
                }
                _ if matches!(f.ty.inner(), Ty::Sequence(_)) => {
                    let Ty::Sequence(e) = f.ty.inner() else { unreachable!() };
                    let item = match &**e {
                        Ty::Nullable(x) if matches!(**x, Ty::Interface(_)) => {
                            let Ty::Interface(i) = &**x else { unreachable!() };
                            format!("{v}.items[i] ? std::optional<{i}>({i}::from_borrowed({v}.items[i])) : std::nullopt")
                        }
                        Ty::Interface(i) => format!("{i}::from_borrowed({v}.items[i])"),
                        Ty::Str { .. } => format!("std::string(detail::view({v}.items[i]))"),
                        p if p.is_plain() => scalar_from_c(p, &format!("{v}.items[i]")),
                        _ => continue,
                    };
                    format!(
                        "if ({v}.items) {{ std::vector<{}> items; for (std::size_t i = 0; i < {v}.len; ++i) items.push_back({item}); out_.{n} = std::move(items); }}",
                        owned_elem(e)
                    )
                }
                _ if matches!(f.ty.inner(), Ty::Union(_)) => {
                    let Ty::Union(u) = f.ty.inner() else { unreachable!() };
                    format!("out_.{n} = {}::copy_result({v});", union_name(u))
                }
                _ => continue,
            };
            let _ = writeln!(o, "    {line}");
        }
        let _ = writeln!(o, "    {r}_clear(&result);\n    return out_;\n}}\n");
    }
}

/// The C item type of a list member of a value, and the conversion of one item `x`.
fn owned_elem_to_c(e: &Ty) -> (String, String) {
    match e {
        Ty::Nullable(x) if matches!(**x, Ty::Interface(_)) => {
            let Ty::Interface(n) = &**x else { unreachable!() };
            (format!("{}*", abi::handle(n)), "x ? x->as_raw() : nullptr".into())
        }
        Ty::Interface(n) => (format!("{}*", abi::handle(n)), "x.as_raw()".into()),
        Ty::Str { .. } => ("margen_str".into(), "detail::str(std::string_view(x))".into()),
        Ty::Enum(en) => (abi::enum_c(en), format!("static_cast<{}>(x)", abi::enum_c(en))),
        Ty::Dictionary(d) => (abi::dict(d), "x.to_c(arena)".into()),
        Ty::Union(u) => (abi::union_c(u), "x.to_c(arena)".into()),
        p => (abi::scalar(p), "x".into()),
    }
}

fn emit_union_struct(o: &mut String, s: &Scope, u: &Union, input: bool, output: bool) {
    let name = union_name(u);
    let members: Vec<String> = u.members.iter().filter_map(|x| s.union_member(x)).collect();
    let base = format!("std::variant<{}>", members.join(", "));
    let _ = writeln!(o, "/* The union {}. */\nstruct {name} : {base} {{\n    using Base = {base};\n    using Base::Base;", Ty::Union(u.clone()));
    if input {
        let _ = writeln!(o, "    {} to_c(detail::Arena& arena) const;", abi::union_c(u));
    }
    if output {
        let r = abi::union_result(u);
        let _ = writeln!(o, "    static std::optional<{name}> copy_result(const {r}& result);\n    static std::optional<{name}> take_result({r} result);");
    }
    let _ = writeln!(o, "}};\n");
}

fn emit_union_defs(o: &mut String, s: &Scope, u: &Union, input: bool, output: bool) {
    let name = union_name(u);
    let included: Vec<&Ty> = u.members.iter().filter(|x| s.union_member(x).is_some()).collect();
    if input {
        let c = abi::union_c(u);
        let _ = writeln!(o, "inline {c} {name}::to_c(detail::Arena& arena) const\n{{\n    (void)arena;\n    {c} out_ {{}};\n    switch (index()) {{");
        for (i, mbr) in included.iter().enumerate() {
            let field = abi::union_field(mbr);
            let x = format!("std::get<{i}>(static_cast<const Base&>(*this))");
            let value = match mbr {
                p if p.is_plain() => scalar_to_c(p, &x),
                Ty::Str { .. } => format!("detail::str(std::string_view({x}))"),
                Ty::Interface(_) | Ty::CallbackInterface(_) => format!("{x}.as_raw()"),
                Ty::Dictionary(_) => format!("arena.keep({x}.to_c(arena))"),
                Ty::Sequence(e) => {
                    let (item, conv) = owned_elem_to_c(e);
                    format!(
                        "[&] {{ std::vector<{item}> items; for (const auto& x : {x}) items.push_back({conv}); std::size_t size = items.size(); return {} {{ detail::nonNull(arena.keepVector(std::move(items))), size }}; }}()",
                        abi::slice(e)
                    )
                }
                _ => unreachable!(),
            };
            let _ = writeln!(o, "    case {i}:\n        out_.tag = {};\n        out_.value.{field} = {value};\n        break;", abi::union_tag_value(u, mbr));
        }
        let _ = writeln!(o, "    }}\n    return out_;\n}}\n");
    }
    if output {
        let r = abi::union_result(u);
        let _ = writeln!(o, "inline std::optional<{name}> {name}::copy_result(const {r}& result)\n{{\n    switch (result.tag) {{");
        for (i, mbr) in included.iter().enumerate() {
            let field = abi::union_field(mbr);
            let v = format!("result.value.{field}");
            let value = match mbr {
                p if p.is_plain() => scalar_from_c(p, &v),
                Ty::Str { .. } => format!("std::string(detail::view({v}))"),
                Ty::Interface(n) => {
                    let _ = writeln!(o, "    case {}:\n        if (!{v})\n            return std::nullopt;\n        return {name}(std::in_place_index<{i}>, {n}::from_borrowed({v}));", abi::union_tag_value(u, mbr));
                    continue;
                }
                _ => continue,
            };
            let _ = writeln!(o, "    case {}:\n        return {name}(std::in_place_index<{i}>, {value});", abi::union_tag_value(u, mbr));
        }
        let _ = writeln!(o, "    default:\n        return std::nullopt;\n    }}\n}}\n");
        let _ = writeln!(o, "inline std::optional<{name}> {name}::take_result({r} result)\n{{\n    auto out_ = copy_result(result);\n    {r}_clear(&result);\n    return out_;\n}}\n");
    }
}

fn enum_type(o: &mut String, s: &Scope, e: &str) {
    let en = &s.m.enums[e];
    let c = abi::enum_c(e);
    let up = naming::upper_snake(e);
    let values: Vec<String> = en.values.iter().map(|v| format!("\"{v}\"")).collect();
    let _ = writeln!(o, "/* enum {e}: {}. */\nenum class {e} : std::underlying_type_t<{c}> {{", values.join(", "));
    for v in &en.values {
        let _ = writeln!(o, "    {} = MARGEN_{up}_{},", naming::enum_value_rust(v), naming::enum_value_c(v));
    }
    let _ = writeln!(o, "}};\n");
}

/// `std::function` type of a callback.
fn callback_function(s: &Scope, c: &str) -> String {
    let m = s.m;
    let args: Vec<String> = m.callbacks[c].args.iter().filter_map(|a| types::resolve(m, &a.ty, &a.ext, false).ok()).map(|t| cb_arg(&t)).collect();
    format!("std::function<{}({})>", emit_c::callback_ret(m, c), args.join(", "))
}

fn emit_trampoline(o: &mut String, name: &str, function: &str, ret: &str, args: &[(String, Ty)]) {
    let c_params: String = args.iter().map(|(n, t)| format!(", {} {n}", abi::c_borrowed(t))).collect();
    let mut pre = Vec::new();
    let call: Vec<String> = args.iter().map(|(n, t)| cb_arg_conv(t, n, &mut pre)).collect();
    let _ = writeln!(o, "inline {ret} {name}(void* user_data{c_params})\n{{\n    return guarded<{ret}>([&]() -> {ret} {{");
    for l in &pre {
        let _ = writeln!(o, "        {l}");
    }
    let _ = writeln!(o, "        return (*static_cast<{function}*>(user_data))({});\n    }});\n}}\n", call.join(", "));
}

fn handle_class(o: &mut String, s: &Scope, h: &str, methods: &[Method], consts: &[String], usings: &BTreeSet<String>) {
    let c = abi::handle(h);
    let parent = s.parent(h);
    let kind = if s.callback_interfaces.contains(&h.to_string()) { "callback interface" } else { "interface" };
    match &parent {
        None => {
            let _ = writeln!(o, "/* {kind} {h}: a counted reference to an engine object. Copying takes a new reference; the destructor releases it. */");
            let _ = writeln!(o, "class {h} {{\npublic:\n    using c_type = {c};\n");
            let _ = writeln!(o, "    /* Takes over a reference the caller owns. */\n    static {h} from_owned({c}* raw) noexcept {{ return {h}(raw); }}");
            let _ = writeln!(o, "    /* Takes a new reference to a borrowed handle. */\n    static {h} from_borrowed({c}* raw) noexcept {{ return {h}(raw ? {c}_retain(raw) : nullptr); }}\n");
            let _ = writeln!(o, "    /* The copy is empty, like a moved-from handle, on a thread the engine cannot be reached from (another thread of\n       the program is the document thread): a copy that took no reference would release one too many. */\n    {h}(const {h}& other) noexcept\n        : m_raw(other.m_raw)\n    {{\n        if (m_raw)\n            m_raw = {c}_retain(static_cast<{c}*>(m_raw));\n    }}");
            let _ = writeln!(o, "    {h}({h}&& other) noexcept\n        : m_raw(std::exchange(other.m_raw, nullptr))\n    {{\n    }}");
            let _ = writeln!(o, "    {h}& operator=(const {h}& other) noexcept\n    {{\n        {h} copy(other);\n        std::swap(m_raw, copy.m_raw);\n        return *this;\n    }}");
            let _ = writeln!(o, "    {h}& operator=({h}&& other) noexcept\n    {{\n        std::swap(m_raw, other.m_raw);\n        return *this;\n    }}");
            let _ = writeln!(o, "    ~{h}()\n    {{\n        if (m_raw)\n            {c}_release(static_cast<{c}*>(m_raw));\n    }}\n");
            let _ = writeln!(o, "    /* The C handle, still owned by this object. */\n    {c}* as_raw() const noexcept {{ return static_cast<{c}*>(m_raw); }}");
            let _ = writeln!(o, "    /* Identity: the same engine object (=== in JavaScript). */\n    friend bool operator==(const {h}& a, const {h}& b) noexcept {{ return a.m_raw == b.m_raw; }}\n");
        }
        Some(p) => {
            let _ = writeln!(o, "/* {kind} {h}: a counted reference to an engine object; usable wherever a {p} is. */");
            let _ = writeln!(o, "class {h} : public {p} {{\npublic:\n    using c_type = {c};\n");
            let _ = writeln!(o, "    static {h} from_owned({c}* raw) noexcept {{ return {h}(raw); }}");
            let _ = writeln!(o, "    static {h} from_borrowed({c}* raw) noexcept {{ return {h}(raw ? {c}_retain(raw) : nullptr); }}");
            let _ = writeln!(o, "    {c}* as_raw() const noexcept {{ return reinterpret_cast<{c}*>({}::as_raw()); }}", s.root(h));
            if crate::adapters::has_downcast(h) {
                let _ = writeln!(o, "    /* object as a {h}, or std::nullopt if it is not one. */\n    static std::optional<{h}> downcast(const {} & object);", s.root(h));
            }
            let _ = writeln!(o);
        }
    }
    if s.callback_interfaces.contains(&h.to_string()) {
        let ops = emit_c::callback_interface_ops(s.m, h);
        if ops.len() == 1 {
            let (_, _, ret, params) = &ops[0];
            let args: Vec<String> = params.iter().map(|(_, _, t)| cb_arg(t)).collect();
            let _ = writeln!(o, "    /* The C++ function a {h} calls. */\n    using Function = std::function<{ret}({})>;", args.join(", "));
            let _ = writeln!(o, "    /* A {h} that calls `function`. The engine calls it on the thread whose call caused it; what it throws is reported to the\n       callback error handler (set_callback_error_handler) and does not reach the engine. */\n    static {h} create(Function function);\n");
        }
    }
    for c in consts {
        o.push_str(c);
    }
    for u in usings {
        if let Some(p) = &parent {
            let _ = writeln!(o, "    using {p}::{u};");
        }
    }
    for m in methods {
        o.push_str(&m.decl);
    }
    let _ = writeln!(o, "\nprotected:");
    match &parent {
        None => {
            let _ = writeln!(o, "    explicit {h}(void* raw) noexcept\n        : m_raw(raw)\n    {{\n    }}\n\nprivate:\n    void* m_raw;\n}};\n");
        }
        Some(p) => {
            let _ = writeln!(o, "    explicit {h}(void* raw) noexcept\n        : {p}(raw)\n    {{\n    }}\n}};\n");
        }
    }
}

fn constant(ty: &Ty, value: &Value) -> (String, String) {
    let lit = match (ty, value) {
        (Ty::Float { .. }, Value::Int(i)) => format!("{i}.0"),
        (Ty::Int(k), Value::Int(i)) if k.c().starts_with('u') => format!("{i}u"),
        (_, v) => v.to_string(),
    };
    (if ty.is_plain() { scalar(ty) } else { "int64_t".into() }, lit)
}

/// Every class's methods, by class, in emission order, and the C functions the layer leaves to C.
fn plan_methods(s: &Scope) -> (BTreeMap<String, Vec<(String, Method)>>, Vec<String>) {
    let mut by_class: BTreeMap<String, Vec<(String, Method)>> = BTreeMap::new();
    let mut names: BTreeMap<String, BTreeSet<String>> = BTreeMap::new();
    let mut left_to_c = Vec::new();
    for i in &s.functions {
        let f = &s.plan.functions[*i];
        if !s.function_supported(f) {
            left_to_c.push(f.c_name.clone());
            continue;
        }
        let used = names.entry(f.iface.clone()).or_default();
        let mut name = method_name(f);
        while used.contains(&name) {
            name.push('_');
        }
        used.insert(name.clone());
        for m in emit_method(s, f, &f.iface, &name) {
            by_class.entry(f.iface.clone()).or_default().push((name.clone(), m));
        }
    }
    (by_class, left_to_c)
}

/// The order classes are defined in: each after its parent.
fn class_order(s: &Scope) -> Vec<String> {
    let mut out: Vec<String> = Vec::new();
    fn visit(s: &Scope, h: &str, out: &mut Vec<String>) {
        if out.iter().any(|x| x == h) {
            return;
        }
        if let Some(p) = s.parent(h) {
            visit(s, &p, out);
        }
        out.push(h.to_string());
    }
    for h in &s.handles {
        visit(s, h, &mut out);
    }
    out
}

/// Dictionaries and unions in an order where each comes after the values it holds by value.
fn value_order(s: &Scope) -> Vec<String> {
    let mut deps: BTreeMap<String, Vec<String>> = BTreeMap::new();
    for d in s.dicts.keys() {
        let mut v = Vec::new();
        for f in s.dict_fields(d) {
            // Nested dictionaries are held by pointer and need no order.
            if !matches!(f.ty, Ty::Dictionary(_)) {
                value_deps(s, &f.ty, &mut v);
            }
        }
        deps.insert(format!("dict:{d}"), v);
    }
    for u in s.unions.keys() {
        let mut v = Vec::new();
        for x in &u.members {
            value_deps(s, x, &mut v);
        }
        deps.insert(format!("union:{}", u.name), v);
    }
    let mut out = Vec::new();
    fn visit(k: &str, deps: &BTreeMap<String, Vec<String>>, out: &mut Vec<String>, active: &mut BTreeSet<String>) {
        if out.iter().any(|x| x == k) || !deps.contains_key(k) || !active.insert(k.to_string()) {
            return;
        }
        for d in &deps[k] {
            visit(d, deps, out, active);
        }
        out.push(k.to_string());
    }
    let keys: Vec<String> = deps.keys().cloned().collect();
    for k in keys {
        visit(&k, &deps, &mut out, &mut BTreeSet::new());
    }
    out
}

pub fn header(m: &Model, plan: &Plan, decls: &Decls) -> String {
    let s = Scope::new(m, plan, decls);
    let wired: Vec<Group> = wired_groups().into_iter().filter(|g| *g != groups::RUNTIME).collect();
    let mut o = String::new();
    let _ = writeln!(
        o,
        "/*\n * Margen web API for C++: a class for every interface of the groups {} (docs/BINDINGS.md, section 21).\n *\n * {}\n * Header-only and inline over the C functions of their headers; what the classes share is in margen/web_runtime.hpp.\n * SPDX-License-Identifier: LGPL-2.1-or-later\n */\n#ifndef MARGEN_WEB_HPP\n#define MARGEN_WEB_HPP\n",
        wired.iter().map(|g| groups::info(*g).name).collect::<Vec<_>>().join(", "),
        emit_c::BANNER
    );
    for g in &wired {
        let _ = writeln!(o, "#include <margen/{}.h>", groups::info(*g).name);
    }
    let _ = writeln!(o, "#include <margen/web_runtime.hpp>\n\nnamespace margen {{\n");

    // 1. Names, so that any declaration can mention any type.
    for h in &s.handles {
        let _ = writeln!(o, "class {h};");
    }
    let mut static_holders: BTreeSet<String> = BTreeSet::new();
    for i in &s.functions {
        let f = &plan.functions[*i];
        if !s.handle_set.contains(&f.iface) {
            static_holders.insert(f.iface.clone());
        }
    }
    for h in &static_holders {
        let _ = writeln!(o, "struct {h};");
    }
    for d in s.dicts.keys() {
        let _ = writeln!(o, "struct {d};");
    }
    for u in s.unions.keys().filter(|u| !s.bad_unions.contains(*u)) {
        let _ = writeln!(o, "struct {};", union_name(u));
    }
    let _ = writeln!(o);

    // 2. Enumerations and callback types.
    for e in &s.enums {
        enum_type(&mut o, &s, e);
    }
    for c in &s.callbacks {
        let _ = writeln!(o, "/* callback {c}: called by the engine on the thread whose call caused it; its arguments are borrowed for the call. */\nusing {c} = {};\n", callback_function(&s, c));
    }

    // 3. Classes.
    let (mut methods, left_to_c) = plan_methods(&s);
    let mut consts: BTreeMap<String, Vec<String>> = BTreeMap::new();
    let mut loose_consts = String::new();
    for i in &s.constants {
        let (iface, idl, _, ty, value, _) = &plan.constants[*i];
        let (t, lit) = constant(ty, value);
        if s.handle_set.contains(iface) {
            consts.entry(iface.clone()).or_default().push(format!("    // {iface}.{idl}\n    static constexpr {t} {idl} = {lit};\n"));
        } else {
            let _ = writeln!(loose_consts, "// {iface}.{idl}\ninline constexpr {t} {}_{idl} = {lit};", naming::upper_snake(iface));
        }
    }
    let mut method_names: BTreeMap<String, BTreeSet<String>> = BTreeMap::new();
    for (class, ms) in &methods {
        method_names.insert(class.clone(), ms.iter().map(|(n, _)| n.clone()).collect());
    }
    for h in class_order(&s) {
        let ms = methods.remove(&h).unwrap_or_default();
        // Names an ancestor also has: without a using-declaration the class's own would hide the ancestor's.
        let own: BTreeSet<String> = ms.iter().map(|(n, _)| n.clone()).collect();
        // Constructors (`create`) are left hidden: `CustomEvent::create` must not find `Event::create`.
        let mut usings = BTreeSet::new();
        for a in m.ancestors(&h).iter().filter(|a| s.handle_set.contains(*a)) {
            if let Some(names) = method_names.get(a) {
                usings.extend(own.intersection(names).filter(|n| !n.starts_with("create")).cloned());
            }
        }
        let decls: Vec<Method> = ms.into_iter().map(|(_, m)| m).collect();
        handle_class(&mut o, &s, &h, &decls, consts.get(&h).map(Vec::as_slice).unwrap_or(&[]), &usings);
        methods.insert(h.clone(), decls.into_iter().map(|m| (String::new(), m)).collect());
    }
    for h in &static_holders {
        let what = if m.interfaces.get(h).map(|i| i.kind) == Some(InterfaceKind::Namespace) { "namespace" } else { "interface" };
        let _ = writeln!(o, "/* {what} {h}: static members only. */\nstruct {h} {{\n    {h}() = delete;");
        for (_, mt) in methods.get(h).map(Vec::as_slice).unwrap_or(&[]) {
            o.push_str(&mt.decl);
        }
        let _ = writeln!(o, "}};\n");
    }
    o.push_str(&loose_consts);
    if !loose_consts.is_empty() {
        o.push('\n');
    }

    // 4. Dictionaries and unions, each after the values it holds.
    for k in value_order(&s) {
        if let Some(d) = k.strip_prefix("dict:") {
            let (i, out) = s.dicts[d];
            emit_dict_struct(&mut o, &s, d, i, out);
        } else if let Some(u) = s.unions.keys().find(|u| k == format!("union:{}", u.name)) {
            if !s.bad_unions.contains(u) {
                let (i, out) = s.unions[u];
                emit_union_struct(&mut o, &s, u, i, out);
            }
        }
    }

    // 5. Trampolines: the C functions the engine calls for C++ callbacks.
    let _ = writeln!(o, "namespace detail {{\n");
    for c in &s.callbacks {
        let args: Vec<(String, Ty)> =
            m.callbacks[c].args.iter().filter_map(|a| types::resolve(m, &a.ty, &a.ext, false).ok().map(|t| (naming::c_ident(&a.name), t))).collect();
        emit_trampoline(&mut o, &format!("{}_trampoline", abi::callback(c)), c, &emit_c::callback_ret(m, c), &args);
    }
    for h in &s.callback_interfaces {
        let ops = emit_c::callback_interface_ops(m, h);
        if let [(snake, _, ret, params)] = ops.as_slice() {
            let args: Vec<(String, Ty)> = params.iter().map(|(_, n, t)| (n.clone(), t.clone())).collect();
            emit_trampoline(&mut o, &format!("{}_{snake}_trampoline", abi::handle(h)), &format!("{h}::Function"), ret, &args);
        }
    }
    let _ = writeln!(o, "}} // namespace detail\n");

    // 6. Definitions.
    for h in &s.handles {
        if s.parent(h).is_some() && crate::adapters::has_downcast(h) {
            let root = s.root(h);
            let _ = writeln!(o, "inline std::optional<{h}> {h}::downcast(const {root}& object)\n{{\n    {}* raw = {}_downcast(object.as_raw());\n    if (!raw)\n        return std::nullopt;\n    return from_borrowed(raw);\n}}\n", abi::handle(h), abi::handle(h));
        }
        if s.callback_interfaces.contains(h) {
            let ops = emit_c::callback_interface_ops(m, h);
            if let [(snake, _, _, _)] = ops.as_slice() {
                let c = abi::handle(h);
                let _ = writeln!(o, "inline {h} {h}::create(Function function)\n{{\n    auto* box = new Function(std::move(function));\n    {c}* raw = {c}_new(&detail::{c}_{snake}_trampoline, box, &detail::freeBoxed<Function>);\n    if (!raw)\n        throw std::bad_alloc();\n    return from_owned(raw);\n}}\n");
            }
        }
    }
    for k in value_order(&s) {
        if let Some(d) = k.strip_prefix("dict:") {
            let (i, out) = s.dicts[d];
            emit_dict_defs(&mut o, &s, d, i, out);
        } else if let Some(u) = s.unions.keys().find(|u| k == format!("union:{}", u.name)) {
            if !s.bad_unions.contains(u) {
                let (i, out) = s.unions[u];
                emit_union_defs(&mut o, &s, u, i, out);
            }
        }
    }
    for h in class_order(&s).iter().chain(static_holders.iter()) {
        for (_, mt) in methods.get(h).map(Vec::as_slice).unwrap_or(&[]) {
            o.push_str(&mt.def);
            o.push('\n');
        }
    }
    let _ = writeln!(o, "}} // namespace margen\n");
    if !left_to_c.is_empty() {
        let _ = writeln!(o, "/*\n * Not wrapped in C++ (a union of two members with one C++ type); call the C functions directly:");
        for c in &left_to_c {
            let _ = writeln!(o, " *   {c}");
        }
        let _ = writeln!(o, " */\n");
    }
    let _ = writeln!(o, "#endif");
    o
}

pub fn all(m: &Model, plan: &Plan, decls: &Decls) -> Vec<(String, String)> {
    vec![(RUNTIME.to_string(), include_str!("../runtime/web_runtime.hpp").to_string()), (HEADER.to_string(), header(m, plan, decls))]
}
