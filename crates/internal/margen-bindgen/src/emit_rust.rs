//! The Rust wrappers: for every group, `rust/<group>.rs` with an `ffi` module (the C declarations) and safe wrappers
//! (docs/BINDINGS.md, section 20). Cross-group names resolve through `super::<group>`, so the modules of one tree must
//! be siblings (`runtime`, `dom`, `html`, ...).

use crate::abi;
use crate::decls::{self, Decls};
use crate::emit_c;
use crate::groups::{self, Group};
use crate::idl::Value;
use crate::model::Model;
use crate::naming;
use crate::plan::{FnKind, Function, Plan};
use crate::types::{self, IntKind, Ty, Union};
use std::collections::BTreeSet;
use std::fmt::Write;

fn rty(name: &str) -> String {
    naming::rust_type(name)
}

fn union_rust(u: &Union) -> String {
    naming::rust_type(&u.name.split('_').map(naming::wk_ucfirst).collect::<String>())
}

fn variant_name(t: &Ty) -> String {
    match t {
        Ty::Bool => "Bool".into(),
        Ty::Int(k) => naming::wk_ucfirst(k.rust()),
        Ty::Float { double: true, .. } => "F64".into(),
        Ty::Float { double: false, .. } => "F32".into(),
        Ty::Str { .. } => "String".into(),
        Ty::Sequence(e) => format!("{}Sequence", variant_name(e)),
        Ty::Interface(n) | Ty::CallbackInterface(n) | Ty::Dictionary(n) | Ty::Enum(n) | Ty::Callback(n) => rty(n),
        Ty::Union(u) => union_rust(u),
        Ty::Nullable(x) => format!("Nullable{}", variant_name(x)),
        Ty::Undefined => "Undefined".into(),
    }
}

fn int_rust(k: IntKind) -> &'static str {
    k.rust()
}

fn scalar_rust(t: &Ty) -> String {
    match t {
        Ty::Bool => "bool".into(),
        Ty::Int(k) => int_rust(*k).into(),
        Ty::Float { double: true, .. } => "f64".into(),
        Ty::Float { double: false, .. } => "f32".into(),
        Ty::Enum(e) => rty(e),
        _ => unreachable!("not a scalar {t}"),
    }
}

/// A type spelled inside an `ffi` module, as seen from outside it: `*mut margen_node` becomes `*mut ffi::margen_node`;
/// Rust primitives stay as they are.
fn ffi_path(t: &str) -> String {
    if let Some(rest) = t.strip_prefix("*mut ") {
        return format!("*mut {}", ffi_path(rest));
    }
    if let Some(rest) = t.strip_prefix("*const ") {
        return format!("*const {}", ffi_path(rest));
    }
    match t {
        "bool" | "i8" | "u8" | "i16" | "u16" | "i32" | "u32" | "i64" | "u64" | "f32" | "f64" | "usize" => t.to_string(),
        _ => format!("ffi::{t}"),
    }
}

/// The ffi spelling of a C type (inside the `ffi` modules).
fn ffi_scalar(t: &Ty) -> String {
    match t {
        Ty::Bool => "bool".into(),
        Ty::Int(k) => int_rust(*k).into(),
        Ty::Float { double: true, .. } => "f64".into(),
        Ty::Float { double: false, .. } => "f32".into(),
        Ty::Enum(e) => abi::enum_c(e),
        _ => unreachable!(),
    }
}

fn ffi_in(t: &Ty, omittable: bool) -> String {
    match t {
        Ty::Nullable(inner) => match &**inner {
            x if x.is_plain() => abi::optional(x),
            Ty::Dictionary(d) => format!("*const {}", abi::dict(d)),
            Ty::Union(u) => format!("*const {}", abi::union_c(u)),
            x => ffi_in(x, false),
        },
        x if omittable && x.is_plain() => abi::optional(x),
        Ty::Union(u) if omittable => format!("*const {}", abi::union_c(u)),
        x if x.is_plain() => ffi_scalar(x),
        Ty::Str { .. } => "margen_str".into(),
        Ty::Interface(n) | Ty::CallbackInterface(n) => format!("*mut {}", abi::handle(n)),
        Ty::Dictionary(d) => format!("*const {}", abi::dict(d)),
        Ty::Callback(c) => abi::callback(c),
        Ty::Sequence(e) => abi::slice(e),
        Ty::Union(u) => abi::union_c(u),
        _ => unreachable!(),
    }
}

fn ffi_out(t: &Ty) -> String {
    match t {
        Ty::Nullable(inner) => match &**inner {
            x if x.is_plain() => abi::optional(x),
            x => ffi_out(x),
        },
        x if x.is_plain() => ffi_scalar(x),
        Ty::Str { .. } => "margen_string".into(),
        Ty::Interface(n) => format!("*mut {}", abi::handle(n)),
        Ty::Sequence(e) => abi::array(e),
        Ty::Dictionary(d) => abi::dict_result(d),
        Ty::Union(u) => abi::union_result(u),
        _ => unreachable!(),
    }
}

fn ffi_borrowed(t: &Ty) -> String {
    match t {
        Ty::Nullable(inner) if inner.is_plain() => abi::optional(inner),
        Ty::Nullable(inner) => ffi_borrowed(inner),
        x if x.is_plain() => ffi_scalar(x),
        Ty::Str { .. } => "margen_str".into(),
        Ty::Interface(n) => format!("*mut {}", abi::handle(n)),
        Ty::Sequence(e) => abi::slice(e),
        _ => unreachable!(),
    }
}

fn slice_item_ffi(e: &Ty) -> String {
    match e.inner() {
        Ty::Interface(n) => format!("*mut {}", abi::handle(n)),
        Ty::Dictionary(n) => abi::dict(n),
        Ty::Union(u) => abi::union_c(u),
        Ty::Enum(n) => abi::enum_c(n),
        x => ffi_in(x, false),
    }
}

fn array_item_ffi(e: &Ty) -> String {
    match e.inner() {
        Ty::Interface(n) => format!("*mut {}", abi::handle(n)),
        Ty::Enum(n) => abi::enum_c(n),
        x => ffi_out(x),
    }
}

/// The Rust type of a callback argument as the closure sees it.
fn cb_arg_rust(t: &Ty) -> String {
    match t {
        Ty::Nullable(x) if x.is_plain() => format!("Option<{}>", scalar_rust(x)),
        Ty::Nullable(x) => match &**x {
            Ty::Interface(n) => format!("Option<&{}>", rty(n)),
            Ty::Str { .. } => "Option<&str>".into(),
            other => cb_arg_rust(other),
        },
        x if x.is_plain() => scalar_rust(x),
        Ty::Str { .. } => "&str".into(),
        Ty::Interface(n) => format!("&{}", rty(n)),
        Ty::Sequence(e) => match e.inner() {
            Ty::Interface(n) => format!("&[{}]", rty(n)),
            Ty::Str { .. } => "&[String]".into(),
            x => format!("&[{}]", scalar_rust(x)),
        },
        _ => unreachable!(),
    }
}

/// Statements in a trampoline that turn the C argument `c` into the closure argument; returns the expression.
fn cb_arg_conv(t: &Ty, c: &str, pre: &mut Vec<String>) -> String {
    match t {
        Ty::Nullable(x) if x.is_plain() => match &**x {
            Ty::Enum(e) => format!("if {c}.has_value {{ Some({}::from_c({c}.value)) }} else {{ None }}", rty(e)),
            _ => format!("if {c}.has_value {{ Some({c}.value) }} else {{ None }}"),
        },
        Ty::Nullable(x) => match &**x {
            Ty::Interface(n) => {
                pre.push(format!("let {c}_h = core::mem::ManuallyDrop::new(core::ptr::NonNull::new({c}).map({}));", rty(n)));
                format!("{c}_h.as_ref()")
            }
            Ty::Str { .. } => {
                pre.push(format!("let {c}_s = borrowed_str({c});"));
                format!("{c}_s.as_deref()")
            }
            other => cb_arg_conv(other, c, pre),
        },
        Ty::Enum(e) => format!("{}::from_c({c})", rty(e)),
        x if x.is_plain() => c.to_string(),
        Ty::Str { .. } => {
            pre.push(format!("let {c}_s = borrowed_str({c}).unwrap_or_default();"));
            format!("&{c}_s")
        }
        Ty::Interface(n) => {
            pre.push(format!("let {c}_h = core::mem::ManuallyDrop::new({}(core::ptr::NonNull::new({c}).expect(\"null handle\")));", rty(n)));
            format!("&*{c}_h")
        }
        Ty::Sequence(e) => match e.inner() {
            Ty::Interface(n) => format!("if {c}.items.is_null() {{ &[] }} else {{ core::slice::from_raw_parts({c}.items as *const {}, {c}.len) }}", rty(n)),
            Ty::Str { .. } => {
                pre.push(format!("let {c}_v: Vec<String> = (0..{c}.len).map(|i| borrowed_str(*{c}.items.add(i)).unwrap_or_default()).collect();"));
                format!("&{c}_v")
            }
            Ty::Enum(en) => {
                pre.push(format!("let {c}_v: Vec<{}> = (0..{c}.len).map(|i| {}::from_c(*{c}.items.add(i))).collect();", rty(en), rty(en)));
                format!("&{c}_v")
            }
            _ => format!("if {c}.items.is_null() {{ &[] }} else {{ core::slice::from_raw_parts({c}.items, {c}.len) }}"),
        },
        _ => unreachable!(),
    }
}

/// The Rust type of a parameter.
fn rust_in(m: &Model, t: &Ty, omittable: bool) -> String {
    let _ = m;
    match t {
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => format!("Option<{}>", scalar_rust(p)),
            Ty::Str { .. } => "Option<&str>".into(),
            Ty::Interface(n) | Ty::CallbackInterface(n) => format!("Option<&{}>", rty(n)),
            Ty::Dictionary(d) => format!("Option<&{}>", rty(d)),
            Ty::Union(u) => format!("Option<&{}>", union_rust(u)),
            Ty::Callback(c) => format!("Option<Box<dyn {}>>", callback_fn_trait(m, c)),
            Ty::Sequence(e) => format!("Option<&[{}]>", elem_in(e)),
            other => rust_in(m, other, omittable),
        },
        p if p.is_plain() && omittable => format!("Option<{}>", scalar_rust(p)),
        p if p.is_plain() => scalar_rust(p),
        Ty::Str { .. } if omittable => "Option<&str>".into(),
        Ty::Str { .. } => "&str".into(),
        Ty::Interface(n) | Ty::CallbackInterface(n) if omittable => format!("Option<&{}>", rty(n)),
        Ty::Interface(n) | Ty::CallbackInterface(n) => format!("&{}", rty(n)),
        Ty::Dictionary(d) if omittable => format!("Option<&{}>", rty(d)),
        Ty::Dictionary(d) => format!("&{}", rty(d)),
        Ty::Union(u) if omittable => format!("Option<&{}>", union_rust(u)),
        Ty::Union(u) => format!("&{}", union_rust(u)),
        Ty::Callback(c) => format!("impl {} + Send + 'static", callback_fn_trait(m, c)),
        Ty::Sequence(e) => format!("&[{}]", elem_in(e)),
        Ty::Undefined => "()".into(),
        _ => unreachable!(),
    }
}

fn elem_in(e: &Ty) -> String {
    match e {
        Ty::Nullable(x) if matches!(**x, Ty::Interface(_)) => {
            let Ty::Interface(n) = &**x else { unreachable!() };
            format!("Option<&{}>", rty(n))
        }
        Ty::Interface(n) => format!("&{}", rty(n)),
        Ty::Str { .. } => "&str".into(),
        Ty::Dictionary(d) => rty(d),
        Ty::Union(u) => union_rust(u),
        p if p.is_plain() => scalar_rust(p),
        _ => unreachable!("sequence element {e}"),
    }
}

fn callback_fn_trait(m: &Model, c: &str) -> String {
    let args: Vec<String> = m.callbacks[c].args.iter().filter_map(|a| types::resolve(m, &a.ty, &a.ext, false).ok()).map(|t| cb_arg_rust(&t)).collect();
    let ret = match types::resolve(m, &m.callbacks[c].ret, &Default::default(), true) {
        Ok(Ty::Undefined) | Err(_) => String::new(),
        Ok(t) => format!(" -> {}", scalar_rust(&t)),
    };
    format!("Fn({}){ret}", args.join(", "))
}

/// Statements converting a Rust parameter to its C form; returns the C expression.
fn to_c(m: &Model, t: &Ty, v: &str, omittable: bool, pre: &mut Vec<String>, n: &mut usize) -> String {
    *n += 1;
    let id = *n;
    match t {
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => opt_scalar(p, v),
            Ty::Str { .. } => format!("opt_str_arg({v})"),
            Ty::Interface(_) | Ty::CallbackInterface(_) => format!("{v}.map_or(core::ptr::null_mut(), |x| x.as_raw())"),
            Ty::Dictionary(_) => {
                pre.push(format!("let d{id} = {v}.map(|d| d.to_c(&mut arena));"));
                format!("d{id}.as_ref().map_or(core::ptr::null(), |p| p as *const _)")
            }
            Ty::Union(_) => {
                pre.push(format!("let u{id} = {v}.map(|u| u.to_c(&mut arena));"));
                format!("u{id}.as_ref().map_or(core::ptr::null(), |p| p as *const _)")
            }
            Ty::Callback(c) => callback_to_c(m, c, v, true, pre, id),
            Ty::Sequence(e) => {
                pre.push(format!("let s{id}: Vec<_> = {v}.unwrap_or(&[]).iter().map(|x| {}).collect();", elem_to_c(e, "x")));
                format!("ffi::{} {{ items: if {v}.is_some() {{ s{id}.as_ptr() }} else {{ core::ptr::null() }}, len: s{id}.len() }}", abi::slice(e))
            }
            other => to_c(m, other, v, omittable, pre, n),
        },
        p if p.is_plain() && omittable => opt_scalar(p, v),
        Ty::Enum(_) => format!("{v}.to_c()"),
        p if p.is_plain() => v.to_string(),
        Ty::Str { .. } if omittable => format!("opt_str_arg({v})"),
        Ty::Str { .. } => format!("str_arg({v})"),
        Ty::Interface(_) | Ty::CallbackInterface(_) if omittable => format!("{v}.map_or(core::ptr::null_mut(), |x| x.as_raw())"),
        Ty::Interface(_) | Ty::CallbackInterface(_) => format!("{v}.as_raw()"),
        Ty::Dictionary(_) if omittable => {
            pre.push(format!("let d{id} = {v}.map(|d| d.to_c(&mut arena));"));
            format!("d{id}.as_ref().map_or(core::ptr::null(), |p| p as *const _)")
        }
        Ty::Dictionary(_) => {
            pre.push(format!("let d{id} = {v}.to_c(&mut arena);"));
            format!("&d{id} as *const _")
        }
        Ty::Union(_) if omittable => {
            pre.push(format!("let u{id} = {v}.map(|u| u.to_c(&mut arena));"));
            format!("u{id}.as_ref().map_or(core::ptr::null(), |p| p as *const _)")
        }
        Ty::Union(_) => format!("{v}.to_c(&mut arena)"),
        Ty::Callback(c) => callback_to_c(m, c, v, false, pre, id),
        Ty::Sequence(e) => {
            pre.push(format!("let s{id}: Vec<_> = {v}.iter().map(|x| {}).collect();", elem_to_c(e, "x")));
            format!("ffi::{} {{ items: s{id}.as_ptr(), len: s{id}.len() }}", abi::slice(e))
        }
        _ => unreachable!(),
    }
}

fn opt_scalar(p: &Ty, v: &str) -> String {
    let o = abi::optional(p);
    match p {
        Ty::Enum(_) => format!("match {v} {{ Some(x) => ffi::{o} {{ has_value: true, value: x.to_c() }}, None => ffi::{o} {{ has_value: false, value: 0 }} }}"),
        Ty::Bool => format!("match {v} {{ Some(x) => ffi::{o} {{ has_value: true, value: x }}, None => ffi::{o} {{ has_value: false, value: false }} }}"),
        _ => format!("match {v} {{ Some(x) => ffi::{o} {{ has_value: true, value: x }}, None => ffi::{o} {{ has_value: false, value: Default::default() }} }}"),
    }
}

fn elem_to_c(e: &Ty, x: &str) -> String {
    match e {
        Ty::Nullable(inner) if matches!(**inner, Ty::Interface(_)) => format!("{x}.map_or(core::ptr::null_mut(), |h| h.as_raw())"),
        Ty::Interface(_) => format!("{x}.as_raw()"),
        Ty::Str { .. } => format!("str_arg({x})"),
        Ty::Enum(_) => format!("{x}.to_c()"),
        Ty::Dictionary(_) | Ty::Union(_) => format!("{x}.to_c(&mut arena)"),
        _ => format!("*{x}"),
    }
}

fn callback_to_c(m: &Model, c: &str, v: &str, nullable: bool, pre: &mut Vec<String>, id: usize) -> String {
    let tr = callback_fn_trait(m, c);
    let cty = abi::callback(c);
    if nullable {
        pre.push(format!("let cb{id}: Option<Box<Box<dyn {tr}>>> = {v}.map(Box::new);"));
        format!("match cb{id} {{ Some(b) => ffi::{cty} {{ invoke: Some({cty}_trampoline), user_data: Box::into_raw(b) as *mut core::ffi::c_void, free_user_data: Some(free_boxed::<Box<dyn {tr}>>) }}, None => ffi::{cty} {{ invoke: None, user_data: core::ptr::null_mut(), free_user_data: None }} }}")
    } else {
        pre.push(format!("let cb{id}: Box<Box<dyn {tr}>> = Box::new(Box::new({v}));"));
        format!("ffi::{cty} {{ invoke: Some({cty}_trampoline), user_data: Box::into_raw(cb{id}) as *mut core::ffi::c_void, free_user_data: Some(free_boxed::<Box<dyn {tr}>>) }}")
    }
}

/// The Rust return type and the conversion from the C result `r`.
fn rust_out(t: &Ty) -> String {
    match t {
        Ty::Undefined => "()".into(),
        Ty::Nullable(x) => match &**x {
            p if p.is_plain() => format!("Option<{}>", scalar_rust(p)),
            Ty::Str { .. } => "Option<String>".into(),
            Ty::Interface(n) => format!("Option<{}>", rty(n)),
            Ty::Sequence(e) => format!("Option<Vec<{}>>", elem_out(e)),
            Ty::Union(u) => format!("Option<{}>", union_rust(u)),
            Ty::Dictionary(d) => format!("Option<{}>", rty(d)),
            other => rust_out(other),
        },
        p if p.is_plain() => scalar_rust(p),
        Ty::Str { .. } => "String".into(),
        Ty::Interface(n) => rty(n),
        Ty::Sequence(e) => format!("Vec<{}>", elem_out(e)),
        Ty::Dictionary(d) => rty(d),
        Ty::Union(u) => union_rust(u),
        _ => unreachable!(),
    }
}

fn elem_out(e: &Ty) -> String {
    match e {
        Ty::Nullable(x) if matches!(**x, Ty::Interface(_)) => {
            let Ty::Interface(n) = &**x else { unreachable!() };
            format!("Option<{}>", rty(n))
        }
        Ty::Interface(n) | Ty::Dictionary(n) => rty(n),
        Ty::Str { .. } => "String".into(),
        p if p.is_plain() => scalar_rust(p),
        _ => unreachable!("returned sequence of {e}"),
    }
}

fn from_c(t: &Ty, r: &str) -> String {
    match t {
        Ty::Undefined => "()".into(),
        Ty::Nullable(x) => match &**x {
            Ty::Enum(e) => format!("if {r}.has_value {{ Some({}::from_c({r}.value)) }} else {{ None }}", rty(e)),
            p if p.is_plain() => format!("if {r}.has_value {{ Some({r}.value) }} else {{ None }}"),
            Ty::Str { .. } => format!("take_string({r})"),
            Ty::Interface(n) => format!("{}::from_owned({r})", rty(n)),
            Ty::Sequence(e) => format!("if {r}.items.is_null() {{ None }} else {{ Some({}) }}", array_from_c(e, r)),
            Ty::Union(u) => format!("{}::take_result({r})", union_rust(u)),
            Ty::Dictionary(d) => format!("if {r}.{}.data.is_null() {{ None }} else {{ Some({}::take_result({r})) }}", naming::ffi_field(abi::null_mark(d)), rty(d)),
            other => from_c(other, r),
        },
        Ty::Enum(e) => format!("{}::from_c({r})", rty(e)),
        p if p.is_plain() => r.to_string(),
        Ty::Str { .. } => format!("take_string({r}).unwrap_or_default()"),
        Ty::Interface(n) => format!("{}::from_owned({r}).expect(\"the engine returned null for a non-nullable object\")", rty(n)),
        Ty::Sequence(e) => array_from_c(e, r),
        Ty::Dictionary(d) => format!("{}::take_result({r})", rty(d)),
        Ty::Union(u) => format!("{}::take_result({r}).expect(\"the engine returned null for a non-nullable union\")", union_rust(u)),
        _ => unreachable!(),
    }
}

fn array_from_c(e: &Ty, r: &str) -> String {
    let a = abi::array(e);
    match e.inner() {
        Ty::Str { .. } => format!("take_string_array({r})"),
        Ty::Interface(n) => {
            let wrap = if e.is_nullable() {
                format!("{}::from_borrowed(*{r}.items.add(i))", rty(n))
            } else {
                format!("{}::from_borrowed(*{r}.items.add(i)).expect(\"null item\")", rty(n))
            };
            format!("{{ let v: Vec<_> = (0..{r}.len).map(|i| {wrap}).collect(); ffi::{a}_free({r}); v }}")
        }
        Ty::Enum(en) => format!("{{ let v: Vec<_> = (0..{r}.len).map(|i| {}::from_c(*{r}.items.add(i))).collect(); ffi::{a}_free({r}); v }}", rty(en)),
        Ty::Dictionary(d) => format!("{{ let v: Vec<_> = (0..{r}.len).map(|i| {}::copy_result(&*{r}.items.add(i))).collect(); ffi::{a}_free({r}); v }}", rty(d)),
        _ => format!("take_array({r}.items, {r}.len, || ffi::{a}_free({r}))"),
    }
}

/// The Rust function name of a C function.
pub fn method_name(f: &Function) -> String {
    let p = crate::plan::prefix(&f.iface);
    let tail = f.c_name.strip_prefix(&format!("{p}_")).unwrap_or(&f.c_name);
    naming::rust_ident(tail)
}

/// How a wrapper function is written: as an inherent method of the interface's type (members exported by the interface's
/// own group), or as a method of an extension trait (members another group adds to it; Rust does not allow inherent methods
/// on a type from another crate, and each group can be exported by a different crate).
#[derive(Clone, Copy, PartialEq, Eq)]
enum FnMode {
    Inherent,
    TraitDecl,
    TraitImpl,
}

fn emit_function(o: &mut String, m: &Model, f: &Function, mode: FnMode) {
    let mut params: Vec<String> = Vec::new();
    let has_self = !f.is_static && f.kind != FnKind::Constructor;
    if has_self {
        params.push("&self".into());
    }
    if f.explicit_document {
        params.push("document: &Document".into());
    }
    let mut pre = Vec::new();
    let mut args = Vec::new();
    if f.explicit_document {
        args.push("document.as_raw()".to_string());
    }
    if has_self {
        args.push("self.as_raw()".to_string());
    }
    let mut n = 0;
    for p in &f.params {
        let name = naming::rust_ident(&naming::snake(&p.idl_name));
        params.push(format!("{name}: {}", rust_in(m, &p.ty, p.omittable())));
        args.push(to_c(m, &p.ty, &name, p.omittable(), &mut pre, &mut n));
    }
    let ret = rust_out(&f.ret);
    let sig_ret = if f.status { format!("Result<{ret}, DomException>") } else { ret.clone() };
    let sig = format!("fn {}({}) -> {sig_ret}", method_name(f), params.join(", "));
    if mode != FnMode::TraitImpl {
        let doc = f.idl.replace('\n', " ");
        let _ = writeln!(o, "    /// `{}.{}`", f.iface, doc.trim_end_matches(';'));
        if f.setting.is_some() {
            let _ = writeln!(o, "    ///\n    /// Fails with `NotSupportedError` when the runtime setting that enables it is off.");
        }
    }
    match mode {
        FnMode::TraitDecl => {
            let _ = writeln!(o, "    {sig};\n");
            return;
        }
        FnMode::Inherent => {
            let _ = writeln!(o, "    pub {sig} {{\n        unsafe {{");
        }
        FnMode::TraitImpl => {
            let _ = writeln!(o, "    {sig} {{\n        unsafe {{");
        }
    }
    let uses_arena = args.iter().chain(pre.iter()).any(|a| a.contains("arena"));
    if uses_arena {
        // Holds the C forms of dictionaries, unions and sequences until the call returns.
        let _ = writeln!(o, "            let mut arena = Arena::default();");
    }
    for l in &pre {
        let _ = writeln!(o, "            {l}");
    }
    if f.status {
        if f.ret == Ty::Undefined {
            let _ = writeln!(o, "            check(ffi::{}({}))?;", f.c_name, args.join(", "));
            let _ = writeln!(o, "            Ok(())");
        } else {
            let _ = writeln!(o, "            let mut result = core::mem::MaybeUninit::<{}>::uninit();", ffi_path(&ffi_out(&f.ret)));
            args.push("result.as_mut_ptr()".into());
            let _ = writeln!(o, "            check(ffi::{}({}))?;", f.c_name, args.join(", "));
            let _ = writeln!(o, "            let result = result.assume_init();\n            Ok({})", from_c(&f.ret, "result"));
        }
    } else if f.ret == Ty::Undefined {
        let _ = writeln!(o, "            ffi::{}({});", f.c_name, args.join(", "));
    } else {
        let _ = writeln!(o, "            let result = ffi::{}({});\n            {}", f.c_name, args.join(", "), from_c(&f.ret, "result"));
    }
    let _ = writeln!(o, "        }}\n    }}\n");
}

/// The Rust wrapper of one function as it appears in its group's module (an inherent method, or a method of the group's
/// extension trait), for the snapshot tests.
pub(crate) fn function_wrapper(m: &Model, f: &Function) -> String {
    let mut o = String::new();
    if m.group_of_name(&f.iface) == Some(f.group) {
        let _ = writeln!(o, "impl {} {{", rty(&f.iface));
        emit_function(&mut o, m, f, FnMode::Inherent);
    } else {
        let _ = writeln!(o, "impl {} for {} {{", extension_trait(&f.iface, f.group), rty(&f.iface));
        emit_function(&mut o, m, f, FnMode::TraitImpl);
    }
    o.push_str("}\n");
    o
}

/// The extension trait through which group `g` adds members to interface `iface` of a lower group: `DocumentHtml`,
/// `ElementCssomView`.
pub fn extension_trait(iface: &str, g: Group) -> String {
    format!("{}{}", rty(iface), naming::rust_type(groups::info(g).name))
}

/// Rust fields of a dictionary: (Rust name, Rust type, default expression, field).
fn dict_rust_fields(m: &Model, d: &str) -> Vec<(String, String, String, types::Field)> {
    let mut out = Vec::new();
    for f in types::dictionary_fields(m, d).0 {
        let name = naming::rust_ident(f.c_name.trim_end_matches('_'));
        let optional = !f.required && f.default.is_none();
        let (ty, def) = match &f.ty {
            p if p.is_plain() && optional => (format!("Option<{}>", scalar_rust(p)), "None".to_string()),
            p if p.is_plain() => (scalar_rust(p), rust_default(p, f.default.as_ref())),
            Ty::Nullable(x) if x.is_plain() => (
                format!("Option<{}>", scalar_rust(x)),
                match &f.default {
                    Some(v) if !matches!(v, Value::Null) => format!("Some({})", rust_default(x, Some(v))),
                    _ => "None".into(),
                },
            ),
            Ty::Str { .. } if optional => ("Option<String>".into(), "None".into()),
            Ty::Str { .. } => (
                "String".into(),
                match &f.default {
                    Some(Value::Str(s)) => format!("String::from({s:?})"),
                    _ => "String::new()".into(),
                },
            ),
            Ty::Nullable(x) if matches!(**x, Ty::Str { .. }) => (
                "Option<String>".into(),
                match &f.default {
                    Some(Value::Str(s)) => format!("Some(String::from({s:?}))"),
                    _ => "None".into(),
                },
            ),
            Ty::Interface(n) | Ty::CallbackInterface(n) => (format!("Option<{}>", rty(n)), "None".into()),
            Ty::Nullable(x) if matches!(**x, Ty::Interface(_) | Ty::CallbackInterface(_)) => {
                let (Ty::Interface(n) | Ty::CallbackInterface(n)) = &**x else { unreachable!() };
                let object = format!("Option<{}>", rty(n));
                (if f.null_is_not_absent() { format!("Option<{object}>") } else { object }, "None".into())
            }
            Ty::Dictionary(n) => (format!("Option<Box<{}>>", rty(n)), "None".into()),
            Ty::Union(u) => (format!("Option<{}>", union_rust(u)), "None".into()),
            Ty::Nullable(x) if matches!(**x, Ty::Union(_)) => {
                let Ty::Union(u) = &**x else { unreachable!() };
                (format!("Option<{}>", union_rust(u)), "None".into())
            }
            Ty::Sequence(e) => (format!("Option<Vec<{}>>", owned_elem(e)), "None".into()),
            Ty::Nullable(x) if matches!(**x, Ty::Sequence(_)) => {
                let Ty::Sequence(e) = &**x else { unreachable!() };
                (format!("Option<Vec<{}>>", owned_elem(e)), "None".into())
            }
            // Callbacks inside dictionaries are left at their default (null) from Rust; see COVERAGE.md.
            _ => continue,
        };
        out.push((name, ty, def, f));
    }
    out
}

fn owned_elem(e: &Ty) -> String {
    match e {
        Ty::Nullable(x) if matches!(**x, Ty::Interface(_)) => {
            let Ty::Interface(n) = &**x else { unreachable!() };
            format!("Option<{}>", rty(n))
        }
        Ty::Interface(n) => rty(n),
        Ty::Str { .. } => "String".into(),
        Ty::Dictionary(d) => rty(d),
        Ty::Union(u) => union_rust(u),
        p if p.is_plain() => scalar_rust(p),
        _ => unreachable!(),
    }
}

fn owned_elem_to_c(e: &Ty, x: &str) -> String {
    match e {
        Ty::Nullable(inner) if matches!(**inner, Ty::Interface(_)) => format!("{x}.as_ref().map_or(core::ptr::null_mut(), |h| h.as_raw())"),
        Ty::Interface(_) => format!("{x}.as_raw()"),
        Ty::Str { .. } => format!("str_arg({x})"),
        Ty::Enum(_) => format!("{x}.to_c()"),
        Ty::Dictionary(_) | Ty::Union(_) => format!("{x}.to_c(arena)"),
        _ => format!("*{x}"),
    }
}

fn rust_default(t: &Ty, v: Option<&Value>) -> String {
    match (t, v) {
        (Ty::Bool, Some(Value::Bool(b))) => b.to_string(),
        (Ty::Int(_), Some(Value::Int(i))) => i.to_string(),
        (Ty::Float { .. }, Some(Value::Int(i))) => format!("{i}.0"),
        (Ty::Float { .. }, Some(Value::Float(f))) => {
            let s = f.to_string();
            if s.contains('.') || s.contains('e') || s.contains("inf") || s.contains("NaN") {
                s
            } else {
                format!("{s}.0")
            }
        }
        (Ty::Float { double, .. }, Some(Value::Ident(i))) => {
            let ty = if *double { "f64" } else { "f32" };
            match i.as_str() {
                "NaN" => format!("{ty}::NAN"),
                "Infinity" => format!("{ty}::INFINITY"),
                "-Infinity" => format!("{ty}::NEG_INFINITY"),
                _ => "Default::default()".into(),
            }
        }
        (Ty::Enum(e), Some(Value::Str(s))) => format!("{}::{}", rty(e), naming::enum_value_rust(s)),
        (Ty::Enum(e), _) => format!("{}::default()", rty(e)),
        _ => "Default::default()".into(),
    }
}

fn emit_dict(o: &mut String, m: &Model, d: &str, input: bool, output: bool) {
    let name = rty(d);
    let fields = dict_rust_fields(m, d);
    let _ = writeln!(o, "/// dictionary `{d}`. `Default` gives the IDL defaults.\n#[derive(Clone)]\npub struct {name} {{");
    for (n, t, _, f) in &fields {
        let note = if f.required {
            " (required)"
        } else if f.null_is_not_absent() {
            ": `Some(None)` is null, which is not the same as leaving it out"
        } else {
            ""
        };
        let _ = writeln!(o, "    /// `{}`{note}", f.idl_name);
        let _ = writeln!(o, "    pub {n}: {t},");
    }
    let _ = writeln!(o, "}}\n\nimpl Default for {name} {{\n    fn default() -> Self {{\n        {name} {{");
    for (n, _, def, _) in &fields {
        let _ = writeln!(o, "            {n}: {def},");
    }
    let _ = writeln!(o, "        }}\n    }}\n}}\n\nimpl {name} {{");
    if input {
        let c = abi::dict(d);
        let c_fields: BTreeSet<String> = emit_c::dict_fields(m, d).into_iter().map(|x| x.1).collect();
        let _ = writeln!(o, "    /// The C form, borrowing from `self`; nested values are kept in `arena`.\n    pub fn to_c(&self, arena: &mut Arena) -> ffi::{c} {{\n        let _ = &arena;\n        unsafe {{\n            let mut c = core::mem::MaybeUninit::<ffi::{c}>::uninit();\n            ffi::{c}_default(c.as_mut_ptr());\n            let mut c = c.assume_init();");
        for (n, _, _, f) in &fields {
            let raw = &f.c_name;
            if !c_fields.contains(raw) {
                continue;
            }
            let cn = &naming::ffi_field(raw);
            let optional = !f.required && f.default.is_none();
            let line = match &f.ty {
                p if p.is_plain() && optional => {
                    let val = if matches!(p, Ty::Enum(_)) { "v.to_c()" } else { "v" };
                    format!("if let Some(v) = self.{n} {{ c.has_{raw} = true; c.{cn} = {val}; }}")
                }
                Ty::Enum(_) => format!("c.{cn} = self.{n}.to_c();"),
                p if p.is_plain() => format!("c.{cn} = self.{n};"),
                Ty::Nullable(x) if x.is_plain() => {
                    let val = if matches!(**x, Ty::Enum(_)) { "v.to_c()" } else { "v" };
                    format!("c.{cn} = match self.{n} {{ Some(v) => ffi::{o_} {{ has_value: true, value: {val} }}, None => ffi::{o_} {{ has_value: false, value: Default::default() }} }};", o_ = abi::optional(x))
                }
                Ty::Str { .. } if optional => format!("if let Some(v) = &self.{n} {{ c.{cn} = str_arg(v); }}"),
                Ty::Str { .. } => format!("c.{cn} = str_arg(&self.{n});"),
                Ty::Nullable(x) if matches!(**x, Ty::Str { .. }) => format!("c.{cn} = opt_str_arg(self.{n}.as_deref());"),
                _ if f.null_is_not_absent() => {
                    format!("if let Some(v) = &self.{n} {{ c.has_{raw} = true; c.{cn} = v.as_ref().map_or(core::ptr::null_mut(), |v| v.as_raw()); }}")
                }
                Ty::Interface(_) | Ty::CallbackInterface(_) | Ty::Nullable(_) if matches!(f.ty.inner(), Ty::Interface(_) | Ty::CallbackInterface(_)) => {
                    format!("if let Some(v) = &self.{n} {{ c.{cn} = v.as_raw(); }}")
                }
                Ty::Dictionary(_) => format!("if let Some(v) = &self.{n} {{ let nested = v.to_c(arena); c.{cn} = arena.keep(nested); }}"),
                Ty::Union(_) | Ty::Nullable(_) if matches!(f.ty.inner(), Ty::Union(_)) => {
                    if optional || f.ty.is_nullable() {
                        format!("if let Some(v) = &self.{n} {{ let u = v.to_c(arena); c.{cn} = arena.keep(u); }}")
                    } else {
                        format!("if let Some(v) = &self.{n} {{ c.{cn} = v.to_c(arena); }}")
                    }
                }
                Ty::Sequence(_) | Ty::Nullable(_) if matches!(f.ty.inner(), Ty::Sequence(_)) => {
                    let Ty::Sequence(e) = f.ty.inner() else { unreachable!() };
                    format!("if let Some(v) = &self.{n} {{ let items: Vec<_> = v.iter().map(|x| {}).collect(); let (p, l) = arena.keep_vec(items); c.{cn} = ffi::{} {{ items: p, len: l }}; }}", owned_elem_to_c(e, "x"), abi::slice(e))
                }
                _ => continue,
            };
            let _ = writeln!(o, "            {line}");
        }
        let _ = writeln!(o, "            c\n        }}\n    }}");
    }
    if output {
        let r = abi::dict_result(d);
        let _ = writeln!(o, "\n    /// Copies a returned dictionary.\n    pub unsafe fn copy_result(r: &ffi::{r}) -> Self {{\n        let mut out = Self::default();");
        let rfields = emit_c::dict_result_fields(m, d);
        for (_, cn, f) in &rfields {
            let Some((n, rt, _, _)) = fields.iter().find(|x| x.3.c_name == *cn) else { continue };
            let cn = &naming::ffi_field(cn);
            let optional = !f.required && f.default.is_none();
            let expr = match &f.ty {
                p if p.is_plain() && optional => {
                    let v = if let Ty::Enum(e) = p { format!("{}::from_c(r.{cn}.value)", rty(e)) } else { format!("r.{cn}.value") };
                    format!("if r.{cn}.has_value {{ Some({v}) }} else {{ None }}")
                }
                Ty::Enum(e) => format!("{}::from_c(r.{cn})", rty(e)),
                p if p.is_plain() => format!("r.{cn}"),
                Ty::Nullable(x) if x.is_plain() => {
                    let v = if let Ty::Enum(e) = &**x { format!("{}::from_c(r.{cn}.value)", rty(e)) } else { format!("r.{cn}.value") };
                    format!("if r.{cn}.has_value {{ Some({v}) }} else {{ None }}")
                }
                Ty::Str { .. } | Ty::Nullable(_) if matches!(f.ty.inner(), Ty::Str { .. }) => {
                    let s = format!("borrowed_str(ffi_runtime::margen_str {{ data: r.{cn}.data, len: r.{cn}.len }})");
                    if rt.starts_with("Option") {
                        s
                    } else {
                        format!("{s}.unwrap_or_default()")
                    }
                }
                Ty::Interface(_) | Ty::Nullable(_) if matches!(f.ty.inner(), Ty::Interface(_)) => {
                    let Ty::Interface(i) = f.ty.inner() else { unreachable!() };
                    format!("{}::from_borrowed(r.{cn})", rty(i))
                }
                Ty::Sequence(_) | Ty::Nullable(_) if matches!(f.ty.inner(), Ty::Sequence(_)) => {
                    let Ty::Sequence(e) = f.ty.inner() else { unreachable!() };
                    let item = match e.inner() {
                        Ty::Interface(i) if e.is_nullable() => format!("{}::from_borrowed(*r.{cn}.items.add(i))", rty(i)),
                        Ty::Interface(i) => format!("{}::from_borrowed(*r.{cn}.items.add(i)).expect(\"null item\")", rty(i)),
                        Ty::Str { .. } => format!(
                            "{{ let s = *r.{cn}.items.add(i); borrowed_str(ffi_runtime::margen_str {{ data: s.data, len: s.len }}).unwrap_or_default() }}"
                        ),
                        Ty::Enum(en) => format!("{}::from_c(*r.{cn}.items.add(i))", rty(en)),
                        Ty::Dictionary(d) => format!("{}::copy_result(&*r.{cn}.items.add(i))", rty(d)),
                        _ => format!("*r.{cn}.items.add(i)"),
                    };
                    let list = format!("Some((0..r.{cn}.len).map(|i| {item}).collect())");
                    // A list that is empty by default is never absent, and an empty list has no items to point to.
                    if optional || f.ty.is_nullable() {
                        format!("if r.{cn}.items.is_null() {{ None }} else {{ {list} }}")
                    } else {
                        list
                    }
                }
                Ty::Union(_) | Ty::Nullable(_) if matches!(f.ty.inner(), Ty::Union(_)) => {
                    let Ty::Union(u) = f.ty.inner() else { unreachable!() };
                    format!("{}::copy_result(&r.{cn})", union_rust(u))
                }
                _ => continue,
            };
            let _ = writeln!(o, "        out.{n} = {expr};");
        }
        let _ = writeln!(o, "        out\n    }}\n\n    /// Copies a returned dictionary, then releases the C form.\n    pub unsafe fn take_result(mut r: ffi::{r}) -> Self {{\n        let out = Self::copy_result(&r);\n        ffi::{r}_clear(&mut r);\n        out\n    }}");
    }
    let _ = writeln!(o, "}}\n");
}

fn emit_union(o: &mut String, m: &Model, u: &Union, input: bool, output: bool) {
    let _ = m;
    let name = union_rust(u);
    // A union of numbers and text is a plain value: it can be compared and printed, and made from what it holds.
    let is_value = u.members.iter().all(|mbr| matches!(mbr, Ty::Bool | Ty::Int(_) | Ty::Float { .. } | Ty::Str { .. }));
    let derives = if is_value { "Clone, Debug, PartialEq" } else { "Clone" };
    let _ = writeln!(o, "/// The union `{}`.\n#[derive({derives})]\npub enum {name} {{", Ty::Union(u.clone()));
    for mbr in &u.members {
        let t = match mbr {
            Ty::Sequence(e) => format!("Vec<{}>", owned_elem(e)),
            Ty::Str { .. } => "String".into(),
            Ty::Interface(n) | Ty::CallbackInterface(n) | Ty::Dictionary(n) => rty(n),
            p if p.is_plain() => scalar_rust(p),
            _ => continue,
        };
        let _ = writeln!(o, "    {}({t}),", variant_name(mbr));
    }
    let _ = writeln!(o, "}}\n");
    if is_value {
        for mbr in &u.members {
            let variant = variant_name(mbr);
            let (from, make) = if let Ty::Str { .. } = mbr { ("&str".to_string(), "value.into()") } else { (scalar_rust(mbr), "value") };
            let _ = writeln!(o, "impl From<{from}> for {name} {{\n    fn from(value: {from}) -> Self {{\n        {name}::{variant}({make})\n    }}\n}}\n");
        }
    }
    let _ = writeln!(o, "impl {name} {{");
    if input {
        let c = abi::union_c(u);
        let _ = writeln!(o, "    /// The C form, borrowing from `self`; nested values are kept in `arena`.\n    pub fn to_c(&self, arena: &mut Arena) -> ffi::{c} {{\n        let _ = &arena;\n        match self {{");
        for mbr in &u.members {
            let field = abi::union_field(mbr);
            let value = match mbr {
                Ty::Enum(_) => "v.to_c()".to_string(),
                p if p.is_plain() => "*v".into(),
                Ty::Str { .. } => "str_arg(v)".into(),
                Ty::Interface(_) | Ty::CallbackInterface(_) => "v.as_raw()".into(),
                Ty::Dictionary(_) => "{ let d = v.to_c(arena); arena.keep(d) }".into(),
                Ty::Sequence(e) => format!(
                    "{{ let items: Vec<_> = v.iter().map(|x| {}).collect(); let (p, l) = arena.keep_vec(items); ffi::{} {{ items: p, len: l }} }}",
                    owned_elem_to_c(e, "x"),
                    abi::slice(e)
                ),
                _ => continue,
            };
            let _ = writeln!(
                o,
                "            {name}::{}(v) => ffi::{c} {{ tag: ffi::{}, value: ffi::{c}_value {{ {field}: {value} }} }},",
                variant_name(mbr),
                abi::union_tag_value(u, mbr)
            );
        }
        let _ = writeln!(o, "        }}\n    }}");
    }
    if output {
        let r = abi::union_result(u);
        let _ = writeln!(
            o,
            "\n    /// Copies a returned union (`None` for null).\n    pub unsafe fn copy_result(r: &ffi::{r}) -> Option<Self> {{\n        match r.tag {{"
        );
        for mbr in &u.members {
            let field = abi::union_field(mbr);
            let value = match mbr {
                Ty::Enum(e) => format!("{}::from_c(r.value.{field})", rty(e)),
                p if p.is_plain() => format!("r.value.{field}"),
                Ty::Str { .. } => {
                    format!("borrowed_str(ffi_runtime::margen_str {{ data: r.value.{field}.data, len: r.value.{field}.len }}).unwrap_or_default()")
                }
                Ty::Interface(n) => format!("{}::from_borrowed(r.value.{field})?", rty(n)),
                _ => continue,
            };
            let _ = writeln!(o, "            ffi::{} => Some({name}::{}({value})),", abi::union_tag_value(u, mbr), variant_name(mbr));
        }
        let _ = writeln!(o, "            _ => None,\n        }}\n    }}\n\n    /// Copies a returned union, then releases the C form.\n    pub unsafe fn take_result(mut r: ffi::{r}) -> Option<Self> {{\n        let out = Self::copy_result(&r);\n        ffi::{r}_clear(&mut r);\n        out\n    }}");
    }
    let _ = writeln!(o, "}}\n");
}

fn emit_enum(o: &mut String, m: &Model, e: &str) {
    let en = &m.enums[e];
    let name = rty(e);
    let c = abi::enum_c(e);
    let up = naming::upper_snake(e);
    let _ = writeln!(o, "/// enum `{e}`.\n#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]\npub enum {name} {{");
    for v in &en.values {
        let _ = writeln!(o, "    /// `\"{v}\"`\n    {},", naming::enum_value_rust(v));
    }
    let _ =
        writeln!(o, "}}\n\nimpl Default for {name} {{\n    fn default() -> Self {{\n        {name}::{}\n    }}\n}}\n", naming::enum_value_rust(&en.values[0]));
    let _ = writeln!(o, "impl {name} {{\n    /// The IDL string of the value.\n    pub fn as_str(self) -> &'static str {{\n        match self {{");
    for v in &en.values {
        let _ = writeln!(o, "            {name}::{} => {v:?},", naming::enum_value_rust(v));
    }
    let _ = writeln!(o, "        }}\n    }}\n    pub fn to_c(self) -> ffi::{c} {{\n        match self {{");
    for v in &en.values {
        let _ = writeln!(o, "            {name}::{} => ffi::MARGEN_{up}_{},", naming::enum_value_rust(v), naming::enum_value_c(v));
    }
    let _ = writeln!(o, "        }}\n    }}\n    pub fn from_c(value: ffi::{c}) -> Self {{\n        match value {{");
    for v in &en.values {
        let _ = writeln!(o, "            ffi::MARGEN_{up}_{} => {name}::{},", naming::enum_value_c(v), naming::enum_value_rust(v));
    }
    let _ = writeln!(o, "            _ => {name}::default(),\n        }}\n    }}\n}}\n");
}

fn emit_handle(o: &mut String, m: &Model, h: &str, consts: &[(String, String, Ty, Value)]) {
    let name = rty(h);
    let c = abi::handle(h);
    let _ =
        writeln!(o, "/// interface `{h}`: a counted reference to an engine object.\n#[repr(transparent)]\npub struct {name}(core::ptr::NonNull<ffi::{c}>);\n\n// SAFETY: every C function hands a call made on another thread to the document thread and waits for it (docs/BINDINGS.md,\n// section 18), so a handle may be used from any thread, and from several at once.\nunsafe impl Send for {name} {{}}\nunsafe impl Sync for {name} {{}}\n");
    let _ = writeln!(o, "unsafe impl Handle for {name} {{\n    type Raw = ffi::{c};\n    unsafe fn from_owned(raw: *mut ffi::{c}) -> Option<Self> {{\n        core::ptr::NonNull::new(raw).map({name})\n    }}\n    unsafe fn from_borrowed(raw: *mut ffi::{c}) -> Option<Self> {{\n        core::ptr::NonNull::new(ffi::{c}_retain(raw)).map({name})\n    }}\n    fn as_raw(&self) -> *mut ffi::{c} {{\n        self.0.as_ptr()\n    }}\n}}\n");
    let _ = writeln!(o, "impl {name} {{\n    pub unsafe fn from_owned(raw: *mut ffi::{c}) -> Option<Self> {{\n        <Self as Handle>::from_owned(raw)\n    }}\n    pub unsafe fn from_borrowed(raw: *mut ffi::{c}) -> Option<Self> {{\n        <Self as Handle>::from_borrowed(raw)\n    }}\n    pub fn as_raw(&self) -> *mut ffi::{c} {{\n        self.0.as_ptr()\n    }}");
    for (cname, idl, ty, value) in consts {
        let lit = match (ty, value) {
            (Ty::Float { .. }, Value::Int(i)) => format!("{i}.0"),
            (_, v) => v.to_string(),
        };
        let _ = writeln!(o, "    /// `{h}.{idl}`\n    pub const {}: {} = {lit};", cname, if ty.is_plain() { scalar_rust(ty) } else { "i64".into() });
    }
    let root = m.root_of(h);
    if root != h && crate::adapters::has_downcast(h) {
        let _ = writeln!(o, "    /// `object` as a `{h}`, or `None` if it is not one.\n    pub fn downcast(object: &{}) -> Option<Self> {{\n        unsafe {{ Self::from_borrowed(ffi::{c}_downcast(object.as_raw())) }}\n    }}", rty(&root));
    }
    let _ = writeln!(o, "}}\n");
    let _ = writeln!(o, "impl Drop for {name} {{\n    fn drop(&mut self) {{\n        unsafe {{ ffi::{c}_release(self.0.as_ptr()) }}\n    }}\n}}\n");
    let _ = writeln!(o, "impl Clone for {name} {{\n    /// Panics on a thread the engine cannot be reached from (another thread of the program is the document thread):\n    /// a copy that took no reference would release one too many.\n    fn clone(&self) -> Self {{\n        let second = unsafe {{ ffi::{c}_retain(self.0.as_ptr()) }};\n        assert!(!second.is_null(), \"{name} cloned on a thread the engine cannot be reached from\");\n        {name}(self.0)\n    }}\n}}\n");
    // Identity, as `===` in JavaScript: two handles are equal when they are the same engine object.
    let _ = writeln!(
        o,
        "impl PartialEq for {name} {{\n    fn eq(&self, other: &Self) -> bool {{\n        self.0 == other.0\n    }}\n}}\n\nimpl Eq for {name} {{}}\n"
    );
    if let Some(parent) = m.interfaces[h].parent.as_ref().filter(|p| m.interfaces.contains_key(*p)) {
        let p = rty(parent);
        let _ = writeln!(o, "impl core::ops::Deref for {name} {{\n    type Target = {p};\n    fn deref(&self) -> &{p} {{\n        // Handles of an interface and its ancestors are the same pointer (docs/BINDINGS.md, section 12).\n        unsafe {{ &*(self as *const {name} as *const {p}) }}\n    }}\n}}\n");
    }
}

fn emit_callback_interface(o: &mut String, m: &Model, h: &str) {
    let name = rty(h);
    let c = abi::handle(h);
    let ops = emit_c::callback_interface_ops(m, h);
    if ops.len() != 1 {
        return;
    }
    let (snake, _, ret, params) = &ops[0];
    let rust_args: Vec<String> = params.iter().map(|(_, _, t)| cb_arg_rust(t)).collect();
    let ret_rust = if ret == "void" { String::new() } else { format!(" -> {}", ffi_rust_scalar(ret)) };
    let tr = format!("Fn({}){ret_rust}", rust_args.join(", "));
    let ffi_params: Vec<String> = params.iter().map(|(_, n, t)| format!("{n}: {}", ffi_path(&ffi_borrowed(t)))).collect();
    let mut pre = Vec::new();
    let call_args: Vec<String> = params.iter().map(|(_, n, t)| cb_arg_conv(t, n, &mut pre)).collect();
    let _ = writeln!(
        o,
        "unsafe extern \"C\" fn {c}_{snake}_trampoline(user_data: *mut core::ffi::c_void{}){} {{\n    let f = &*(user_data as *const Box<dyn {tr}>);",
        ffi_params.iter().map(|p| format!(", {p}")).collect::<String>(),
        if ret == "void" { String::new() } else { format!(" -> {}", ffi_rust_scalar(ret)) }
    );
    for l in &pre {
        let _ = writeln!(o, "    {l}");
    }
    let _ = writeln!(o, "    f({})\n}}\n", call_args.join(", "));
    let _ = writeln!(o, "impl {name} {{\n    /// A {h} that calls `f`. The engine calls it on the thread whose call caused the event, while that call waits.\n    pub fn new(f: impl {tr} + Send + 'static) -> {name} {{\n        let b: Box<Box<dyn {tr}>> = Box::new(Box::new(f));\n        unsafe {{\n            {name}::from_owned(ffi::{c}_new(Some({c}_{snake}_trampoline), Box::into_raw(b) as *mut core::ffi::c_void, Some(free_boxed::<Box<dyn {tr}>>)))\n                .expect(\"the engine could not create the {h}\")\n        }}\n    }}\n}}\n");
}

fn ffi_rust_scalar(c: &str) -> String {
    match c {
        "bool" => "bool".into(),
        "int8_t" => "i8".into(),
        "uint8_t" => "u8".into(),
        "int16_t" => "i16".into(),
        "uint16_t" => "u16".into(),
        "int32_t" => "i32".into(),
        "uint32_t" => "u32".into(),
        "int64_t" => "i64".into(),
        "uint64_t" => "u64".into(),
        "float" => "f32".into(),
        "double" => "f64".into(),
        other => other.into(),
    }
}

fn emit_callback(o: &mut String, m: &Model, cb: &str) {
    let c = abi::callback(cb);
    let tr = callback_fn_trait(m, cb);
    let args: Vec<(String, Ty)> =
        m.callbacks[cb].args.iter().filter_map(|a| types::resolve(m, &a.ty, &a.ext, false).ok().map(|t| (naming::c_ident(&a.name), t))).collect();
    let ret = emit_c::callback_ret(m, cb);
    let ffi_params: String = args.iter().map(|(n, t)| format!(", {n}: {}", ffi_path(&ffi_borrowed(t)))).collect();
    let mut pre = Vec::new();
    let call_args: Vec<String> = args.iter().map(|(n, t)| cb_arg_conv(t, n, &mut pre)).collect();
    let ret_s = if ret == "void" { String::new() } else { format!(" -> {}", ffi_rust_scalar(&ret)) };
    let _ = writeln!(
        o,
        "unsafe extern \"C\" fn {c}_trampoline(user_data: *mut core::ffi::c_void{ffi_params}){ret_s} {{\n    let f = &*(user_data as *const Box<dyn {tr}>);"
    );
    for l in &pre {
        let _ = writeln!(o, "    {l}");
    }
    let _ = writeln!(o, "    f({})\n}}\n", call_args.join(", "));
}

fn ffi_module(m: &Model, plan: &Plan, decls: &Decls, g: Group) -> String {
    let d = &decls.groups[&g];
    let mut o = String::new();
    let _ = writeln!(o, "/// The C declarations of `margen/{}.h`.\n#[allow(non_camel_case_types, non_snake_case, dead_code, clippy::all)]\npub mod ffi {{\n    pub use super::super::runtime::ffi::*;", groups::info(g).name);
    for dep in &d.deps {
        let _ = writeln!(o, "    pub use super::super::{}::ffi::*;", groups::info(*dep).name);
    }
    let _ = writeln!(o, "    use core::ffi::c_void;\n");
    for h in &d.handles {
        let _ = writeln!(o, "    #[repr(C)]\n    pub struct {} {{\n        _private: [u8; 0],\n    }}", abi::handle(h));
    }
    for e in &d.enums {
        let c = abi::enum_c(e);
        let up = naming::upper_snake(e);
        let _ = writeln!(o, "    pub type {c} = core::ffi::c_int;");
        for (i, v) in m.enums[e].values.iter().enumerate() {
            let _ = writeln!(o, "    pub const MARGEN_{up}_{}: {c} = {i};", naming::enum_value_c(v));
        }
        let oc = abi::optional(&Ty::Enum(e.clone()));
        let _ =
            writeln!(o, "    #[repr(C)]\n    #[derive(Clone, Copy)]\n    pub struct {oc} {{\n        pub has_value: bool,\n        pub value: {c},\n    }}");
    }
    for e in &d.slices {
        let _ = writeln!(
            o,
            "    #[repr(C)]\n    #[derive(Clone, Copy)]\n    pub struct {} {{\n        pub items: *const {},\n        pub len: usize,\n    }}",
            abi::slice(e),
            slice_item_ffi(e)
        );
    }
    for e in &d.arrays {
        let a = abi::array(e);
        let _ = writeln!(o, "    #[repr(C)]\n    #[derive(Clone, Copy)]\n    pub struct {a} {{\n        pub items: *mut {},\n        pub len: usize,\n    }}\n    extern \"C\" {{\n        pub fn {a}_free(array: {a});\n    }}", array_item_ffi(e));
    }
    for c in &d.callbacks {
        let cc = abi::callback(c);
        let params: String = emit_c::callback_params(m, c)
            .iter()
            .zip(m.callbacks[c].args.iter().filter_map(|a| types::resolve(m, &a.ty, &a.ext, false).ok()))
            .map(|((_, n), t)| format!(", {n}: {}", ffi_borrowed(&t)))
            .collect();
        let ret = emit_c::callback_ret(m, c);
        let ret_s = if ret == "void" { String::new() } else { format!(" -> {}", ffi_rust_scalar(&ret)) };
        let _ = writeln!(o, "    pub type {cc}_fn = Option<unsafe extern \"C\" fn(user_data: *mut c_void{params}){ret_s}>;\n    #[repr(C)]\n    #[derive(Clone, Copy)]\n    pub struct {cc} {{\n        pub invoke: {cc}_fn,\n        pub user_data: *mut c_void,\n        pub free_user_data: margen_free_fn,\n    }}");
    }
    for ci in &d.callback_interfaces {
        let h = abi::handle(ci);
        let mut new_params = Vec::new();
        for (snake, _, ret, params) in emit_c::callback_interface_ops(m, ci) {
            let ps: String = params.iter().map(|(_, n, t)| format!(", {n}: {}", ffi_borrowed(t))).collect();
            let ret_s = if ret == "void" { String::new() } else { format!(" -> {}", ffi_rust_scalar(&ret)) };
            let _ = writeln!(o, "    pub type {h}_{snake}_fn = Option<unsafe extern \"C\" fn(user_data: *mut c_void{ps}){ret_s}>;");
            new_params.push(format!("{snake}: {h}_{snake}_fn"));
        }
        let _ = writeln!(
            o,
            "    extern \"C\" {{\n        pub fn {h}_new({}, user_data: *mut c_void, free_user_data: margen_free_fn) -> *mut {h};\n    }}",
            new_params.join(", ")
        );
    }
    let mut tags = BTreeSet::new();
    for (u, result) in d.unions_in.iter().map(|u| (u, false)).chain(d.unions_out.iter().map(|u| (u, true))) {
        let tag = abi::union_tag(u);
        if tags.insert(tag.clone()) {
            let _ = writeln!(o, "    pub type {tag} = core::ffi::c_int;");
            for (i, mbr) in u.members.iter().enumerate() {
                let _ = writeln!(o, "    pub const {}: {tag} = {i};", abi::union_tag_value(u, mbr));
            }
            let _ = writeln!(o, "    pub const MARGEN_{}_NONE: {tag} = -1;", u.name.to_uppercase());
        }
        let name = if result { abi::union_result(u) } else { abi::union_c(u) };
        let _ = writeln!(o, "    #[repr(C)]\n    #[derive(Clone, Copy)]\n    pub struct {name} {{\n        pub tag: {tag},\n        pub value: {name}_value,\n    }}\n    #[repr(C)]\n    #[derive(Clone, Copy)]\n    pub union {name}_value {{");
        for mbr in &u.members {
            let t = match (mbr, result) {
                (Ty::Dictionary(dd), false) => format!("*const {}", abi::dict(dd)),
                (x, false) => ffi_in(x, false),
                (x, true) => ffi_out(x),
            };
            let _ = writeln!(o, "        pub {}: {t},", abi::union_field(mbr));
        }
        let _ = writeln!(o, "    }}");
        if result {
            let _ = writeln!(o, "    extern \"C\" {{\n        pub fn {name}_clear(value: *mut {name});\n    }}");
        }
    }
    for n in &d.dicts_in {
        let c = abi::dict(n);
        let _ = writeln!(o, "    #[repr(C)]\n    #[derive(Clone, Copy)]\n    pub struct {c} {{\n        pub struct_size: usize,");
        for (_, cname, _, f) in emit_c::dict_fields(m, n) {
            let t = if cname != f.c_name {
                "bool".to_string()
            } else {
                match &f.ty {
                    Ty::Dictionary(dd) => format!("*const {}", abi::dict(dd)),
                    Ty::Union(u) if !f.required && f.default.is_none() => format!("*const {}", abi::union_c(u)),
                    x => ffi_in(x, false),
                }
            };
            let _ = writeln!(o, "        pub {}: {t},", naming::ffi_field(&cname));
        }
        let _ = writeln!(o, "    }}\n    extern \"C\" {{\n        pub fn {c}_default(out: *mut {c});\n    }}");
    }
    for n in &d.dicts_out {
        let r = abi::dict_result(n);
        let _ = writeln!(o, "    #[repr(C)]\n    #[derive(Clone, Copy)]\n    pub struct {r} {{");
        for (_, cname, f) in emit_c::dict_result_fields(m, n) {
            let optional = !f.required && f.default.is_none();
            let t = match &f.ty {
                x if optional && x.is_plain() => abi::optional(x),
                x => ffi_out(x),
            };
            let _ = writeln!(o, "        pub {}: {t},", naming::ffi_field(&cname));
        }
        let _ = writeln!(o, "    }}\n    extern \"C\" {{\n        pub fn {r}_clear(value: *mut {r});\n    }}");
    }
    // Functions.
    let _ = writeln!(o, "    extern \"C\" {{");
    for h in &d.handles {
        let c = abi::handle(h);
        let _ = writeln!(o, "        pub fn {c}_release(handle: *mut {c});\n        pub fn {c}_retain(handle: *mut {c}) -> *mut {c};\n        pub fn {c}_release_later(handle: *mut {c});");
        let root = m.root_of(h);
        if root != *h && crate::adapters::has_downcast(h) {
            let _ = writeln!(o, "        pub fn {c}_downcast(object: *mut {}) -> *mut {c};", abi::handle(&root));
        }
    }
    for i in &d.functions {
        let f = &plan.functions[*i];
        let mut ps = Vec::new();
        if f.explicit_document {
            ps.push("document: *mut margen_document".to_string());
        }
        if !f.is_static && f.kind != FnKind::Constructor {
            ps.push(format!("self_: *mut {}", abi::handle(&f.iface)));
        }
        for p in &f.params {
            ps.push(format!("{}: {}", naming::rust_ident(p.c_name.trim_end_matches('_')), ffi_in(&p.ty, p.omittable())));
        }
        let ret = if f.status {
            if f.ret != Ty::Undefined {
                ps.push(format!("result: *mut {}", ffi_out(&f.ret)));
            }
            " -> margen_status".to_string()
        } else if f.ret == Ty::Undefined {
            String::new()
        } else {
            format!(" -> {}", ffi_out(&f.ret))
        };
        let _ = writeln!(o, "        pub fn {}({}){ret};", f.c_name, ps.join(", "));
    }
    let _ = writeln!(o, "    }}\n}}\n");
    o
}

pub fn module(m: &Model, plan: &Plan, decls: &Decls, g: Group) -> String {
    let d = &decls.groups[&g];
    let info = groups::info(g);
    let mut o = String::new();
    let _ = writeln!(
        o,
        "//! Margen web API: {} (group `{}`, exported by the `{}` crate).\n//!\n//! {}\n// SPDX-License-Identifier: LGPL-2.1-or-later\n",
        info.title,
        info.name,
        info.crate_name,
        emit_c::BANNER
    );
    let _ = writeln!(o, "#![allow(clippy::all, unused_imports, unused_mut, unused_variables, dead_code, non_camel_case_types)]\n");
    let _ = writeln!(o, "use super::runtime::{{self, ffi as ffi_runtime, *}};");
    // The crates that compile the groups are `no_std` (on `core` and `alloc`), so nothing comes from std's prelude.
    let _ = writeln!(o, "use alloc::borrow::ToOwned;\nuse alloc::boxed::Box;\nuse alloc::string::{{String, ToString}};\nuse alloc::vec::Vec;\nuse alloc::{{format, vec}};");
    for dep in &d.deps {
        let _ = writeln!(o, "use super::{}::*;", groups::info(*dep).name);
    }
    let _ = writeln!(o);
    o.push_str(&ffi_module(m, plan, decls, g));

    // Constants by interface.
    let mut consts: std::collections::BTreeMap<String, Vec<(String, String, Ty, Value)>> = Default::default();
    for i in &d.constants {
        let (iface, idl, _, ty, value, _) = &plan.constants[*i];
        consts.entry(iface.clone()).or_default().push((idl.clone(), idl.clone(), ty.clone(), value.clone()));
    }
    for e in &d.enums {
        emit_enum(&mut o, m, e);
    }
    for h in &d.handles {
        emit_handle(&mut o, m, h, consts.get(h).map(Vec::as_slice).unwrap_or(&[]));
    }
    // Namespaces (`CSS`) have no objects: a unit type carries their static members.
    for r in plan.reports.iter().filter(|r| r.group == Some(g) && r.interface_skip.is_none()) {
        if m.interfaces.get(&r.name).map(|i| i.kind) == Some(crate::model::InterfaceKind::Namespace) {
            let _ = writeln!(o, "/// namespace `{}`: static members only.\npub struct {};\n", r.name, rty(&r.name));
        }
    }
    // Constants of interfaces that have no handle in this group (they moved up with a member).
    for (iface, cs) in &consts {
        if d.handles.contains(iface) {
            continue;
        }
        for (cname, idl, ty, value) in cs {
            let lit = match (ty, value) {
                (Ty::Float { .. }, Value::Int(i)) => format!("{i}.0"),
                (_, v) => v.to_string(),
            };
            let _ = writeln!(
                o,
                "/// `{iface}.{idl}`\npub const {}_{}: {} = {lit};\n",
                naming::upper_snake(iface),
                cname,
                if ty.is_plain() { scalar_rust(ty) } else { "i64".into() }
            );
        }
    }
    for c in &d.callbacks {
        emit_callback(&mut o, m, c);
    }
    for c in &d.callback_interfaces {
        emit_callback_interface(&mut o, m, c);
    }
    let unions_out: BTreeSet<&Union> = d.unions_out.iter().collect();
    let unions_in: BTreeSet<&Union> = d.unions_in.iter().collect();
    for u in unions_in.union(&unions_out) {
        emit_union(&mut o, m, u, unions_in.contains(u), unions_out.contains(u));
    }
    let dicts: BTreeSet<&String> = d.dicts_in.iter().chain(&d.dicts_out).collect();
    for n in dicts {
        emit_dict(&mut o, m, n, d.dicts_in.contains(n), d.dicts_out.contains(n));
    }
    // Functions, by interface.
    let mut by_iface: std::collections::BTreeMap<&str, Vec<&Function>> = Default::default();
    for i in &d.functions {
        let f = &plan.functions[*i];
        by_iface.entry(&f.iface).or_default().push(f);
    }
    for (iface, fs) in by_iface {
        if m.group_of_name(iface) == Some(g) {
            let _ = writeln!(o, "impl {} {{", rty(iface));
            for f in fs {
                emit_function(&mut o, m, f, FnMode::Inherent);
            }
            let _ = writeln!(o, "}}\n");
        } else {
            let tr = extension_trait(iface, g);
            let home = m.group_of_name(iface).map(|h| groups::info(h).name).unwrap_or("runtime");
            let _ = writeln!(
                o,
                "/// Members of `{iface}` exported by the `{}` group (crate `{}`); the type itself is in the `{home}` group.\n/// Bring this trait into scope (`use ...::{}::*`) to call them.\npub trait {tr} {{",
                info.name, info.crate_name, info.name
            );
            for f in &fs {
                emit_function(&mut o, m, f, FnMode::TraitDecl);
            }
            let _ = writeln!(o, "}}\n\nimpl {tr} for {} {{", rty(iface));
            for f in &fs {
                emit_function(&mut o, m, f, FnMode::TraitImpl);
            }
            let _ = writeln!(o, "}}\n");
        }
    }
    // Constant names in Rust use the IDL spelling (`Node::ELEMENT_NODE`).
    let _ = decls::runtime_elem;
    o
}

pub fn all_modules(m: &Model, plan: &Plan, decls: &Decls) -> Vec<(String, String)> {
    let mut out = vec![("rust/runtime.rs".to_string(), include_str!("../runtime/runtime.rs").to_string())];
    let mut lib = String::from("//! Margen web API: all groups in one module tree (for tests and for crates that export several groups).\n//!\n//! Generated by margen-bindgen. Do not edit; regenerate instead.\n// SPDX-License-Identifier: LGPL-2.1-or-later\n\npub mod runtime;\n");
    for g in groups::all().skip(1) {
        let name = groups::info(g).name;
        out.push((format!("rust/{name}.rs"), module(m, plan, decls, g)));
        let _ = writeln!(lib, "pub mod {name};");
    }
    out.push(("rust/mod.rs".to_string(), lib));
    out
}
