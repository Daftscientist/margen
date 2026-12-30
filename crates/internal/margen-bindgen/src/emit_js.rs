//! The JavaScript bindings for Bun (docs/BINDINGS.md, "The public API"), written from the same declarations as the C headers.
//!
//! * `bun/web.js`: a class for every interface, with the web's names, over the C functions;
//! * `bun/abi.js`: the signatures of the C functions and the members of the C structs, for `bun:ffi`;
//! * `web.d.ts`: the types of the classes, in the shapes of `lib.dom.d.ts`;
//! * `cssstyle.js` and `cssstyle.d.ts`: the names of the CSS object model, next to the `Style` engine.
//!
//! How a value crosses the ABI is the job of the hand-written `bun/runtime.js` (`rt` in the generated code) and
//! `bun/library.js`: this module only names the conversion for each type (`arg` and `result`).

use crate::abi;
use crate::decls::Decls;
use crate::emit_api::quote;
use crate::emit_c;
use crate::idl::Value;
use crate::naming;
use crate::plan::{FnKind, Function, Param};
use crate::scope::{differs_in_count, is_beginning_of, is_keyframes, needs_document_of_event, object_or_dictionary, runs_no_callback, Scope, PROMISES_OF_ANIMATION};
use crate::types::{Ty, Union};
use std::fmt::Write;

/// The output names (see [`crate::groups::output_path`]).
pub const MODULE: &str = "js/bun/web.js";
pub const ABI: &str = "js/bun/abi.js";
pub const TYPES: &str = "js/web.d.ts";
pub const STYLES: &str = "js/cssstyle.js";
pub const STYLES_TYPES: &str = "js/cssstyle.d.ts";

const RESERVED: &[&str] = &[
    "arguments", "await", "break", "case", "catch", "class", "const", "continue", "debugger", "default", "delete", "do", "else", "enum", "eval", "export",
    "extends", "false", "finally", "for", "function", "if", "implements", "import", "in", "instanceof", "interface", "let", "new", "null", "package",
    "private", "protected", "public", "return", "static", "super", "switch", "this", "throw", "true", "try", "typeof", "var", "void", "while", "with", "yield",
];

/// A parameter's name: the IDL's own, with `_` after a reserved word or a name the generated code uses.
fn ident(name: &str) -> String {
    if RESERVED.contains(&name) || name == "rt" {
        format!("{name}_")
    } else {
        name.to_string()
    }
}

/// The name of a module-level description of a type (`EVENT_INIT`).
fn table(name: &str) -> String {
    naming::upper_snake(name)
}

fn union_table(u: &Union) -> String {
    u.name.to_uppercase()
}

/// The description of a dictionary that is returned (`EFFECT_TIMING_RESULT`).
fn result_table(name: &str) -> String {
    format!("{}_RESULT", table(name))
}

/// How `library.js` passes or returns a C type: a plain kind, or the name of a struct in `STRUCTS`.
fn kind(c: &str) -> String {
    if c.ends_with('*') || c.ends_with("_fn") {
        return "ptr".into();
    }
    match c {
        "void" => "void",
        "bool" => "bool",
        "int16_t" => "i16",
        "uint16_t" => "u16",
        "int32_t" => "i32",
        "uint32_t" => "u32",
        "float" => "f32",
        "double" => "f64",
        "size_t" => "size",
        "margen_status" => "status",
        "margen_str" => "str",
        "margen_string" => "string",
        "margen_optional_u32" => "optional_u32",
        "margen_optional_f64" => "optional_f64",
        "margen_optional_bool" => "optional_bool",
        c if c.ends_with("_slice") => "slice",
        c if c.ends_with("_array") => "array",
        c => c,
    }
    .into()
}

/// [`kind`] for a value of type `t`: enumerations are numbers, and a dictionary or an optional union is the address of
/// memory that has to outlive the call (`ref`), unlike a handle (`ptr`).
fn kind_of(t: &Ty, c: &str) -> String {
    match t.inner() {
        Ty::Enum(_) => "i32".into(),
        Ty::Dictionary(_) | Ty::Union(_) if c.ends_with('*') => "ref".into(),
        _ => kind(c),
    }
}

/// The expression that converts the JavaScript value `x` for a parameter or member of type `t`. `omittable`: `undefined`
/// stands for an argument that was left out.
fn arg(t: &Ty, x: &str, omittable: bool) -> String {
    let (nullable, inner) = match t {
        Ty::Nullable(i) => (true, &**i),
        i => (false, i),
    };
    let optional = nullable || omittable;
    match inner {
        Ty::Str { .. } if nullable => format!("rt.nullableStr({x})"),
        Ty::Str { .. } if omittable => format!("rt.optionalStr({x})"),
        Ty::Str { null_to_empty: true, .. } => format!("rt.strOrEmpty({x})"),
        Ty::Str { .. } => format!("rt.str({x})"),
        Ty::Bool if optional => format!("rt.optionalBool({x})"),
        Ty::Bool => format!("Boolean({x})"),
        Ty::Int(k) if optional => format!("rt.optional{}({x})", naming::wk_ucfirst(k.rust())),
        Ty::Int(k) => match k.rust() {
            "u32" => format!("{x} >>> 0"),
            "i32" => format!("{x} | 0"),
            "u16" => format!("{x} & 0xffff"),
            "i16" => format!("{x} << 16 >> 16"),
            k => unreachable!("no parameter is an {k}"),
        },
        Ty::Float { .. } if nullable => format!("rt.optionalF64({x} ?? undefined)"),
        Ty::Float { .. } if omittable => format!("rt.optionalF64({x})"),
        Ty::Float { .. } => format!("Number({x})"),
        Ty::Interface(n) if optional => format!("rt.optionalHandle({x}, {n})"),
        Ty::Interface(n) => format!("rt.handle({x}, {n})"),
        Ty::Callback(n) | Ty::Enum(n) | Ty::Dictionary(n) => format!("{}.arg({x})", table(n)),
        Ty::Union(u) if optional => format!("{}.optional({x})", union_table(u)),
        Ty::Union(u) => format!("{}.arg({x})", union_table(u)),
        Ty::Sequence(e) if nullable => format!("rt.nullableList({x}, () => {})", arg(&Ty::Sequence(e.clone()), x, false)),
        Ty::Sequence(e) => match &**e {
            Ty::Str { .. } => format!("rt.strings({x})"),
            Ty::Interface(n) => format!("rt.handles({x}, {n})"),
            Ty::Union(u) => format!("{}.slice({x})", union_table(u)),
            Ty::Dictionary(n) => format!("{}.slice({x})", table(n)),
            Ty::Float { .. } => format!("rt.numbers({x})"),
            e => unreachable!("no parameter is a list of {e}"),
        },
        Ty::CallbackInterface(_) | Ty::Undefined | Ty::Nullable(_) => unreachable!("converted by the caller"),
    }
}

/// The expression that converts the C result `x` of type `t`, as `library.js` returns it.
fn result(t: &Ty, x: &str) -> String {
    let (nullable, inner) = match t {
        Ty::Nullable(i) => (true, &**i),
        i => (false, i),
    };
    match inner {
        Ty::Str { .. } if !nullable => format!("rt.text({x})"),
        Ty::Interface(n) => format!("rt.wrap({x}, {n})"),
        Ty::Enum(n) => format!("{}.values[{x}]", table(n)),
        Ty::Union(u) => format!("{}.take({x})", union_table(u)),
        Ty::Sequence(_) if nullable => format!("rt.takeNullableList({x}, (list) => {})", result(inner, "list")),
        Ty::Sequence(e) => match &**e {
            Ty::Str { .. } => format!("rt.takeStrings({x})"),
            Ty::Interface(n) => format!("rt.takeHandles({x}, {n}, _c.{}_free)", abi::array(e)),
            Ty::Dictionary(n) if n == "ComputedKeyframe" => format!("{}.takeList({x}, _c.{}_free).map(keyframeOf)", result_table(n), abi::array(e)),
            Ty::Dictionary(n) => format!("{}.takeList({x}, _c.{}_free)", result_table(n), abi::array(e)),
            _ => unreachable!("no function returns this sequence"),
        },
        Ty::Dictionary(n) if nullable => format!("{}.takeNullable({x}, {})", result_table(n), quote(abi::null_mark(n))),
        Ty::Dictionary(n) => format!("{}.take({x})", result_table(n)),
        _ => x.to_string(),
    }
}

/// The expression that converts the member `x` of a returned dictionary, which stays the owner of what the member points to.
fn copied(t: &Ty, x: &str) -> String {
    let nullable = t.is_nullable();
    match t.inner() {
        Ty::Str { .. } if !nullable => format!("rt.text({x})"),
        Ty::Interface(n) => format!("rt.borrow({x}, {n})"),
        Ty::Enum(n) => format!("{}.values[{x}]", table(n)),
        Ty::Union(u) => format!("copyUnion({}, {x})", union_table(u)),
        Ty::Sequence(e) => match &**e {
            Ty::Interface(n) => format!("rt.borrowAll({x}, {n})"),
            Ty::Dictionary(n) => format!("{}.copyList({x})", result_table(n)),
            Ty::Float { double: true, .. } => format!("copyNumbers({x})"),
            e => unreachable!("no returned dictionary has a list of {e}"),
        },
        _ => x.to_string(),
    }
}

/// How a function's result is read from the memory it was written to: a method of `rt.out`.
fn out_reader(t: &Ty) -> &'static str {
    match t.inner() {
        Ty::Float { .. } if t.is_nullable() => "optionalF64",
        _ if t.is_nullable() && t.inner().is_plain() => unreachable!("no result is a {t}"),
        Ty::Bool => "bool",
        Ty::Int(k) => k.rust(),
        Ty::Float { double: false, .. } => "f32",
        Ty::Float { .. } => "f64",
        Ty::Enum(_) => "i32",
        Ty::Str { .. } => "string",
        Ty::Interface(_) => "ptr",
        Ty::Sequence(_) => "array",
        Ty::Union(_) | Ty::Dictionary(_) => "view",
        _ => unreachable!("not a result type"),
    }
}

/// A type in TypeScript. `out`: a result (lists are arrays), not an argument (anything iterable).
fn ts(t: &Ty, out: bool) -> String {
    match t {
        t if is_keyframes(t) && !out => "Keyframe[] | PropertyIndexedKeyframes | null".into(),
        Ty::Undefined => "void".into(),
        Ty::Bool => "boolean".into(),
        Ty::Int(_) | Ty::Float { .. } => "number".into(),
        Ty::Str { null_to_empty: true, .. } if !out => "string | null".into(),
        Ty::Str { .. } => "string".into(),
        Ty::Interface(n) | Ty::CallbackInterface(n) | Ty::Dictionary(n) | Ty::Enum(n) | Ty::Callback(n) => match n.as_str() {
            "NodeFilter" => "NodeFilterFunction".into(),
            _ => n.clone(),
        },
        Ty::Sequence(e) if out => match &**e {
            Ty::Union(_) => format!("({})[]", ts(e, out)),
            e => format!("{}[]", ts(e, out)),
        },
        Ty::Sequence(e) => format!("Iterable<{}>", ts(e, out)),
        Ty::Union(u) => u.members.iter().map(|x| ts(x, out)).collect::<Vec<_>>().join(" | "),
        Ty::Nullable(x) => format!("{} | null", ts(x, out)),
    }
}

/// An IDL default that JavaScript applies itself (a plain value). Every other default is applied by the engine.
fn literal(p: &Param) -> Option<String> {
    match &p.default {
        Some(v) if p.optional && !p.omittable() => Some(match v {
            Value::Null => "null".into(),
            v => v.to_string(),
        }),
        _ => None,
    }
}

fn doc(f: &Function) -> String {
    let mut d = format!("`{}`", f.idl.replace('\n', " ").trim_end_matches(';').replace("*/", "* /"));
    if needs_document_of_event(f) {
        d.push_str(", measured from the time origin of the target's document");
    }
    d
}

/// How many arguments a call needs at least (the explicit document is one).
fn needed(f: &Function) -> usize {
    f.params.iter().filter(|p| !p.optional && !p.variadic).count() + usize::from(f.explicit_document && !needs_document_of_event(f))
}

fn parameters(f: &Function) -> Vec<String> {
    let mut out = Vec::new();
    if f.explicit_document && !needs_document_of_event(f) {
        out.push("document".to_string());
    }
    for p in &f.params {
        let n = ident(&p.idl_name);
        out.push(match literal(p) {
            _ if p.variadic => format!("...{n}"),
            Some(v) => format!("{n} = {v}"),
            None => n,
        });
    }
    out
}

/// The statements that call `f` and return its result, indented by `pad`.
fn call(o: &mut String, f: &Function, pad: &str) {
    let mut args: Vec<String> = Vec::new();
    if needs_document_of_event(f) {
        args.push("rt.documentOfEvent(this)".into());
    } else if f.explicit_document {
        args.push("rt.handle(document, Document)".into());
    }
    if !f.is_static && f.kind != FnKind::Constructor {
        args.push("rt.self(this)".into());
    }
    // A callable is wrapped in an object of the engine that lives at least until the call has returned.
    let mut listener = None;
    for p in &f.params {
        let x = ident(&p.idl_name);
        if let Ty::CallbackInterface(n) = p.ty.inner() {
            listener = Some((table(n), x.clone()));
            args.push("held".into());
        } else if is_keyframes(&p.ty) {
            let place = if f.kind == FnKind::Constructor { "document" } else { "this" };
            args.push(arg(&p.ty, &format!("keyframesOf({x}, (easing) => checkEasing({place}, easing))"), false));
        } else {
            let x = if f.is_date() { format!("rt.millisecondsOf({x})") } else { x };
            args.push(arg(&p.ty, &x, p.omittable()));
        }
    }
    let finish = |x: &str| match f.kind {
        FnKind::Constructor => format!("rt.construct({x}, {}, new.target)", f.iface),
        _ if f.is_date() => format!("rt.dateOf({x})"),
        _ => result(&f.ret, x),
    };
    let mut lines = Vec::new();
    if !f.status {
        let c = format!("_c.{}({})", f.c_name, args.join(", "));
        lines.push(if f.ret == Ty::Undefined { format!("{c};") } else { format!("return {};", finish(&c)) });
    } else if f.ret == Ty::Undefined {
        lines.push(format!("rt.check(_c.{}({}));", f.c_name, args.join(", ")));
    } else {
        args.push("rt.out.address".into());
        lines.push(format!("rt.check(_c.{}({}));", f.c_name, args.join(", ")));
        lines.push(format!("return {};", finish(&format!("rt.out.{}()", out_reader(&f.ret)))));
    }
    if let Some((t, x)) = listener {
        let _ = writeln!(o, "{pad}{}{t}.during({x}, (held) => {{", if f.ret == Ty::Undefined { "" } else { "return " });
        for l in lines {
            let _ = writeln!(o, "{pad}  {l}");
        }
        let _ = writeln!(o, "{pad}}});");
    } else {
        for l in lines {
            let _ = writeln!(o, "{pad}{l}");
        }
    }
}

/// One method for every overload of it: the longest signature, and the number of arguments chooses.
fn method(o: &mut String, name: &str, fs: &[&Function]) {
    let longest = fs.last().expect("a method has a function");
    if let [options, values] = fs {
        if object_or_dictionary(options, values) {
            return object_or_options(o, name, options, values);
        }
    }
    for f in &fs[..fs.len() - 1] {
        assert!(
            is_beginning_of(f, longest) || differs_in_count(f, longest),
            "{name}: these overloads need a dispatch by type, which emit_js does not write"
        );
    }
    let constructor = longest.kind == FnKind::Constructor;
    let head = match (constructor, longest.is_static) {
        (true, _) => "constructor".to_string(),
        (_, true) => format!("static {name}"),
        _ => name.to_string(),
    };
    let _ = writeln!(o, "\n  /** {} */", fs.iter().map(|f| doc(f)).collect::<Vec<_>>().join("; "));
    let _ = writeln!(o, "  {head}({}) {{", parameters(longest).join(", "));
    let n = needed(fs[0]);
    if n > 0 {
        let _ = writeln!(o, "    rt.need(arguments, {n});");
    }
    for (i, f) in fs.iter().enumerate() {
        if i + 1 == fs.len() {
            call(o, f, "    ");
            continue;
        }
        let most = f.params.len() + usize::from(f.explicit_document);
        let _ = writeln!(o, "    if (arguments.length <= {most}) {{");
        // The names of the longest overload are the ones in scope.
        let document = longest.explicit_document.then(|| "document".to_string());
        let names = document.into_iter().chain(longest.params.iter().map(|p| p.idl_name.clone()));
        let mut shorter = (*f).clone();
        for (a, b) in shorter.params.iter_mut().zip(names.skip(usize::from(f.explicit_document))) {
            a.idl_name = b;
        }
        call(o, &shorter, "      ");
        if f.ret == Ty::Undefined {
            o.push_str("      return;\n");
        }
        o.push_str("    }\n");
    }
    o.push_str("  }\n");
}

/// A method that takes either an object or a dictionary: the class of the argument chooses.
fn object_or_options(o: &mut String, name: &str, options: &Function, object: &Function) {
    let Ty::Interface(class) = object.params[0].ty.inner() else { unreachable!("object_or_dictionary() checked it") };
    let _ = writeln!(o, "\n  /** {}; {} */\n  {name}({}) {{", doc(object), doc(options), options.params[0].idl_name);
    let _ = writeln!(o, "    if ({} instanceof {class}) {{", options.params[0].idl_name);
    let mut object = object.clone();
    object.params[0].idl_name = options.params[0].idl_name.clone();
    call(o, &object, "      ");
    o.push_str("    }\n");
    call(o, options, "    ");
    o.push_str("  }\n");
}

fn class(o: &mut String, s: &Scope, name: &str) {
    let handle = s.handle_set.contains(name) && !s.callback_interfaces.iter().any(|c| c == name);
    let constants = s.constants_of(name);
    if !handle && s.callback_interfaces.iter().any(|c| c == name) && constants.is_empty() {
        return; // only a type: any function
    }
    let parent = s.parent(name).unwrap_or_else(|| "rt.Handle".into());
    if handle {
        let _ = write!(o, "\nclass {name} extends {parent} {{");
    } else {
        let _ = write!(o, "\nclass {name} {{");
    }
    let mut body = String::new();
    let members = s.members(name);
    if !members.iter().any(|(_, m)| m.operations.iter().any(|f| f.kind == FnKind::Constructor)) {
        body.push_str("\n  constructor() {\n    throw rt.illegalConstructor(new.target);\n  }\n");
    }
    for (web, m) in &members {
        if let Some(f) = m.getter {
            let _ = writeln!(body, "\n  /** {} */\n  get {web}() {{", doc(f));
            call(&mut body, f, "    ");
            body.push_str("  }\n");
            if let Some(to) = s.forwarded(f) {
                let _ = writeln!(body, "\n  set {web}(value) {{\n    this.{web}.{} = value;\n  }}", to.idl_name);
            }
        }
        if let Some(f) = m.setter {
            let _ = writeln!(body, "\n  set {web}(value) {{");
            let mut f = f.clone();
            f.params[0].idl_name = "value".into();
            if matches!(f.params[0].ty, Ty::Enum(_)) {
                // As WebIDL says, setting an enumeration to something else is ignored; it does not throw.
                let Ty::Enum(e) = &f.params[0].ty else { unreachable!() };
                let _ = writeln!(body, "    if (!{}.has(value)) return;", table(e));
            }
            call(&mut body, &f, "    ");
            body.push_str("  }\n");
        }
        if !m.operations.is_empty() {
            method(&mut body, web, &m.operations);
        }
    }
    o.push_str(&body);
    o.push_str("}\n");
    let mut options: Vec<String> = Vec::new();
    if handle {
        options.push(format!("c: {}", quote(&abi::handle(name))));
        if s.parent(name).is_some() && crate::adapters::has_downcast(name) {
            options.push("downcast: true".into());
        }
    }
    if s.list_item(name).is_some() {
        options.push("list: true".into());
    }
    if name == "DOMStringMap" {
        options.push("named: true".into());
    }
    if crate::plan::has_pairs(name) {
        options.push("pairs: true".into());
    }
    if name == "CSSStyleProperties" {
        options.push("cssProperties: true".into());
    }
    if !constants.is_empty() {
        options.push(format!("constants: {{ {} }}", constants.iter().map(|(n, v)| format!("{n}: {v}")).collect::<Vec<_>>().join(", ")));
    }
    if !options.is_empty() {
        let _ = writeln!(o, "rt.define({name}, _c, {{ {} }});", options.join(", "));
    }
}

fn union_kind(t: &Ty) -> &'static str {
    match t {
        Ty::Bool => "boolean",
        Ty::Int(_) | Ty::Float { .. } => "number",
        Ty::Str { .. } => "string",
        Ty::Interface(_) => "interface",
        Ty::Dictionary(_) => "dictionary",
        Ty::Sequence(_) => "sequence",
        _ => unreachable!("not a union member type"),
    }
}

/// A callback's argument, which the engine lends for the call: a handle gets a reference of its own.
fn borrowed(t: &Ty, x: &str) -> String {
    match t.inner() {
        Ty::Interface(n) => format!("rt.borrow({x}, {n})"),
        Ty::Sequence(e) => match &**e {
            Ty::Interface(n) => format!("rt.borrowAll({x}, {n})"),
            _ => unreachable!("no callback takes this sequence"),
        },
        _ => x.to_string(),
    }
}

fn module(s: &Scope) -> String {
    let mut o = String::new();
    let _ = write!(
        o,
        r#"'use strict';

/**
 * The web's interfaces for Bun: `Document`, `Element`, `Event`, `CSSStyleSheet` and the rest, over the C functions of
 * libmargen. Names and behaviour are the web's; the types are in ../web.d.ts.
 *
 * {}
 *
 * `rt` converts values, wraps handles and throws errors (runtime.js); `_c` holds the C functions (library.js).
 */

const rt = require('./runtime');
const {{ SIGNATURES }} = require('./abi');
const {{ keyframeOf, keyframesOf }} = require('./keyframes');
const {{ ResultDictionary, copyNumbers, copyUnion }} = require('./results');

const _c = rt.library(SIGNATURES);
"#,
        emit_c::BANNER
    );
    o.push_str("\n// Enumerations: strings in JavaScript, numbers in C.\n");
    for e in &s.enums {
        let values = s.m.enums[e].values.iter().map(|v| quote(v)).collect::<Vec<_>>().join(", ");
        let _ = writeln!(o, "const {} = new rt.Enumeration({}, [{values}]);", table(e), quote(e));
    }
    o.push_str("\n// Dictionaries: plain objects in JavaScript. A member left out keeps the default the library writes.\n");
    for d in s.dicts_in() {
        let _ = writeln!(o, "const {} = new rt.Dictionary(_c, {}, {}, {{", table(d), quote(d), quote(&abi::dict(d)));
        for (t, n, _, f) in emit_c::dict_fields(s.m, d) {
            if n != f.c_name {
                continue; // the flag of the next member
            }
            // A pointer to a union that may be left out is made like an optional argument.
            let omittable = matches!(f.ty.inner(), Ty::Union(_)) && t.ends_with('*');
            let required = if f.required { ", required: true" } else { "" };
            let _ = writeln!(o, "  {}: {{ member: {}, convert: (x) => {}{required} }},", f.idl_name, quote(&f.c_name), arg(&f.ty, "x", omittable));
        }
        o.push_str("});\n");
    }
    o.push_str("\n// Unions: the JavaScript value's own type chooses the member.\n");
    for u in s.unions.keys() {
        let _ = writeln!(o, "const {} = new rt.Union({}, {}, [", union_table(u), quote(&ts(&Ty::Union(u.clone()), false)), quote(&abi::union_c(u)));
        for t in &u.members {
            let class = match t {
                Ty::Interface(n) => format!(", class: () => {n}"),
                _ => String::new(),
            };
            let _ = writeln!(o, "  {{ kind: {}, member: {}{class}, convert: (x) => {} }},", quote(union_kind(t)), quote(&abi::union_field(t)), arg(t, "x", false));
        }
        o.push_str("]);\n");
    }
    o.push_str("\n// Dictionaries that a member returns: plain objects. A member that the engine left out is not there.\n");
    for d in s.dicts_out() {
        let _ = writeln!(o, "const {} = new ResultDictionary(_c, {}, {{", result_table(d), quote(&abi::dict_result(d)));
        for (_, n, f) in emit_c::dict_result_fields(s.m, d) {
            let optional = if !f.required && f.default.is_none() { ", optional: true" } else { "" };
            let _ = writeln!(o, "  {}: {{ member: {}, convert: (x) => {}{optional} }},", f.idl_name, quote(&n), copied(&f.ty, "x"));
        }
        o.push_str("});\n");
    }
    if s.dicts.contains_key("Keyframe") {
        o.push_str(
            r#"
/**
 * Throws the web's TypeError for an easing that is not one: an effect without a target takes it or refuses it. `place` is
 * the document, or what the keyframes are given to.
 */
function checkEasing(place, easing) {
  const node = place instanceof KeyframeEffect ? place.target : place;
  if (node) new KeyframeEffect(node.ownerDocument ?? node, null, null, { easing });
}
"#,
        );
    }
    o.push_str("\n// Callbacks: functions. What the engine passes is converted before the call.\n");
    for c in &s.callback_interfaces {
        let (_, op, ret, params) = &emit_c::callback_interface_ops(s.m, c)[0];
        let kinds = params.iter().map(|(t, _, _)| quote(&kind(t))).collect::<Vec<_>>().join(", ");
        let names = params.iter().map(|(_, n, _)| n.clone()).collect::<Vec<_>>().join(", ");
        let convert = params.iter().map(|(_, n, t)| borrowed(t, n)).collect::<Vec<_>>().join(", ");
        let _ = writeln!(
            o,
            "const {} = new rt.CallbackInterface(_c, {}, {}, {}, {}, [{kinds}], ({names}) => [{convert}]);",
            table(c),
            quote(c),
            quote(&abi::handle(c)),
            quote(op),
            quote(&kind(ret))
        );
    }
    for c in &s.callbacks {
        let args = s.callback_args(c);
        let kinds = emit_c::callback_params(s.m, c).iter().map(|(t, _)| quote(&kind(t))).collect::<Vec<_>>().join(", ");
        let names = args.iter().map(|(n, _)| n.clone()).collect::<Vec<_>>().join(", ");
        let convert = args.iter().map(|(n, t)| borrowed(t, n)).collect::<Vec<_>>().join(", ");
        let _ = writeln!(o, "const {} = new rt.Callback({}, [{kinds}], ({names}) => [{convert}]);", table(c), quote(c));
    }
    let mut names = Vec::new();
    for c in s.classes() {
        let before = o.len();
        class(&mut o, s, &c);
        if o.len() > before {
            names.push(c);
        }
    }
    names.sort();
    let _ = writeln!(o, "\nmodule.exports = {{\n  _c,\n  {},\n}};", names.join(",\n  "));
    o
}

fn abi_module(s: &Scope) -> String {
    let mut o = String::new();
    let _ = write!(
        o,
        r#"'use strict';

/**
 * The C ABI of the web APIs for library.js: the structs of the web API's headers (margen/dom.h and the others) and the
 * signature of every function. The kinds are explained in layout.js and library.js.
 *
 * {}
 */

/** The members of every C struct, in the order of the header. A union is `{{ tag, value }}`, with the members of `value`. */
const STRUCTS = {{
"#,
        emit_c::BANNER
    );
    let pairs = |fields: Vec<(String, String)>| fields.iter().map(|(n, k)| format!("{n}: {}", quote(k))).collect::<Vec<_>>().join(", ");
    for (u, (input, out)) in &s.unions {
        if *input {
            let fields = u.members.iter().map(|t| {
                let c = match t {
                    Ty::Dictionary(d) => format!("const {}*", abi::dict(d)),
                    t => abi::c_in(t, false),
                };
                (abi::union_field(t), kind_of(t, &c))
            });
            let _ = writeln!(o, "  {}: {{ union: {{ {} }} }},", abi::union_c(u), pairs(fields.collect()));
        }
        if *out {
            let fields = u.members.iter().map(|t| (abi::union_field(t), kind(&abi::c_out(t))));
            let _ = writeln!(o, "  {}: {{ union: {{ {} }} }},", abi::union_result(u), pairs(fields.collect()));
        }
    }
    for d in s.dicts_in() {
        let mut fields = vec![("struct_size".to_string(), "size".to_string())];
        fields.extend(emit_c::dict_fields(s.m, d).into_iter().map(|(t, n, _, f)| {
            let k = if n == f.c_name { kind_of(&f.ty, &t) } else { "bool".into() };
            (n, k)
        }));
        let _ = writeln!(o, "  {}: {{ struct: {{ {} }} }},", abi::dict(d), pairs(fields));
    }
    for d in s.dicts_out() {
        let fields = emit_c::dict_result_fields(s.m, d).into_iter().map(|(t, n, f)| (n, kind_of(&f.ty, &t))).collect();
        let _ = writeln!(o, "  {}: {{ struct: {{ {} }} }},", abi::dict_result(d), pairs(fields));
    }
    for c in &s.callbacks {
        let _ = writeln!(o, "  {}: {{ struct: {{ invoke: \"ptr\", user_data: \"ptr\", free_user_data: \"ptr\" }} }},", abi::callback(c));
    }
    o.push_str("};\n\n/** `function: [result, ...parameters]`. */\nconst SIGNATURES = {\n");
    let mut line = |name: &str, ret: &str, args: Vec<String>| {
        let mut all = vec![quote(ret)];
        all.extend(args.iter().map(|a| quote(a)));
        let _ = writeln!(o, "  {name}: [{}],", all.join(", "));
    };
    let ptr = || "ptr".to_string();
    for h in s.class_order() {
        let c = abi::handle(&h);
        line(&format!("{c}_retain"), "ptr", vec![ptr()]);
        line(&format!("{c}_release"), "void", vec![ptr()]);
        line(&format!("{c}_release_later"), "void", vec![ptr()]);
        if s.parent(&h).is_some() && crate::adapters::has_downcast(&h) {
            line(&format!("{c}_downcast"), "ptr", vec![ptr()]);
        }
        if s.callback_interfaces.contains(&h) {
            line(&format!("{c}_new"), "ptr", vec![ptr(); 3]);
        }
    }
    for d in s.dicts_in() {
        line(&format!("{}_default", abi::dict(d)), "void", vec![ptr()]);
    }
    for d in s.dicts_out() {
        line(&format!("{}_clear", abi::dict_result(d)), "void", vec![ptr()]);
    }
    let mut arrays: Vec<String> = Vec::new();
    for i in &s.functions {
        let f = &s.plan.functions[*i];
        if let Ty::Sequence(e) = f.ret.inner() {
            let name = abi::array(e);
            if !matches!(**e, Ty::Str { .. }) && !arrays.contains(&name) {
                line(&format!("{name}_free"), "void", vec!["slice".into()]);
                arrays.push(name);
            }
        }
        let mut args: Vec<String> = Vec::new();
        if f.explicit_document {
            args.push(ptr());
        }
        if !f.is_static && f.kind != FnKind::Constructor {
            args.push(ptr());
        }
        args.extend(f.params.iter().map(|p| kind_of(&p.ty, &abi::c_in(&p.ty, p.omittable()))));
        let ret = if f.status {
            if f.ret != Ty::Undefined {
                args.push(ptr());
            }
            "status".to_string()
        } else {
            match f.ret.inner() {
                Ty::Enum(_) => "i32".into(),
                _ => kind(&abi::c_out(&f.ret)),
            }
        };
        line(&f.c_name, &ret, args);
    }
    o.push_str("};\n\n/** The functions that return a node and never run a callback: `library.js` asks for the node's class in the same hand-over. */\nconst NODE_FUNCTIONS = new Set([\n");
    for f in s.functions.iter().map(|i| &s.plan.functions[*i]).filter(|f| runs_no_callback(f)) {
        if matches!(f.ret.inner(), Ty::Interface(n) if n == "Node" || s.m.ancestors(n).iter().any(|a| a == "Node")) {
            let _ = writeln!(o, "  {},", quote(&f.c_name));
        }
    }
    o.push_str("]);\n\nmodule.exports = { STRUCTS, SIGNATURES, NODE_FUNCTIONS };\n");
    o
}

/// The parameter list of `f` in TypeScript.
fn ts_parameters(s: &Scope, f: &Function) -> String {
    let mut out = Vec::new();
    if f.explicit_document {
        out.push("document: Document".to_string());
    }
    for p in &f.params {
        let n = ident(&p.idl_name);
        if p.variadic {
            let Ty::Sequence(e) = &p.ty else { unreachable!("a variadic parameter is a sequence") };
            let t = ts(e, false);
            out.push(if t.contains(" | ") { format!("...{n}: ({t})[]") } else { format!("...{n}: {t}[]") });
            continue;
        }
        // A dictionary with a required member cannot be left out, whatever the IDL says of the parameter.
        let optional = p.optional && !matches!(p.ty.inner(), Ty::Dictionary(d) if s.dict_fields(d).iter().any(|f| f.required));
        out.push(format!("{n}{}: {}", if optional { "?" } else { "" }, ts(&p.ty, false)));
    }
    out.join(", ")
}

fn ts_class(o: &mut String, s: &Scope, name: &str) {
    let constants = s.constants_of(name);
    let callback = s.callback_interfaces.iter().any(|c| c == name);
    if callback && constants.is_empty() {
        return;
    }
    let handle = s.handle_set.contains(name) && !callback;
    let extends = s.parent(name).map(|p| format!(" extends {p}")).unwrap_or_default();
    if name == "CSSStyleProperties" {
        let _ = writeln!(o, "\n/** Every CSS property is an attribute: `style.backgroundColor`. */\nexport interface CSSStyleProperties extends CSSPropertyAttributes {{}}");
    }
    let _ = writeln!(o, "\n/** `{name}`. */\nexport class {name}{extends} {{");
    let members = s.members(name);
    if !members.iter().any(|(_, m)| m.operations.iter().any(|f| f.kind == FnKind::Constructor)) {
        o.push_str("  protected constructor(...args: never[]);\n");
    }
    for (n, v) in &constants {
        let _ = writeln!(o, "  static readonly {n}: {v};");
    }
    if !callback {
        for (n, v) in &constants {
            let _ = writeln!(o, "  readonly {n}: {v};");
        }
    }
    if handle && s.parent(name).is_some() && crate::adapters::has_downcast(name) {
        let _ = writeln!(o, "  /** `object` as this interface, or null if it is not one. */\n  static downcast(object: {}): {name} | null;", s.root(name));
    }
    if name == "Animation" {
        for (promise, says) in PROMISES_OF_ANIMATION {
            let _ = writeln!(o, "  /** {says} Rejects with an `AbortError` when it is canceled. */\n  readonly {promise}: Promise<Animation>;");
        }
    }
    for (web, m) in members {
        if let Some(f) = m.getter {
            // `dataset.status`: the names of a DOMStringMap are properties.
            let t = match ts(&f.ret, true) {
                _ if f.is_date() => "Date | null".to_string(),
                t if t == "DOMStringMap" => "DOMStringMap & { [name: string]: string | undefined }".to_string(),
                t => t,
            };
            let _ = writeln!(o, "  /** {} */", doc(f));
            if s.retypes_parent(name, &web, f) {
                o.push_str("  // @ts-ignore: another type than the parent interface's\n");
            }
            match m.setter.or_else(|| s.forwarded(f)).map(|s| if s.is_date() { "Date | null".to_string() } else { ts(&s.params[0].ty, false) }) {
                None => {
                    let _ = writeln!(o, "  readonly {web}: {t};");
                }
                Some(input) if input == t => {
                    let _ = writeln!(o, "  {web}: {t};");
                }
                Some(input) => {
                    let _ = writeln!(o, "  get {web}(): {t};\n  set {web}(value: {input});");
                }
            }
        }
        for f in &m.operations {
            let p = ts_parameters(s, f);
            let _ = writeln!(o, "  /** {} */", doc(f));
            if f.kind == FnKind::Constructor {
                let _ = writeln!(o, "  constructor({p});");
                continue;
            }
            let ret = ts(&f.ret, true);
            // As in lib.dom.d.ts, the caller may say which kind of element a selector finds.
            let (generic, ret) = match (web.as_str(), ret.as_str()) {
                ("querySelector" | "closest", "Element | null") => ("<E extends Element = Element>", "E | null".to_string()),
                _ => ("", ret),
            };
            let fixed = if f.is_static { "static " } else { "" };
            let note = if s.widens_parent(name, &web, f) { "  // @ts-ignore: returns more than the parent interface's\n" } else { "" };
            let _ = writeln!(o, "{note}  {fixed}{web}{generic}({p}): {ret};");
            if !f.is_static {
                o.push_str(note);
                let _ = writeln!(o, "  {web}Async{generic}({p}): Promise<{ret}>;");
            }
        }
    }
    if let Some(f) = s.list_item(name) {
        let t = ts(f.ret.inner(), true);
        let _ = writeln!(o, "  readonly [index: number]: {t};\n  [Symbol.iterator](): IterableIterator<{t}>;");
        if matches!(name, "NodeList" | "DOMTokenList") {
            let _ = writeln!(
                o,
                "  forEach(callback: (value: {t}, index: number, list: {name}) => void, thisArg?: unknown): void;\n  \
                 entries(): IterableIterator<[number, {t}]>;\n  keys(): IterableIterator<number>;\n  values(): IterableIterator<{t}>;"
            );
        }
    }
    if crate::plan::has_pairs(name) {
        let _ = writeln!(
            o,
            "  /** The entries: a name and its value each. */\n  entries(): IterableIterator<[string, string]>;\n  [Symbol.iterator](): IterableIterator<[string, string]>;\n  \
             forEach(callback: (value: string, name: string, data: {name}) => void, thisArg?: unknown): void;"
        );
    }
    if handle && s.parent(name).is_none() {
        o.push_str("  /** Whether `other` is the same object of the engine; `===` says the same. */\n  equals(other: unknown): boolean;\n");
    }
    o.push_str("}\n");
}

fn types(s: &Scope) -> String {
    let mut o = String::new();
    let _ = writeln!(o, "/**\n * The types of the web's interfaces, in the shapes of lib.dom.d.ts.\n *\n * {}\n */\n", emit_c::BANNER);
    o.push_str("import type { CSSPropertyAttributes } from './css_properties';\nimport type { ComputedKeyframe, Keyframe, PropertyIndexedKeyframes } from './keyframes';\n\nexport type { ComputedKeyframe, Keyframe, PropertyIndexedKeyframes };\n\n");
    for e in &s.enums {
        let _ = writeln!(o, "export type {e} = {};", s.m.enums[e].values.iter().map(|v| quote(v)).collect::<Vec<_>>().join(" | "));
    }
    for c in &s.callback_interfaces {
        let (_, op, ret, params) = &emit_c::callback_interface_ops(s.m, c)[0];
        let args = params.iter().map(|(_, n, t)| format!("{n}: {}", ts(t, true))).collect::<Vec<_>>().join(", ");
        let ret = if ret == "void" { "void" } else { "number" };
        let name = if s.constants_of(c).is_empty() { c.clone() } else { format!("{c}Function") };
        let _ = writeln!(o, "export type {name} = (({args}) => {ret}) | {{ {op}({args}): {ret} }};");
    }
    for c in &s.callbacks {
        let args = s.callback_args(c).iter().map(|(n, t)| format!("{n}: {}", ts(t, true))).collect::<Vec<_>>().join(", ");
        let _ = writeln!(o, "export type {c} = ({args}) => void;");
    }
    for d in s.dict_types() {
        let _ = writeln!(o, "\n/** `dictionary {d}`: a member left out takes its default. */\nexport interface {d} {{");
        for f in s.dict_fields(d) {
            let _ = writeln!(o, "  {}{}: {};", f.idl_name, if f.required { "" } else { "?" }, ts(&f.ty, false));
        }
        o.push_str("}\n");
    }
    for c in s.classes() {
        ts_class(&mut o, s, &c);
    }
    o
}

/// `margen/cssstyle` and its types: the CSS object model beside the engine that computes styles.
fn styles_module(s: &Scope, decls: &Decls) -> (String, String) {
    let about = format!(
        "/**\n * Styles: the `Style` engine for `new Window({{ engines: [new Style()] }})`, and the interfaces of the CSS object model.\n \
         * The names are the ones `margen` has too; this module groups them the way the documentation does.\n *\n * {}\n */",
        emit_c::BANNER
    );
    let names = s.style_names(decls);
    let classes: Vec<&str> = std::iter::once("Style").chain(names.iter().map(String::as_str).filter(|n| !s.dicts.contains_key(*n))).collect();
    let list = classes.join(",\n  ");
    let code = format!("'use strict';\n\n{about}\n\nconst {{\n  {list},\n}} = require('./index');\n\nmodule.exports = {{\n  {list},\n}};\n");
    let types: Vec<String> = names.iter().filter(|n| s.dicts.contains_key(*n)).map(|n| format!("type {n}")).collect();
    let all: Vec<&str> = classes.iter().copied().chain(types.iter().map(String::as_str)).collect();
    (code, format!("{about}\n\nexport {{\n  {},\n}} from './index';\n", all.join(",\n  ")))
}

pub fn all(s: &Scope, decls: &Decls) -> Vec<(String, String)> {
    let (styles, styles_types) = styles_module(s, decls);
    vec![
        (MODULE.to_string(), module(s)),
        (ABI.to_string(), abi_module(s)),
        (TYPES.to_string(), types(s)),
        (STYLES.to_string(), styles),
        (STYLES_TYPES.to_string(), styles_types),
    ]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn kinds() {
        assert_eq!(kind("margen_node*"), "ptr");
        assert_eq!(kind("margen_node_or_string_slice"), "slice");
        assert_eq!(kind("margen_mutation_callback"), "margen_mutation_callback");
        assert_eq!(kind_of(&Ty::Dictionary("EventInit".into()), "const margen_event_init*"), "ref");
    }

    #[test]
    fn reserved_names() {
        assert_eq!(ident("default"), "default_");
        assert_eq!(ident("qualifiedName"), "qualifiedName");
    }
}
