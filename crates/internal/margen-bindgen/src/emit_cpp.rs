//! The C++ glue: for every group, `glue/<group>.h` (conversions shared with the groups above it) and `glue/<group>.cpp`
//! (the exported C functions, each calling WebCore).

use crate::abi;
use crate::adapters;
use crate::decls::Decls;
use crate::emit_c;
use crate::groups::{self, Group};
use crate::idl::Value;
use crate::model::{InterfaceKind, Model};
use crate::naming;
use crate::plan::{Call, Ctx, FnKind, Function, Geometry, Plan};
use crate::types::{self, Ty};
use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write;

/// What the glue may assume about the WebCore sources it compiles against.
#[derive(Default, Clone)]
pub struct Engine {
    /// Basenames of the headers that exist (`Node.h`). `None`: assume every header exists.
    pub headers: Option<BTreeSet<String>>,
    /// C++ classes with a WTF type-check specialisation (`is<T>()`). `None`: assume all have one.
    pub type_checked: Option<BTreeSet<String>>,
}

impl Engine {
    fn header_exists(&self, h: &str) -> bool {
        self.headers.as_ref().map(|s| s.contains(h)).unwrap_or(true)
    }
    pub fn has_type_check(&self, class: &str) -> bool {
        self.type_checked.as_ref().map(|s| s.contains(class)).unwrap_or(true)
    }

    /// Scans a WebCore source tree (and the generated sources next to it) for header names and type-check specialisations.
    pub fn scan(dirs: &[std::path::PathBuf]) -> Engine {
        let mut headers = BTreeSet::new();
        let mut checked = BTreeSet::new();
        let mut stack: Vec<std::path::PathBuf> = dirs.to_vec();
        while let Some(d) = stack.pop() {
            let Ok(rd) = std::fs::read_dir(&d) else { continue };
            for e in rd.flatten() {
                let p = e.path();
                if p.is_dir() {
                    stack.push(p);
                    continue;
                }
                let name = e.file_name().to_string_lossy().to_string();
                if !name.ends_with(".h") {
                    continue;
                }
                headers.insert(name);
                let Ok(text) = std::fs::read_to_string(&p) else { continue };
                if !text.contains("TYPE_TRAITS") && !text.contains("TypeCastTraits<const") {
                    continue;
                }
                for line in text.lines() {
                    let l = line.trim();
                    let class = if let Some(rest) = l.strip_prefix("SPECIALIZE_TYPE_TRAITS_") {
                        // SPECIALIZE_TYPE_TRAITS_BEGIN(WebCore::X) and SPECIALIZE_TYPE_TRAITS_<KIND>(X, ...)
                        if rest.starts_with("END") || rest.starts_with("BEGIN(ClassName") {
                            continue;
                        }
                        rest.split_once('(').map(|(_, a)| a.split([',', ')']).next().unwrap_or("").trim().to_string())
                    } else if let Some(p) = l.find("TypeCastTraits<const ") {
                        let a = &l[p + "TypeCastTraits<const ".len()..];
                        a.split([',', '>']).next().map(|s| s.trim().to_string())
                    } else {
                        None
                    };
                    if let Some(c) = class {
                        let c = c.trim_start_matches("WebCore::").to_string();
                        if !c.is_empty() && c.chars().all(|ch| ch.is_ascii_alphanumeric() || ch == '_') {
                            checked.insert(c);
                        }
                    }
                }
            }
        }
        Engine { headers: Some(headers), type_checked: Some(checked) }
    }
}

fn bare(cpp: &str) -> &str {
    cpp.trim_start_matches("WebCore::")
}

/// The header that declares a WebCore type (`WebCore::A::B` lives in `A.h`).
fn header_of(cpp: &str) -> String {
    format!("{}.h", bare(cpp).split("::").next().unwrap())
}

/// The C++ type WebKit's bindings use to store a value of `t` inside a sequence, union or dictionary.
pub fn storage(m: &Model, t: &Ty, in_union: bool) -> String {
    match t {
        Ty::Undefined => "void".into(),
        Ty::Bool => "bool".into(),
        Ty::Int(k) => k.c().into(),
        Ty::Float { double: true, .. } => "double".into(),
        Ty::Float { double: false, .. } => "float".into(),
        Ty::Str { atom: true, .. } => "WTF::AtomString".into(),
        Ty::Str { .. } => "WTF::String".into(),
        Ty::Interface(n) => format!("WTF::Ref<{}>", m.cpp_class(n)),
        Ty::CallbackInterface(n) if in_union => format!("WTF::RefPtr<{}>", m.cpp_class(n)),
        Ty::CallbackInterface(n) => format!("WTF::Ref<{}>", m.cpp_class(n)),
        Ty::Callback(n) if in_union => format!("WTF::RefPtr<WebCore::{n}>"),
        Ty::Callback(n) => format!("WTF::Ref<WebCore::{n}>"),
        Ty::Dictionary(d) => m.cpp_dictionary(d),
        Ty::Enum(e) => m.cpp_enum(e),
        Ty::Sequence(e) => format!("WTF::Vector<{}>", storage(m, e, false)),
        Ty::Union(u) => format!("WTF::Variant<{}>", u.members.iter().map(|x| storage(m, x, true)).collect::<Vec<_>>().join(", ")),
        Ty::Nullable(x) => match &**x {
            Ty::Interface(n) | Ty::CallbackInterface(n) => format!("WTF::RefPtr<{}>", m.cpp_class(n)),
            Ty::Callback(n) => format!("WTF::RefPtr<WebCore::{n}>"),
            Ty::Str { .. } => storage(m, x, in_union),
            other => format!("std::optional<{}>", storage(m, other, in_union)),
        },
    }
}

/// Generates the statements converting the C value `c` to the C++ value `var`, for an argument (`param`) or a value
/// stored inside a sequence, union or dictionary. Failing conversions return a status.
struct Conv<'a> {
    m: &'a Model,
    out: Vec<String>,
    tmp: usize,
}

impl<'a> Conv<'a> {
    fn new(m: &'a Model) -> Self {
        Conv { m, out: Vec::new(), tmp: 0 }
    }

    /// A converter whose temporaries are numbered from `tmp` on, so that several conversions in one scope do not clash.
    fn starting_at(m: &'a Model, tmp: usize) -> Self {
        Conv { m, out: Vec::new(), tmp }
    }

    fn fresh(&mut self, base: &str) -> String {
        self.tmp += 1;
        format!("{base}_{}", self.tmp)
    }

    fn line(&mut self, s: String) {
        self.out.push(s);
    }

    /// A function argument. WebIDL defaults that the C caller leaves out are applied here, because WebCore takes the
    /// plain value for an optional argument with a default (`optional (boolean or ImportNodeOptions) options = false` is a
    /// `Variant<bool, ImportNodeOptions>`, `optional DOMString type = "text/html"` a `String`).
    fn argument(&mut self, t: &Ty, c: &str, omittable: bool, default: Option<&Value>, what: &str) -> String {
        match (t, default) {
            (Ty::Str { atom, null_to_empty }, Some(Value::Str(text))) if omittable => {
                let var = self.fresh("v");
                let f = if *null_to_empty { "fromCNullToEmpty" } else { "fromC" };
                let class = if *atom { "WTF::AtomString" } else { "WTF::String" };
                self.line(format!("{class} {var} = {c}.data ? {class} {{ {f}({c}) }} : {class} {{ WTF::String::fromUTF8({}) }};", cpp_string_literal(text)));
                format!("WTF::move({var})")
            }
            (Ty::Union(u), Some(d)) if omittable => match union_default(self.m, u, d) {
                Some(init) => {
                    let e = self.value(t, c, true, true, what);
                    let var = e.trim_start_matches("WTF::move(").trim_end_matches(')').to_string();
                    self.line(format!("if (!{var})\n        {var}.emplace({init});"));
                    format!("WTF::move(*{var})")
                }
                None => self.value(t, c, true, omittable, what),
            },
            _ => self.value(t, c, true, omittable, what),
        }
    }

    /// Converts `c` of type `t`; returns the expression to pass on. `what` names the value in error messages.
    fn value(&mut self, t: &Ty, c: &str, param: bool, omittable: bool, what: &str) -> String {
        let m = self.m;
        let var = self.fresh("v");
        match t {
            Ty::Undefined => unreachable!("undefined argument"),
            Ty::Bool | Ty::Int(_) => {
                if omittable {
                    self.line(format!("auto {var} = optionalFromC({c});"));
                } else {
                    self.line(format!("auto {var} = {c};"));
                }
                var
            }
            Ty::Float { unrestricted, .. } => {
                if omittable {
                    self.line(format!("auto {var} = optionalFromC({c});"));
                    if !unrestricted {
                        self.line(format!("if ({var} && !std::isfinite(*{var})) return typeError(\"{what} is not a finite number\");"));
                    }
                } else {
                    self.line(format!("auto {var} = {c};"));
                    if !unrestricted {
                        self.line(format!("if (!std::isfinite({var})) return typeError(\"{what} is not a finite number\");"));
                    }
                }
                var
            }
            Ty::Str { atom, null_to_empty } => {
                let f = if *null_to_empty { "fromCNullToEmpty" } else { "fromC" };
                if *atom {
                    self.line(format!("auto {var} = WTF::AtomString {{ {f}({c}) }};"));
                } else {
                    self.line(format!("auto {var} = {f}({c});"));
                }
                format!("WTF::move({var})")
            }
            Ty::Enum(e) => {
                let cpp = m.cpp_enum(e);
                if omittable {
                    self.line(format!("std::optional<{cpp}> {var};"));
                    self.line(format!(
                        "if ({c}.has_value) {{ auto e = enumFromC({c}.value); if (!e) return typeError(\"{what} is not a valid {e} value\"); {var} = *e; }}"
                    ));
                } else {
                    self.line(format!("auto {var}_c = enumFromC({c});"));
                    self.line(format!("if (!{var}_c) return typeError(\"{what} is not a valid {e} value\");"));
                    self.line(format!("auto {var} = *{var}_c;"));
                }
                var
            }
            Ty::Interface(n) => {
                let h = abi::handle(n);
                let cls = m.cpp_class(n);
                if omittable {
                    return self.value(&Ty::Nullable(Box::new(t.clone())), c, param, false, what);
                }
                self.line(format!("if (!{c}) return nullArgument(\"{what}\");"));
                if param {
                    self.line(format!("auto& {var} = fromHandle<{h}>({c});"));
                    var
                } else {
                    self.line(format!("WTF::Ref<{cls}> {var} {{ fromHandle<{h}>({c}) }};"));
                    format!("WTF::move({var})")
                }
            }
            Ty::CallbackInterface(n) => {
                let h = abi::handle(n);
                let cls = m.cpp_class(n);
                if omittable {
                    return self.value(&Ty::Nullable(Box::new(t.clone())), c, param, false, what);
                }
                self.line(format!("if (!{c}) return nullArgument(\"{what}\");"));
                self.line(format!("WTF::Ref<{cls}> {var} {{ fromHandle<{h}>({c}) }};"));
                format!("WTF::move({var})")
            }
            Ty::Callback(n) => {
                let adapter = adapters::callback_adapter_class(n);
                self.line(format!("if (!{c}.invoke) {{ margen::abi::freeUserData({c}.free_user_data, {c}.user_data); return nullArgument(\"{what}\"); }}"));
                self.line(format!("WTF::Ref<WebCore::{n}> {var} = {adapter}::create(context, {c});"));
                format!("WTF::move({var})")
            }
            Ty::Dictionary(d) if is_aggregate_dictionary(m, d) => {
                let cpp = m.cpp_dictionary(d);
                self.line(format!("std::optional<{cpp}> {var};"));
                self.line(format!("if (auto s = dictFromC({c}, {var})) return s;"));
                format!("WTF::move(*{var})")
            }
            Ty::Dictionary(d) => {
                let cpp = m.cpp_dictionary(d);
                self.line(format!("{cpp} {var};"));
                self.line(format!("if (auto s = dictFromC({c}, {var})) return s;"));
                format!("WTF::move({var})")
            }
            Ty::Sequence(e) => {
                let inner = storage(m, e, false);
                self.line(format!("WTF::Vector<{inner}> {var};"));
                self.line(format!("if (!{c}.items && {c}.len) return nullArgument(\"{what}\");"));
                self.line(format!("{var}.reserveInitialCapacity({c}.len);"));
                self.line(format!("for (size_t i = 0; i < {c}.len; ++i) {{"));
                let item = match e.inner() {
                    Ty::Dictionary(_) => format!("&{c}.items[i]"),
                    _ => format!("{c}.items[i]"),
                };
                let mark = self.out.len();
                let expr = self.value(e, &item, false, false, what);
                for l in self.out[mark..].iter_mut() {
                    *l = format!("    {l}");
                }
                self.line(format!("    {var}.append({expr});"));
                self.line("}".into());
                format!("WTF::move({var})")
            }
            Ty::Union(u) => {
                let cpp = storage(m, t, false);
                self.line(format!("std::optional<{cpp}> {var};"));
                if omittable {
                    self.line(format!("if ({c}) {{ if (auto s = unionFromC(*{c}, {var})) return s; }}"));
                    format!("WTF::move({var})")
                } else {
                    let _ = u;
                    self.line(format!("if (auto s = unionFromC({c}, {var})) return s;"));
                    format!("WTF::move(*{var})")
                }
            }
            Ty::Nullable(x) => match &**x {
                Ty::Interface(n) | Ty::CallbackInterface(n) => {
                    let h = abi::handle(n);
                    let cls = m.cpp_class(n);
                    if param && matches!(**x, Ty::Interface(_)) {
                        self.line(format!("auto* {var} = fromNullableHandle<{h}>({c});"));
                        var
                    } else {
                        self.line(format!("WTF::RefPtr<{cls}> {var} {{ fromNullableHandle<{h}>({c}) }};"));
                        format!("WTF::move({var})")
                    }
                }
                Ty::Callback(n) => {
                    let adapter = adapters::callback_adapter_class(n);
                    self.line(format!("WTF::RefPtr<WebCore::{n}> {var};"));
                    self.line(format!(
                        "if ({c}.invoke) {var} = {adapter}::create(context, {c}); else margen::abi::freeUserData({c}.free_user_data, {c}.user_data);"
                    ));
                    format!("WTF::move({var})")
                }
                p if p.is_plain() => self.value(p, c, param, true, what),
                Ty::Str { .. } | Ty::Dictionary(_) => self.value(x, c, param, false, what),
                Ty::Union(_) => self.value(x, c, param, true, what),
                Ty::Sequence(_) => {
                    let cpp = storage(m, x, false);
                    self.line(format!("std::optional<{cpp}> {var};"));
                    self.line(format!("if ({c}.items || {c}.len) {{"));
                    let mark = self.out.len();
                    let expr = self.value(x, c, false, false, what);
                    for l in self.out[mark..].iter_mut() {
                        *l = format!("    {l}");
                    }
                    self.line(format!("    {var} = {expr};"));
                    self.line("}".into());
                    format!("WTF::move({var})")
                }
                other => self.value(other, c, param, omittable, what),
            },
        }
    }
}

/// The C++ expression for the context arguments of a call.
fn ctx_args(f: &Function) -> Vec<String> {
    f.ctx
        .iter()
        .map(|c| match c {
            Ctx::Document | Ctx::ScriptExecutionContext => {
                if f.explicit_document {
                    "documentImpl".to_string()
                } else {
                    "impl.document()".to_string()
                }
            },
            Ctx::EntryDocument => {
                if f.explicit_document {
                    "&documentImpl".to_string()
                } else {
                    "&impl.document()".to_string()
                }
            }
        })
        .collect()
}

fn is_node(m: &Model, iface: &str) -> bool {
    iface == "Node" || m.is_ancestor("Node", iface)
}

/// The C++ expression for the document `impl`, an object of `iface`, belongs to.
fn document_of(m: &Model, iface: &str) -> &'static str {
    match iface {
        "Document" => "impl",
        "Range" => "impl.startContainer().document()",
        _ => {
            assert!(is_node(m, iface), "{iface} has no document");
            "impl.document()"
        }
    }
}

/// The member as messages name it: `Element.getBoundingClientRect`.
fn member_name(f: &Function) -> String {
    if f.kind == FnKind::Constructor {
        return format!("new {}()", f.iface);
    }
    format!("{}.{}", f.iface, f.idl.split(['(', ';']).next().unwrap_or("").rsplit(' ').next().unwrap_or(""))
}

pub(crate) fn function_body(m: &Model, f: &Function) -> String {
    let mut o = String::new();
    let _ = writeln!(o, "MARGEN_API {}\n{{", emit_c::prototype_with(f, false));
    // Any thread may call this function; the engine runs it on the document thread (docs/BINDINGS.md, section 18).
    let mut names: Vec<String> = emit_c::c_params(f).into_iter().map(|(_, n, _)| n).collect();
    if f.status && f.ret != Ty::Undefined {
        names.push("result".to_string());
    }
    names.insert(0, f.c_name.clone());
    let _ = writeln!(o, "    MARGEN_ON_DOCUMENT_THREAD({});", names.join(", "));
    let has_self = !f.is_static && f.kind != FnKind::Constructor;
    // The engine owns a callback's user data from the call on (section 8): a call that fails before the callback is
    // adopted releases it.
    let release: String = f
        .params
        .iter()
        .filter(|p| matches!(p.ty.inner(), Ty::Callback(_)))
        .map(|p| format!("margen::abi::freeUserData({c}.free_user_data, {c}.user_data); ", c = p.c_name))
        .collect();
    let fail = |o: &mut String, cond: &str, ret: &str| {
        if release.is_empty() {
            let _ = writeln!(o, "    if ({cond}) return {ret};");
        } else {
            let _ = writeln!(o, "    if ({cond}) {{ {release}return {ret}; }}");
        }
    };
    if has_self {
        if f.status {
            fail(&mut o, "!self", "nullArgument(\"self\")");
        }
        let _ = writeln!(o, "    auto& impl = fromHandle<{}>(self);", abi::handle(&f.iface));
    }
    if f.explicit_document {
        fail(&mut o, "!document", "nullArgument(\"document\")");
        let _ = writeln!(o, "    auto& documentImpl = fromHandle<margen_document>(document);");
    }
    let needs_context =
        f.params.iter().any(|p| matches!(p.ty.inner(), Ty::Callback(_)) || matches!(&p.ty, Ty::Sequence(e) if matches!(e.inner(), Ty::Callback(_))));
    if needs_context {
        let ctx = if f.explicit_document {
            "&documentImpl"
        } else if has_self && is_node(m, &f.iface) {
            "&impl.document()"
        } else {
            "nullptr"
        };
        let _ = writeln!(o, "    WebCore::ScriptExecutionContext* context = {ctx};");
    }
    if let Some((fields, any)) = &f.setting {
        let doc = if f.explicit_document { "documentImpl" } else { "impl.document()" };
        let join = if *any { " || " } else { " && " };
        let cond = fields.iter().map(|x| format!("{doc}.settingsValues().{x}")).collect::<Vec<_>>().join(join);
        let what = member_name(f);
        if release.is_empty() {
            let _ = writeln!(o, "    if (!({cond}))\n        return settingOff(\"{what}\");");
        } else {
            let _ = writeln!(o, "    if (!({cond})) {{\n        {release}\n        return settingOff(\"{what}\");\n    }}");
        }
    }
    // Callbacks first, so that their user data is released if a later argument is rejected.
    let mut conv = Conv::new(m);
    let mut order: Vec<usize> = (0..f.params.len()).collect();
    order.sort_by_key(|i| !matches!(f.params[*i].ty.inner(), Ty::Callback(_)));
    let mut exprs = vec![String::new(); f.params.len()];
    for i in order {
        let p = &f.params[i];
        let mut e = conv.argument(&p.ty, &p.c_name, p.omittable(), p.default.as_ref(), &p.idl_name);
        if p.variadic {
            let Ty::Sequence(inner) = &p.ty else { unreachable!() };
            let v = conv.fresh("variadic");
            if let Ty::Interface(n) = &**inner {
                // WebCore takes variadic objects as references (`FixedVector<std::reference_wrapper<ShadowRoot>>`); the
                // converted vector keeps them alive for the call.
                let items = e.trim_start_matches("WTF::move(").trim_end_matches(')').to_string();
                let class = m.cpp_class(n);
                conv.line(format!("WTF::Vector<std::reference_wrapper<{class}>> {v}_items;"));
                conv.line(format!("{v}_items.reserveInitialCapacity({items}.size());"));
                conv.line(format!("for (auto& item : {items})\n        {v}_items.append(item.get());"));
                conv.line(format!("WTF::FixedVector<std::reference_wrapper<{class}>> {v} {{ WTF::move({v}_items) }};"));
            } else {
                conv.line(format!("WTF::FixedVector<{}> {v} {{ {e} }};", storage(m, inner, false)));
            }
            e = format!("WTF::move({v})");
        }
        if p.narrowed {
            e = format!("widen({e})");
        }
        exprs[i] = e;
    }
    for l in conv.out {
        let _ = writeln!(o, "    {l}");
    }
    // After the arguments: a wrong one is reported first, as on the web.
    if let Some(geometry) = f.geometry {
        // Which window the document belongs to, and whether its layout can answer (see LayoutForCall in MargenGlue.h). No
        // member that needs geometry takes a callback, so there is no user data to release.
        assert!(release.is_empty(), "{} takes a callback and needs geometry", f.c_name);
        let doc = if f.explicit_document { "documentImpl" } else { document_of(m, &f.iface) };
        match geometry {
            Geometry::Layout => {
                let _ = writeln!(o, "    LayoutForCall layout {{ {doc}, \"{}\"_s }};", member_name(f));
                let _ = writeln!(o, "    if (auto s = layout.status())\n        return s;");
            }
            Geometry::RenderTree => {
                let _ = writeln!(o, "    LayoutForCall layout {{ {doc}, \"{}\"_s, LayoutForCall::Source::RenderTree }};", member_name(f));
                let _ = writeln!(o, "    if (auto s = layout.status())\n        return s;");
            }
            Geometry::NotYet(reason) => {
                let _ = writeln!(o, "    if (auto s = needsRenderTree({doc}, \"{}\"_s, \"{reason}\"_s))\n        return s;", member_name(f));
            }
            Geometry::HitTest => {
                let _ = writeln!(o, "    LayoutForCall layout({doc}, \"{}\"_s, x, y);", member_name(f));
                let _ = writeln!(o, "    if (auto s = layout.status())\n        return s;");
            }
        }
    }
    if f.needs_animations() {
        assert!(release.is_empty(), "{} takes a callback and needs animations", f.c_name);
        let doc = if f.explicit_document { "documentImpl" } else { document_of(m, &f.iface) };
        let _ = writeln!(o, "    if (auto s = needsAnimations({doc}, \"{}\"_s))\n        return s;", member_name(f));
    }
    // The call.
    let mut args: Vec<String> = Vec::new();
    let call = match &f.call {
        Call::Method { name, implemented_by, leading } => {
            args.extend(leading.iter().cloned());
            args.extend(ctx_args(f));
            args.extend(exprs.iter().cloned());
            match implemented_by {
                Some(by) => {
                    let mut all = vec!["impl".to_string()];
                    all.extend(args);
                    format!("WebCore::{by}::{name}({})", all.join(", "))
                }
                None => format!("impl.{name}({})", args.join(", ")),
            }
        }
        Call::Static { class, name } => {
            args.extend(ctx_args(f));
            args.extend(exprs.iter().cloned());
            format!("{class}::{name}({})", args.join(", "))
        }
        Call::Create { class } => {
            args.extend(ctx_args(f));
            args.extend(exprs.iter().cloned());
            format!("{class}::create({})", args.join(", "))
        }
        Call::Glue { name } => {
            let mut all = Vec::new();
            if has_self {
                all.push("impl".to_string());
            }
            all.extend(exprs.iter().cloned());
            format!("margen::glue::{name}({})", all.join(", "))
        }
    };
    let call = match &f.result_field {
        Some(field) => format!("{call}.{field}"),
        None if f.is_number() => format!("asNumber({call})"),
        None => call,
    };
    if let Some(i) = f.return_value_arg {
        // The operation returns one of its arguments: a new reference to it.
        let _ = writeln!(o, "    if (!result)\n        return nullArgument(\"result\");");
        let _ = writeln!(o, "    if (auto s = call([&]() -> decltype(auto) {{ return {call}; }}))\n        return s;");
        let _ = writeln!(
            o,
            "    *result = Out<{}>::from({});\n    return MARGEN_OK;\n}}",
            abi::c_out(&f.ret),
            exprs[i].trim_start_matches("WTF::move(").trim_end_matches(')')
        );
        return o;
    }
    // A DOMString result that is not nullable is never null in C (section 3): WebCore's null string, which an absent
    // attribute gives, is the empty string there, as it is in JavaScript.
    let non_null_string = matches!(f.ret, Ty::Str { .. });
    if f.status {
        if f.ret == Ty::Undefined {
            let _ = writeln!(o, "    return call([&]() -> decltype(auto) {{ return {call}; }});");
        } else if non_null_string {
            let _ = writeln!(o, "    if (!result)\n        return nullArgument(\"result\");");
            let _ = writeln!(o, "    if (auto s = callResult<margen_string>([&]() -> decltype(auto) {{ return {call}; }}, result))\n        return s;");
            let _ = writeln!(o, "    *result = nonNull(*result);\n    return MARGEN_OK;");
        } else {
            let _ = writeln!(o, "    if (!result)\n        return nullArgument(\"result\");");
            let _ = writeln!(o, "    return callResult<{}>([&]() -> decltype(auto) {{ return {call}; }}, result);", abi::c_out(&f.ret));
        }
    } else if f.ret == Ty::Undefined {
        let _ = writeln!(o, "    {call};");
    } else if non_null_string {
        let _ = writeln!(o, "    return nonNull(callDirect<margen_string>([&]() -> decltype(auto) {{ return {call}; }}));");
    } else {
        let _ = writeln!(o, "    return callDirect<{}>([&]() -> decltype(auto) {{ return {call}; }});", abi::c_out(&f.ret));
    }
    o.push_str("}\n");
    o
}

/// The internal header of a group.
pub fn group_header(m: &Model, plan: &Plan, decls: &Decls, engine: &Engine, g: Group) -> String {
    let d = &decls.groups[&g];
    let info = groups::info(g);
    let mut o = String::new();
    let _ = writeln!(o, "/*\n * Margen web API C ABI: C++ conversions of the `{}` group, shared with the groups above it.\n *\n * {}\n * SPDX-License-Identifier: LGPL-2.1-or-later\n */\n\n#pragma once\n", info.name, emit_c::BANNER);
    let _ = writeln!(o, "#include \"glue/MargenGlue.h\"\n#include \"margen/{}.h\"", info.name);
    for dep in &d.deps {
        let _ = writeln!(o, "#include \"glue/{}.h\"", groups::info(*dep).name);
    }
    // WebCore headers.
    let mut headers = BTreeSet::new();
    for h in &d.handles {
        headers.insert(header_of(&m.cpp_class(h)));
    }
    for e in &d.enums {
        headers.insert(header_of(&m.cpp_enum(e)));
    }
    for n in d.dicts_in.iter().chain(&d.dicts_out) {
        headers.insert(header_of(&m.cpp_dictionary(n)));
    }
    for c in &d.callbacks {
        headers.insert(format!("{c}.h"));
    }
    for i in &d.functions {
        let f = &plan.functions[*i];
        headers.insert(header_of(&m.cpp_class(&f.iface)));
        match &f.call {
            Call::Method { implemented_by: Some(by), .. } => {
                headers.insert(format!("{by}.h"));
            }
            Call::Method { leading, .. } => {
                for l in leading {
                    if l.starts_with("WebCore::HTMLNames") {
                        headers.insert("HTMLNames.h".into());
                    } else if l.starts_with("WebCore::SVGNames") {
                        headers.insert("SVGNames.h".into());
                    }
                }
            }
            Call::Static { class, .. } => {
                headers.insert(header_of(class));
            }
            _ => {}
        }
        if f.setting.is_some() {
            headers.insert("DocumentSettingsValues.h".into());
        }
        if !f.ctx.is_empty() || f.explicit_document || f.setting.is_some() {
            headers.insert("Document.h".into());
        }
    }
    headers.extend(adapters::extra_headers(g, info.name).iter().map(|s| s.to_string()));
    // WebKit defines many inline members in a separate `<Class>Inlines.h` (NodeInlines.h, ElementInlines.h, ...); the glue
    // calls them, so it includes the ones the engine has. Only a scanned engine says which exist.
    if engine.headers.is_some() {
        let inlines: Vec<String> = headers.iter().map(|h| h.replace(".h", "Inlines.h")).filter(|h| engine.header_exists(h)).collect();
        headers.extend(inlines);
    }
    let mut missing = Vec::new();
    for h in &headers {
        if engine.header_exists(h) {
            let _ = writeln!(o, "#include \"{h}\"");
        } else {
            missing.push(h.clone());
        }
    }
    if !missing.is_empty() {
        let _ = writeln!(o, "// Not found in the engine sources (the types come from the headers above): {}", missing.join(", "));
    }
    let _ = writeln!(o, "#include <cmath>\n#include <cstring>\n\nnamespace margen::glue {{\n");

    // Handles.
    for h in &d.handles {
        let c = abi::handle(h);
        let root = m.root_of(h);
        let _ = writeln!(o, "template<> struct HandleTraits<{c}> {{\n    using Type = {};\n    using Root = {};\n}};", m.cpp_class(h), m.cpp_class(&root));
        let _ = writeln!(o, "template<> struct Out<{c}*> : HandleOut<{c}> {{ }};\n");
    }

    // Enumerations.
    for e in &d.enums {
        let en = &m.enums[e];
        let c = abi::enum_c(e);
        let cpp = m.cpp_enum(e);
        let up = naming::upper_snake(e);
        let _ = writeln!(o, "inline std::optional<{cpp}> enumFromC({c} value)\n{{\n    switch (value) {{");
        for v in &en.values {
            let _ = writeln!(o, "    case MARGEN_{up}_{}:\n        return {cpp}::{};", naming::enum_value_c(v), naming::cpp_enumerator(v));
        }
        let _ = writeln!(o, "    }}\n    return std::nullopt;\n}}\n");
        let _ = writeln!(o, "template<> struct Out<{c}> {{\n    static {c} from({cpp} value)\n    {{\n        switch (value) {{");
        for v in &en.values {
            let _ = writeln!(o, "        case {cpp}::{}:\n            return MARGEN_{up}_{};", naming::cpp_enumerator(v), naming::enum_value_c(v));
        }
        let _ = writeln!(o, "        default:\n            break;\n        }}\n        return static_cast<{c}>(0);\n    }}\n}};");
        let oc = abi::optional(&Ty::Enum(e.clone()));
        let _ = writeln!(o, "template<> struct Out<{oc}> {{\n    static {oc} from(const std::optional<{cpp}>& value) {{ return value ? {oc} {{ true, Out<{c}>::from(*value) }} : {oc} {{ false, {{ }} }}; }}\n    static {oc} from({cpp} value) {{ return {{ true, Out<{c}>::from(value) }}; }}\n}};\n");
    }

    // Arrays declared by this group.
    for e in &d.arrays {
        let a = abi::array(e);
        let item = match e.inner() {
            Ty::Interface(n) => format!("{}*", abi::handle(n)),
            Ty::Enum(n) => abi::enum_c(n),
            x => abi::c_out(x),
        };
        let _ = writeln!(o, "template<> struct Out<{a}> : ArrayOut<{a}, {item}> {{ }};");
    }
    if !d.arrays.is_empty() {
        let _ = writeln!(o);
    }

    // Callback adapters.
    for c in &d.callbacks {
        o.push_str(&adapters::callback_adapter(m, c));
    }
    for c in &d.callback_interfaces {
        o.push_str(&adapters::callback_interface_adapter(m, c));
    }

    o.push_str(adapters::idl_forms(g, info.name));

    // Conversions: declarations first (dictionaries and unions refer to each other).
    for n in &d.dicts_in {
        if is_aggregate_dictionary(m, n) {
            let _ = writeln!(o, "margen_status dictFromC(const {}* in, std::optional<{}>& out);", abi::dict(n), m.cpp_dictionary(n));
        } else {
            let _ = writeln!(o, "margen_status dictFromC(const {}* in, {}& out);", abi::dict(n), m.cpp_dictionary(n));
        }
    }
    for u in &d.unions_in {
        let _ = writeln!(o, "template<typename V> margen_status unionFromC(const {}& in, std::optional<V>& out);", abi::union_c(u));
    }
    let _ = writeln!(o);
    for u in &d.unions_in {
        emit_union_in(&mut o, m, u);
    }
    for n in &d.dicts_in {
        emit_dict_in(&mut o, m, n);
    }
    for u in &d.unions_out {
        emit_union_out(&mut o, m, u);
    }
    for n in &d.dicts_out {
        emit_dict_out(&mut o, m, n);
    }
    o.push_str(&adapters::overrides(g, info.name));
    let _ = writeln!(o, "}} // namespace margen::glue");
    o
}

fn emit_union_in(o: &mut String, m: &Model, u: &types::Union) {
    let c = abi::union_c(u);
    let _ = writeln!(o, "template<typename V> margen_status unionFromC(const {c}& in, std::optional<V>& out)\n{{\n    switch (in.tag) {{");
    for (i, mbr) in u.members.iter().enumerate() {
        let mut conv = Conv::new(m);
        let field = format!("in.value.{}", abi::union_field(mbr));
        let e = conv.value(mbr, &field, false, false, "union member");
        let _ = writeln!(o, "    case {}: {{", abi::union_tag_value(u, mbr));
        for l in conv.out {
            let _ = writeln!(o, "        {l}");
        }
        let _ = writeln!(o, "        out.emplace(WTF::InPlaceIndex<{i}>, {e});\n        return MARGEN_OK;\n    }}");
    }
    let _ = writeln!(o, "    default:\n        break;\n    }}\n    return typeError(\"invalid union tag\");\n}}\n");
}

fn emit_dict_in(o: &mut String, m: &Model, n: &str) {
    let c = abi::dict(n);
    let cpp = m.cpp_dictionary(n);
    let aggregate = is_aggregate_dictionary(m, n);
    let out_type = if aggregate { format!("std::optional<{cpp}>") } else { cpp.clone() };
    let _ = writeln!(o, "inline margen_status dictFromC(const {c}* in, {out_type}& out)\n{{\n    {c} c;\n    {c}_default(&c);\n    if (in) {{\n        if (in->struct_size < sizeof(size_t))\n            return typeError(\"{n}.struct_size is not set\");\n        std::memcpy(&c, in, std::min(in->struct_size, sizeof(c)));\n        c.struct_size = sizeof(c);\n    }}");
    let mut tmp = 0;
    let mut has_context = false;
    let fields = emit_c::dict_fields(m, n);
    if aggregate {
        // The `Ref<T>` members are converted first and the struct is created from them; the other members start out
        // value-initialised and are assigned below. Positional initialisers follow the C++ declaration order: one for
        // the base dictionary, then every member the struct declares.
        let mut conv = Conv::starting_at(m, tmp);
        let mut refs = BTreeMap::new();
        for (_, cname, _, f) in fields.iter().filter(|x| is_reference_member(&x.3)) {
            let e = conv.value(&f.ty, &format!("c.{cname}"), false, false, &format!("{n}.{}", f.idl_name));
            refs.insert(f.cpp_name.clone(), e);
        }
        tmp = conv.tmp;
        for l in conv.out {
            let _ = writeln!(o, "    {l}");
        }
        let d = &m.dictionaries[n];
        let mut inits: Vec<String> = Vec::new();
        if d.parent.is_some() {
            inits.push("{ }".into());
        }
        for (dm, _) in &d.members {
            if dm.ext.get("Conditional").is_some_and(|c| m.conditional_unmet(c).is_some()) {
                continue;
            }
            let cpp_name = dm.ext.get("ImplementedAs").unwrap_or(&dm.name);
            inits.push(refs.get(cpp_name).cloned().unwrap_or_else(|| "{ }".into()));
        }
        let _ = writeln!(o, "    out.emplace({cpp} {{ {} }});", inits.join(", "));
    }
    let target = if aggregate { "out->" } else { "out." };
    for (_, cname, _, f) in fields {
        if cname.starts_with("has_") && cname != f.c_name {
            continue;
        }
        if aggregate && is_reference_member(&f) {
            continue;
        }
        let flagged = !f.required && f.default.is_none() && f.ty.is_plain();
        let absent_allowed = !f.required && f.default.is_none();
        let src = format!("c.{cname}");
        let what = format!("{n}.{}", f.idl_name);
        let mut conv = Conv::starting_at(m, tmp);
        if matches!(f.ty.inner(), Ty::Callback(_)) && !has_context {
            // Callbacks in a dictionary are not tied to a document (the dictionary has none to give).
            let _ = writeln!(o, "    WebCore::ScriptExecutionContext* context = nullptr;");
            has_context = true;
        }
        let (guard, expr) = match &f.ty {
            _ if flagged => (Some(format!("c.has_{cname}")), conv.value(&f.ty, &src, false, false, &what)),
            Ty::Str { .. } if absent_allowed => (Some(format!("{src}.data")), conv.value(&f.ty, &src, false, false, &what)),
            Ty::Nullable(x) if matches!(**x, Ty::Str { .. }) && absent_allowed => (Some(format!("{src}.data")), conv.value(&f.ty, &src, false, false, &what)),
            Ty::Interface(_) | Ty::CallbackInterface(_) if absent_allowed => (Some(src.clone()), conv.value(&f.ty, &src, false, false, &what)),
            Ty::Nullable(x) if matches!(**x, Ty::Interface(_) | Ty::CallbackInterface(_)) => (Some(src.clone()), conv.value(x, &src, false, false, &what)),
            Ty::Dictionary(_) => (Some(src.clone()), conv.value(&f.ty, &src, false, false, &what)),
            Ty::Union(_) if absent_allowed => (Some(src.clone()), conv.value(&f.ty, &format!("(*{src})"), false, false, &what)),
            Ty::Sequence(_) if absent_allowed => (Some(format!("({src}.items || {src}.len)")), conv.value(&f.ty, &src, false, false, &what)),
            Ty::Callback(_) if absent_allowed => (Some(format!("{src}.invoke")), conv.value(&f.ty, &src, false, false, &what)),
            Ty::Callback(_) => (None, conv.value(&f.ty, &src, false, false, &what)),
            _ => (None, conv.value(&f.ty, &src, false, false, &what)),
        };
        tmp = conv.tmp;
        let indent = if guard.is_some() { "        " } else { "    " };
        if let Some(g) = &guard {
            let _ = writeln!(o, "    if ({g}) {{");
        }
        for l in conv.out {
            let _ = writeln!(o, "{indent}{l}");
        }
        let _ = writeln!(o, "{indent}assignMember({target}{}, {expr});", f.cpp_name);
        if f.null_is_not_absent() {
            let _ = writeln!(o, "    }} else if (c.has_{cname})\n        {target}{}.emplace(nullptr);", f.cpp_name);
        } else if guard.is_some() {
            let _ = writeln!(o, "    }}");
        }
    }
    let _ = writeln!(o, "    return MARGEN_OK;\n}}\n");
}

/// Does the C++ struct of dictionary `n` lack a default constructor? WebCore declares a required object member as `Ref<T>`
/// (`StaticRange::Init`, `FormDataEvent::Init`), so such a dictionary is created with those members first.
fn is_aggregate_dictionary(m: &Model, n: &str) -> bool {
    let (fields, _) = types::dictionary_fields(m, n);
    fields.iter().any(is_reference_member)
}

fn is_reference_member(f: &types::Field) -> bool {
    f.required && matches!(f.ty, Ty::Interface(_))
}

/// The arguments of `std::optional<Variant>::emplace` that build a union argument's WebIDL default, or `None` if the
/// default is not one of the members (then WebCore takes an optional and applies the default itself).
fn union_default(m: &Model, u: &types::Union, d: &Value) -> Option<String> {
    let index = |pred: &dyn Fn(&Ty) -> bool| u.members.iter().position(|x| pred(x.inner()));
    let _ = m;
    match d {
        Value::EmptyDict => index(&|x| matches!(x, Ty::Dictionary(_))).map(|i| format!("WTF::InPlaceIndex<{i}>")),
        Value::Bool(b) => index(&|x| matches!(x, Ty::Bool)).map(|i| format!("WTF::InPlaceIndex<{i}>, {b}")),
        Value::Int(n) => index(&|x| matches!(x, Ty::Int(_) | Ty::Float { .. })).map(|i| format!("WTF::InPlaceIndex<{i}>, {n}")),
        Value::Float(n) => index(&|x| matches!(x, Ty::Float { .. })).map(|i| format!("WTF::InPlaceIndex<{i}>, {n:?}")),
        Value::Str(text) => index(&|x| matches!(x, Ty::Str { .. })).map(|i| format!("WTF::InPlaceIndex<{i}>, WTF::String::fromUTF8({})", cpp_string_literal(text))),
        Value::EmptySeq => index(&|x| matches!(x, Ty::Sequence(_))).map(|i| format!("WTF::InPlaceIndex<{i}>")),
        Value::Null | Value::Ident(_) => None,
    }
}

/// `text` as a C++ string literal.
fn cpp_string_literal(text: &str) -> String {
    let mut o = String::from("\"");
    for ch in text.chars() {
        match ch {
            '"' => o.push_str("\\\""),
            '\\' => o.push_str("\\\\"),
            c if c.is_ascii() && !c.is_ascii_control() => o.push(c),
            c => {
                let mut buf = [0u8; 4];
                for b in c.encode_utf8(&mut buf).bytes() {
                    o.push_str(&format!("\\x{b:02x}\"\""));
                }
            }
        }
    }
    o.push('"');
    o
}

/// The C++ condition that selects a union member for a returned value of C++ type `X`.
fn member_test(m: &Model, t: &Ty) -> String {
    match t {
        Ty::Bool => "std::is_same_v<X, bool>".into(),
        Ty::Int(_) | Ty::Float { .. } => "(std::is_arithmetic_v<X> && !std::is_same_v<X, bool>)".into(),
        Ty::Str { .. } => "IsStringLike<X>".into(),
        Ty::Interface(n) => format!("PointsTo<X, {}>", m.cpp_class(n)),
        Ty::Enum(e) => format!("std::is_same_v<X, {}>", m.cpp_enum(e)),
        _ => "false".into(),
    }
}

fn emit_union_out(o: &mut String, m: &Model, u: &types::Union) {
    let r = abi::union_result(u);
    let up = u.name.to_uppercase();
    let _ = writeln!(o, "template<> struct Out<{r}> {{\n    template<typename V> static {r} from(const V& value)\n    {{\n        {r} result {{ }};\n        result.tag = MARGEN_{up}_NONE;\n        if constexpr (IsStdOptional<V>::value) {{\n            if (!value)\n                return result;\n            return from(*value);\n        }} else if constexpr (HasIDLForm<V>)\n            return from(static_cast<typename IDLForm<V>::Type>(value));\n        else {{\n            WTF::visit([&](const auto& item) {{\n                using X = std::remove_cvref_t<decltype(item)>;");
    let mut first = true;
    for mbr in &u.members {
        let kw = if first { "if constexpr" } else { "else if constexpr" };
        first = false;
        let _ = writeln!(o, "                {kw} ({}) {{\n                    result.tag = {};\n                    result.value.{} = Out<{}>::from(item);\n                }}", member_test(m, mbr), abi::union_tag_value(u, mbr), abi::union_field(mbr), abi::c_out(mbr));
    }
    // A member the C union leaves out (outside the bound API set) is reported at run time: the tag stays NONE.
    let _ = writeln!(o, "                else\n                    notBound();\n            }}, value);\n            return result;\n        }}\n    }}\n}};\n");
}

fn emit_dict_out(o: &mut String, m: &Model, n: &str) {
    let r = abi::dict_result(n);
    let _ = writeln!(o, "template<> struct Out<{r}> {{\n    template<typename D> static {r} from(const std::optional<D>& value) {{ return value ? from(*value) : {r} {{ }}; }}\n    template<typename D> static {r} from(const D& value)\n    {{\n        {r} result {{ }};");
    for (t, cname, f) in emit_c::dict_result_fields(m, n) {
        let _ = writeln!(o, "        result.{cname} = Out<{t}>::from(value.{});", f.cpp_name);
    }
    let _ = writeln!(o, "        return result;\n    }}\n}};\n");
}

/// C statements releasing what a returned C value of type `t` (`c_ty`) at `expr` owns.
fn clear_stmt(t: &Ty, expr: &str) -> Option<String> {
    match t {
        Ty::Nullable(x) if x.is_plain() => None,
        Ty::Nullable(x) => clear_stmt(x, expr),
        x if x.is_plain() => None,
        Ty::Str { .. } => Some(format!("margen_string_free({expr});")),
        Ty::Interface(n) => Some(format!("{}_release({expr});", abi::handle(n))),
        Ty::Sequence(e) => Some(format!("{}_free({expr});", abi::array(e))),
        Ty::Union(u) => Some(format!("{}_clear(&{expr});", abi::union_result(u))),
        Ty::Dictionary(d) => Some(format!("{}_clear(&{expr});", abi::dict_result(d))),
        _ => None,
    }
}

fn c_default_expr(t: &Ty, v: &Value) -> Option<String> {
    if let Some(lit) = abi::c_default(t, v) {
        return Some(lit);
    }
    match (t.inner(), v) {
        (Ty::Str { .. }, Value::Str(s)) => Some(format!("margen_str {{ \"{}\", {} }}", s.replace('\\', "\\\\").replace('"', "\\\""), s.len())),
        _ => None,
    }
}

/// The group's `.cpp`: the exported C functions.
pub fn group_source(m: &Model, plan: &Plan, decls: &Decls, g: Group) -> String {
    let d = &decls.groups[&g];
    let info = groups::info(g);
    let mut o = String::new();
    let _ = writeln!(o, "/*\n * Margen web API C ABI: {}.\n *\n * The C functions of the `{}` group, exported by the `{}` crate. {}\n * SPDX-License-Identifier: LGPL-2.1-or-later\n */\n", info.title, info.name, info.crate_name, emit_c::BANNER);
    let _ = writeln!(o, "#include \"config.h\"\n#include \"glue/{}.h\"\n\nusing namespace margen::glue;\n\nextern \"C\" {{\n", info.name);

    // Handles.
    for h in &d.handles {
        let c = abi::handle(h);
        let _ = writeln!(o, "MARGEN_API void {c}_release({c}* self)\n{{\n    MARGEN_ON_DOCUMENT_THREAD({c}_release, self);\n    releaseHandle(self);\n}}\n");
        let _ = writeln!(o, "MARGEN_API {c}* {c}_retain({c}* self)\n{{\n    MARGEN_ON_DOCUMENT_THREAD({c}_retain, self);\n    return retainHandle(self);\n}}\n");
        let _ = writeln!(o, "MARGEN_API void {c}_release_later({c}* self)\n{{\n    margen_release_later(self, releaseUntyped<{c}>);\n}}\n");
        let root = m.root_of(h);
        if root != *h && adapters::has_downcast(h) {
            let rc = abi::handle(&root);
            let _ = writeln!(
                o,
                "MARGEN_API {c}* {c}_downcast({rc}* object)\n{{\n    MARGEN_ON_DOCUMENT_THREAD({c}_downcast, object);\n    if (!object)\n        return nullptr;\n    auto& root = fromHandle<{rc}>(object);"
            );
            // Check each step down from the root, so every static_cast below is to a class the object really has.
            let mut chain: Vec<String> = m.ancestors(h).into_iter().rev().collect();
            chain.push(h.clone());
            let mut prev = m.cpp_class(&root);
            for step in chain.iter().skip(1) {
                let cls = m.cpp_class(step);
                let x = if prev == m.cpp_class(&root) { "root".to_string() } else { format!("static_cast<const {prev}&>(root)") };
                let check = match adapters::type_check(&cls) {
                    Some(c) => c.replace("{x}", &x),
                    None => format!("WTF::is<{cls}>({x})"),
                };
                let _ = writeln!(o, "    if (!({check}))\n        return nullptr;");
                prev = cls;
            }
            let _ = writeln!(o, "    return borrowHandle<{c}>(static_cast<const {}&>(root));\n}}\n", m.cpp_class(h));
        }
    }
    for c in &d.callback_interfaces {
        o.push_str(&adapters::callback_interface_new(m, c));
    }

    // Arrays.
    for e in &d.arrays {
        let a = abi::array(e);
        let stmt = clear_stmt(e, "array.items[i]");
        let _ = writeln!(o, "MARGEN_API void {a}_free({a} array)\n{{");
        if stmt.as_deref().is_some_and(|s| !s.starts_with("margen_string_free")) {
            // The items are handles or nested results: releasing them is a call like any other.
            let _ = writeln!(o, "    MARGEN_ON_DOCUMENT_THREAD({a}_free, array);");
        }
        if let Some(s) = stmt {
            let _ = writeln!(o, "    for (size_t i = 0; i < array.len; ++i)\n        {s}");
        }
        let _ = writeln!(o, "    std::free(array.items);\n}}\n");
    }

    // Dictionaries.
    for n in &d.dicts_in {
        let c = abi::dict(n);
        let _ = writeln!(o, "MARGEN_API void {c}_default({c}* out)\n{{\n    if (!out)\n        return;\n    std::memset(out, 0, sizeof(*out));\n    out->struct_size = sizeof(*out);");
        for (_, cname, _, f) in emit_c::dict_fields(m, n) {
            if cname != f.c_name {
                continue;
            }
            if let Some(v) = &f.default {
                match &f.ty {
                    Ty::Union(u) => {
                        if let Some((mbr, lit)) = u.members.iter().find_map(|mb| c_default_expr(mb, v).map(|l| (mb, l))) {
                            let _ = writeln!(
                                o,
                                "    out->{cname}.tag = {};\n    out->{cname}.value.{} = {lit};",
                                abi::union_tag_value(u, mbr),
                                abi::union_field(mbr)
                            );
                        }
                    }
                    t => {
                        if let Some(lit) = c_default_expr(t, v) {
                            let _ = writeln!(o, "    out->{cname} = {lit};");
                        }
                    }
                }
            }
        }
        let _ = writeln!(o, "}}\n");
    }
    // Releasing handles is a call like any other, so a clear function that releases any is handed to the document thread
    // whole; one that frees only strings runs where it is called (a string is plain memory).
    let hand_over = |o: &mut String, name: &str, stmts: &[String]| {
        if stmts.iter().any(|s| !s.starts_with("margen_string_free")) {
            let _ = writeln!(o, "    MARGEN_ON_DOCUMENT_THREAD({name}, value);");
        }
    };
    for n in &d.dicts_out {
        let r = abi::dict_result(n);
        let mut stmts = Vec::new();
        for (_, cname, f) in emit_c::dict_result_fields(m, n) {
            let optional = !f.required && f.default.is_none() && f.ty.is_plain();
            if optional {
                continue;
            }
            if let Some(s) = clear_stmt(&f.ty, &format!("value->{cname}")) {
                stmts.push(s);
            }
        }
        let _ = writeln!(o, "MARGEN_API void {r}_clear({r}* value)\n{{");
        hand_over(&mut o, &format!("{r}_clear"), &stmts);
        let _ = writeln!(o, "    if (!value)\n        return;");
        for s in &stmts {
            let _ = writeln!(o, "    {s}");
        }
        let _ = writeln!(o, "    std::memset(value, 0, sizeof(*value));\n}}\n");
    }
    for u in &d.unions_out {
        let r = abi::union_result(u);
        let stmts: Vec<String> = u.members.iter().filter_map(|mbr| clear_stmt(mbr, &format!("value->value.{}", abi::union_field(mbr)))).collect();
        let _ = writeln!(o, "MARGEN_API void {r}_clear({r}* value)\n{{");
        hand_over(&mut o, &format!("{r}_clear"), &stmts);
        let _ = writeln!(o, "    if (!value)\n        return;\n    switch (value->tag) {{");
        for mbr in &u.members {
            if let Some(s) = clear_stmt(mbr, &format!("value->value.{}", abi::union_field(mbr))) {
                let _ = writeln!(o, "    case {}:\n        {s}\n        break;", abi::union_tag_value(u, mbr));
            }
        }
        let _ = writeln!(
            o,
            "    default:\n        break;\n    }}\n    std::memset(value, 0, sizeof(*value));\n    value->tag = MARGEN_{}_NONE;\n}}\n",
            u.name.to_uppercase()
        );
    }

    // Functions.
    for i in &d.functions {
        o.push_str(&function_body(m, &plan.functions[*i]));
        o.push('\n');
    }
    let _ = writeln!(o, "}} // extern \"C\"");
    let _ = InterfaceKind::Interface;
    o
}

pub fn all_glue(m: &Model, plan: &Plan, decls: &Decls, engine: &Engine) -> Vec<(String, String)> {
    let mut out = vec![
        ("glue/MargenGlue.h".to_string(), include_str!("../runtime/MargenGlue.h").to_string()),
        ("glue/runtime.cpp".to_string(), include_str!("../runtime/runtime.cpp").to_string()),
    ];
    for g in groups::all().skip(1) {
        let name = groups::info(g).name;
        out.push((format!("glue/glue/{name}.h"), group_header(m, plan, decls, engine, g)));
        out.push((format!("glue/{name}.cpp"), group_source(m, plan, decls, g)));
    }
    out
}
