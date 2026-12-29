//! The Python bindings: the modules of the `margen` package (docs/BINDINGS.md, "The public API"), written from the same
//! declarations as the C headers.
//!
//! * `web.py`: a class for every interface, with snake_case properties and methods over the C functions;
//! * `web.pyi`: the same classes with their types, for editors and type checkers;
//! * `cssstyle.py`: the names of the CSS object model, next to the `Style` engine;
//! * `_web_abi.py`: the signatures of the C functions and the layouts of the C structs, for `ctypes`.
//!
//! How a value crosses the ABI is the job of the hand-written `_runtime.py`: this module only names the conversion for each
//! type (`arg` and `result`), so a rule is changed in one place.

use crate::abi;
use crate::decls::Decls;
use crate::emit_c;
use crate::idl::Value;
use crate::model::{value_is_null, Model};
use crate::naming;
use crate::plan::{FnKind, Function, Param, Plan};
use crate::scope::{differs_in_count, is_beginning_of, is_keyframes, needs_document_of_event, object_or_dictionary, Scope, KEYFRAMES, PROMISES_OF_ANIMATION};
use crate::types::{Ty, Union};
use std::collections::BTreeMap;
use std::fmt::Write;

/// The output names (see [`crate::groups::output_path`]).
pub const MODULE: &str = "python/web.py";
pub const STUBS: &str = "python/web.pyi";
pub const ABI: &str = "python/_web_abi.py";
pub const STYLES: &str = "python/cssstyle.py";

const KEYWORDS: &[&str] = &[
    "False", "None", "True", "and", "as", "assert", "async", "await", "break", "class", "continue", "def", "del", "elif", "else", "except", "finally", "for",
    "from", "global", "if", "import", "in", "is", "lambda", "nonlocal", "not", "or", "pass", "raise", "return", "try", "while", "with", "yield",
];

/// A Python identifier for an IDL name: snake_case, with `_` after a keyword.
pub fn ident(name: &str) -> String {
    let s = naming::snake(name);
    if KEYWORDS.contains(&s.as_str()) {
        format!("{s}_")
    } else {
        s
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

/// The ctypes class of a struct (`margen_event_init` is `EventInitC`).
fn struct_class(c: &str) -> String {
    let base: String = c.trim_start_matches("margen_").split('_').map(naming::wk_ucfirst).collect();
    format!("{base}C")
}

/// The ctypes type of a C type, as the C emitter spells it.
fn ctype(c: &str) -> String {
    if c.ends_with('*') {
        return "c_void_p".into();
    }
    match c {
        "void" => "None",
        "bool" => "c_bool",
        "int8_t" => "c_int8",
        "uint8_t" => "c_uint8",
        "int16_t" => "c_int16",
        "uint16_t" => "c_uint16",
        "int32_t" | "margen_status" => "c_int32",
        "uint32_t" => "c_uint32",
        "int64_t" => "c_int64",
        "uint64_t" => "c_uint64",
        "float" => "c_float",
        "double" => "c_double",
        "margen_str" => "Str",
        "margen_string" => "OwnedString",
        c if c.ends_with("_slice") => "Slice",
        c if c.ends_with("_array") => "Array",
        c if c.starts_with("margen_optional_") => return format!("Optional{}", naming::wk_ucfirst(c.trim_start_matches("margen_optional_"))),
        c => return struct_class(c),
    }
    .into()
}

/// [`ctype`], with enumerations as the `int` they are in C.
fn ctype_of(t: &Ty, c: &str) -> String {
    match t {
        Ty::Enum(_) => "c_int32".into(),
        _ => ctype(c),
    }
}

/// The class of the ctypes object that receives a result of type `t`, as web.py names it. The structs of unions are in
/// `_web_abi`, which web.py imports as `abi`; the others it imports by name.
fn result_class(t: &Ty, c: &str) -> String {
    let class = ctype_of(t, c);
    if class == struct_class(c) { format!("abi.{class}") } else { class }
}

/// The expression that converts the Python value `x` for a parameter or member of type `t`. `omittable`: `None` stands for
/// an argument that was left out, or for null.
fn arg(t: &Ty, x: &str, omittable: bool) -> String {
    let (nullable, inner) = match t {
        Ty::Nullable(i) => (true, &**i),
        i => (false, i),
    };
    let optional = nullable || omittable;
    match inner {
        Ty::Str { null_to_empty: true, .. } if !optional => format!("str_or_empty_arg({x})"),
        Ty::Str { .. } if optional => format!("optional_str_arg({x})"),
        Ty::Str { .. } => format!("str_arg({x})"),
        Ty::Bool if optional => format!("OptionalBool.make({x})"),
        Ty::Bool => format!("bool({x})"),
        Ty::Int(k) if optional => format!("Optional{}.make({x})", naming::wk_ucfirst(k.rust())),
        Ty::Int(_) => format!("integer({x})"),
        Ty::Float { double, .. } if optional => format!("Optional{}.make({x})", if *double { "F64" } else { "F32" }),
        Ty::Float { .. } => format!("number({x})"),
        Ty::Interface(n) if optional => format!("optional_handle_arg({x}, {n})"),
        Ty::Interface(n) => format!("handle_arg({x}, {n})"),
        Ty::CallbackInterface(n) => format!("{}.arg({x})", table(n)),
        Ty::Callback(n) => format!("{}.arg({x})", table(n)),
        Ty::Enum(n) => format!("{}.arg({x})", table(n)),
        Ty::Dictionary(n) if optional => format!("{}.optional_arg({x})", table(n)),
        Ty::Dictionary(n) => format!("{}.arg({x})", table(n)),
        Ty::Union(u) if optional => format!("{}.optional_arg({x})", union_table(u)),
        Ty::Union(u) => format!("{}.arg({x})", union_table(u)),
        Ty::Sequence(e) if nullable => format!("nullable_list_arg({x}, lambda x: {})", arg(&Ty::Sequence(e.clone()), "x", false)),
        Ty::Sequence(e) => match &**e {
            Ty::Str { .. } => format!("str_slice_arg({x})"),
            Ty::Interface(n) => format!("handle_slice_arg({x}, {n})"),
            Ty::Union(u) => format!("{}.slice_arg({x})", union_table(u)),
            Ty::Dictionary(n) => format!("dictionary_slice_arg({}, {x})", table(n)),
            e => format!("number_slice_arg({x}, {})", ctype(&abi::scalar(e))),
        },
        Ty::Undefined | Ty::Nullable(_) => unreachable!("not a parameter type"),
    }
}

/// The expression that converts the C result `x` (a plain ctypes value or a struct) of type `t`.
fn result(t: &Ty, x: &str) -> String {
    let (nullable, inner) = match t {
        Ty::Nullable(i) => (true, &**i),
        i => (false, i),
    };
    match inner {
        Ty::Str { .. } if nullable => format!("take_nullable_string({x})"),
        Ty::Str { .. } => format!("take_string({x})"),
        Ty::Interface(n) => format!("wrap({x}, {n})"),
        Ty::Enum(n) => format!("{}.values[{x}]", table(n)),
        Ty::Union(u) => format!("{}.take({x})", union_table(u)),
        Ty::Sequence(_) if nullable => format!("take_nullable_list({x}, lambda array: {})", result(inner, "array")),
        Ty::Sequence(e) => match &**e {
            Ty::Str { .. } => format!("take_string_array({x})"),
            Ty::Interface(n) => format!("take_handle_array({x}, {n}, _c.{}_free)", abi::array(e)),
            Ty::Dictionary(n) if n == "ComputedKeyframe" => format!("keyframes_from({}.take_list({x}, _c.{}_free))", result_table(n), abi::array(e)),
            Ty::Dictionary(n) => format!("{}.take_list({x}, _c.{}_free)", result_table(n), abi::array(e)),
            _ => unreachable!("no function returns this sequence"),
        },
        Ty::Dictionary(n) if nullable => format!("{}.take({x}) if {x}.{}.data else None", result_table(n), abi::null_mark(n)),
        Ty::Dictionary(n) => format!("{}.take({x})", result_table(n)),
        _ if nullable => format!("take_optional({x})"),
        _ => x.to_string(),
    }
}

/// The conversion of a member of a returned dictionary, as a function. The struct stays the owner of what the member points to.
fn copied(t: &Ty) -> String {
    let nullable = t.is_nullable();
    match t.inner() {
        Ty::Str { .. } if nullable => "copy_nullable_string".into(),
        Ty::Str { .. } => "copy_string".into(),
        Ty::Interface(n) => format!("lambda x: {n}._borrow(x)"),
        Ty::Enum(n) => format!("{}.values.__getitem__", table(n)),
        Ty::Union(u) => format!("lambda x: copy_union({}, x)", union_table(u)),
        Ty::Sequence(e) => match &**e {
            Ty::Interface(n) => format!("lambda x: {n}._borrow_all(x)"),
            Ty::Dictionary(n) => format!("lambda x: {}.copy_list(x)", result_table(n)),
            Ty::Float { double: true, .. } => "copy_numbers".into(),
            e => unreachable!("no returned dictionary has a list of {e}"),
        },
        _ if nullable => "take_optional".into(),
        _ => "None".into(),
    }
}

/// Is a result of this type read from the ctypes object's `value` (a number or an address), not a struct?
fn is_simple(t: &Ty) -> bool {
    match t {
        Ty::Nullable(x) => matches!(**x, Ty::Interface(_)),
        t => matches!(t, Ty::Bool | Ty::Int(_) | Ty::Float { .. } | Ty::Enum(_) | Ty::Interface(_)),
    }
}

/// The type of a value in the stubs. `out`: a result (lists are `list`), not an argument (any sequence).
fn hint(t: &Ty, out: bool) -> String {
    match t {
        t if is_keyframes(t) && !out => "Iterable[Keyframe] | PropertyIndexedKeyframes | None".into(),
        Ty::Undefined => "None".into(),
        Ty::Bool => "bool".into(),
        Ty::Int(_) => "int".into(),
        Ty::Float { .. } => "float".into(),
        Ty::Str { null_to_empty: true, .. } if !out => "str | None".into(),
        Ty::Str { .. } => "str".into(),
        Ty::Interface(n) | Ty::CallbackInterface(n) | Ty::Dictionary(n) | Ty::Enum(n) | Ty::Callback(n) => match n.as_str() {
            "NodeFilter" => "Callable[[Node], int]".into(),
            _ => n.clone(),
        },
        Ty::Sequence(e) if out => format!("builtins.list[{}]", hint(e, out)),
        Ty::Sequence(e) => format!("Sequence[{}]", hint(e, out)),
        Ty::Union(u) => u.members.iter().map(|x| hint(x, out)).collect::<Vec<_>>().join(" | "),
        Ty::Nullable(x) => format!("{} | None", hint(x, out)),
    }
}

/// An IDL default as a Python literal.
pub(crate) fn literal(v: &Value) -> String {
    match v.to_string().as_str() {
        "true" => "True".into(),
        "false" => "False".into(),
        "null" | "{}" => "None".into(),
        "NaN" => "float(\"nan\")".into(),
        "[]" => "()".into(),
        s => s.to_string(),
    }
}

/// Is the last parameter an options dictionary that may be left out? Its members are keyword arguments then. Not when an
/// earlier parameter is the same dictionary: `DOMQuad(p1, p2, p3, p4)` takes four points, and the last is one like the others.
pub(crate) fn keyword_dictionary(f: &Function) -> Option<&Param> {
    let (last, earlier) = f.params.split_last()?;
    let Ty::Dictionary(name) = last.ty.inner() else { return None };
    let one_of_several = earlier.iter().any(|p| matches!(p.ty.inner(), Ty::Dictionary(other) if other == name));
    ((last.optional || f.kind == FnKind::Constructor) && !one_of_several).then_some(last)
}

/// Is the last parameter `(double or SomeOptions)`, where a number stands for one of the options? The options can be keyword
/// arguments then too: `element.animate(keyframes, 300)` and `element.animate(keyframes, duration=300, fill="both")`.
fn number_or_dictionary(f: &Function) -> Option<(&Param, &str)> {
    let p = f.params.last().filter(|p| p.optional)?;
    let Ty::Union(u) = p.ty.inner() else { return None };
    match u.members.as_slice() {
        [Ty::Float { .. }, Ty::Dictionary(d)] => Some((p, d)),
        _ => None,
    }
}

/// The statements that call `f` and return its result, indented by `pad`.
fn call(o: &mut String, f: &Function, pad: &str, constructor: bool) {
    let mut args: Vec<String> = Vec::new();
    if needs_document_of_event(f) {
        args.push("document_of_event(self)".into());
    } else if f.explicit_document {
        args.push("handle_arg(document, Document)".into());
    }
    if !f.is_static && f.kind != FnKind::Constructor {
        args.push("self._ptr".into());
    }
    let dict = keyword_dictionary(f).map(|p| p.idl_name.clone());
    for p in &f.params {
        let x = if Some(&p.idl_name) == dict.as_ref() { "options".to_string() } else { param_name(f, p) };
        let x = match number_or_dictionary(f) {
            Some((last, _)) if last.idl_name == p.idl_name => format!("value_or_members({x}, members)"),
            _ if is_keyframes(&p.ty) => {
                let place = if f.kind == FnKind::Constructor { "document" } else { "self" };
                format!("keyframes_arg({x}, lambda easing: check_easing({place}, easing))")
            }
            _ if f.is_date() => format!("milliseconds_of({x})"),
            _ => x,
        };
        args.push(arg(&p.ty, &x, p.omittable()));
    }
    let finish = |x: &str| match f.is_date() {
        _ if constructor => format!("wrap_new({x}, cls)"),
        true => format!("date_of({})", result(&f.ret, x)),
        false => result(&f.ret, x),
    };
    if !f.status {
        let c = format!("_c.{}({})", f.c_name, args.join(", "));
        let _ = match f.ret {
            Ty::Undefined => writeln!(o, "{pad}{c}"),
            _ => writeln!(o, "{pad}return {}", finish(&c)),
        };
    } else if f.ret == Ty::Undefined {
        let _ = writeln!(o, "{pad}check(_c.{}({}))", f.c_name, args.join(", "));
    } else {
        args.push("byref(result)".into());
        let _ = writeln!(o, "{pad}result = {}()", result_class(&f.ret, &abi::c_out(&f.ret)));
        let _ = writeln!(o, "{pad}check(_c.{}({}))", f.c_name, args.join(", "));
        let _ = writeln!(o, "{pad}return {}", finish(if is_simple(&f.ret) { "result.value" } else { "result" }));
    }
}

/// The Python name of a parameter. A parameter of an operation that also takes keyword arguments from a dictionary cannot
/// have the name of one of the names the body uses.
fn param_name(f: &Function, p: &Param) -> String {
    let n = ident(&p.idl_name);
    match n.as_str() {
        // The document that the constructor of the longest overload takes is what the shorter one calls differently.
        "document" if f.kind == FnKind::Constructor && !f.explicit_document => n,
        "self" | "cls" | "result" | "document" => format!("{n}_"),
        "options" if keyword_dictionary(f).is_some() => format!("{n}_"),
        _ => n,
    }
}

/// The parameter list of `f` for the module (`stub`: false) or the stubs. `extra`: how many leading parameters every
/// overload has; the ones after are marked `MISSING` when left out.
pub(crate) fn parameters(s: &Scope, f: &Function, stub: bool, common: usize) -> Vec<String> {
    let mut out: Vec<String> = Vec::new();
    if f.explicit_document && !needs_document_of_event(f) {
        out.push(if stub { "document: Document".into() } else { "document".into() });
    }
    let dict = keyword_dictionary(f).map(|p| p.idl_name.clone());
    for (i, p) in f.params.iter().enumerate() {
        let n = param_name(f, p);
        if Some(&p.idl_name) == dict.as_ref() {
            if !stub {
                out.push("**options".into());
                continue;
            }
            let Ty::Dictionary(d) = p.ty.inner() else { unreachable!() };
            out.extend(keyword_members(s, d));
            continue;
        }
        if p.variadic {
            let Ty::Sequence(e) = &p.ty else { unreachable!("a variadic parameter is a sequence") };
            out.push(if stub { format!("*{n}: {}", hint(e, false)) } else { format!("*{n}") });
            continue;
        }
        // A plain value's default is a literal; every other default is applied by the engine when None is passed.
        let default = match &p.default {
            _ if !p.optional => None,
            Some(v) if !p.omittable() => Some(literal(v)),
            _ => Some("None".to_string()),
        };
        out.push(if stub {
            let mut t = hint(&p.ty, false);
            if default.as_deref() == Some("None") && !t.ends_with("| None") {
                t.push_str(" | None");
            }
            match default {
                Some(d) => format!("{n}: {t} = {d}"),
                None => format!("{n}: {t}"),
            }
        } else {
            match default {
                Some(d) => format!("{n}={d}"),
                None if i >= common => format!("{n}=MISSING"),
                None => n,
            }
        });
    }
    if let Some((_, d)) = number_or_dictionary(f) {
        if stub {
            out.extend(keyword_members(s, d));
        } else {
            out.push("**members".into());
        }
    }
    out
}

/// The members of a dictionary as keyword arguments in the stubs, after a `*`.
fn keyword_members(s: &Scope, d: &str) -> Vec<String> {
    let fields = s.dict_fields(d);
    let mut out: Vec<String> = Vec::new();
    if !fields.is_empty() {
        out.push("*".into());
    }
    // Required members first, as Python readers expect; order does not matter for keywords.
    for f in fields.iter().filter(|f| f.required).chain(fields.iter().filter(|f| !f.required)) {
        let t = hint(&f.ty, false);
        out.push(match (&f.required, &f.default) {
            (true, _) => format!("{}: {t}", ident(&f.idl_name)),
            (_, Some(v)) if literal(v) != "None" => format!("{}: {t} = {}", ident(&f.idl_name), literal(v)),
            _ if f.null_is_not_absent() => format!("{}: {t} = ...", ident(&f.idl_name)),
            _ if t.ends_with("| None") => format!("{}: {t} = None", ident(&f.idl_name)),
            _ => format!("{}: {t} | None = None", ident(&f.idl_name)),
        });
    }
    out
}

pub(crate) fn doc(f: &Function) -> String {
    let mut d = format!("`{}`", f.idl.replace('\n', " ").trim_end_matches(';'));
    if needs_document_of_event(f) {
        d.push_str(", measured from the time origin of the target's document");
    }
    d.replace('\\', "\\\\").replace("\"\"\"", "'''")
}

/// One method, for every overload of it: the longest signature, and a test for each argument only some overloads have.
fn method(o: &mut String, s: &Scope, name: &str, fs: &[&Function]) {
    let constructor = fs[0].kind == FnKind::Constructor;
    let longest = fs.last().expect("a method has a function");
    if let [options, values] = fs {
        if !constructor && !values.is_static && !is_beginning_of(options, values) && (differs_in_count(options, values) || object_or_dictionary(options, values)) && options.params.len() == 1 && keyword_dictionary(options).is_some() {
            return options_or_values(o, name, options, values);
        }
    }
    for f in &fs[..fs.len() - 1] {
        // The dispatch reads the longest overload's names and looks at the first argument that the shorter one lacks.
        assert!(
            is_beginning_of(f, longest) || (constructor && differs_in_count(f, longest)),
            "{name}: these overloads need a dispatch by type, which emit_python does not write"
        );
    }
    // Of a constructor, the document can be an argument that only some overloads have.
    let given = |f: &Function| f.params.len() + usize::from(f.explicit_document);
    let common = given(fs[0]) - usize::from(longest.explicit_document);
    let mut params = parameters(s, longest, false, common);
    // An argument that the shortest overload lets the program leave out can be left out.
    let first_own = usize::from(longest.explicit_document && !needs_document_of_event(longest));
    if fs.len() > 1 && is_beginning_of(fs[0], longest) {
        for (i, p) in fs[0].params.iter().enumerate().filter(|(i, p)| p.optional && !longest.params[*i].optional) {
            assert!(p.omittable() || value_is_null(&p.default), "{name}: the default of {} is not None", p.idl_name);
            params[first_own + i].push_str("=None");
        }
    }
    let (decorator, first) = match (constructor, longest.is_static) {
        (true, _) => ("", "cls"),
        (_, true) => ("    @staticmethod\n", ""),
        _ => ("", "self"),
    };
    if !first.is_empty() {
        params.insert(0, first.into());
    }
    let py = if constructor { "__new__".to_string() } else { method_name(name) };
    let _ = writeln!(o, "\n{decorator}    def {py}({}):", params.join(", "));
    let _ = writeln!(o, "        \"\"\"{}\"\"\"", fs.iter().map(|f| doc(f)).collect::<Vec<_>>().join("; "));
    for (i, f) in fs.iter().enumerate() {
        if i + 1 == fs.len() {
            call(o, f, "        ", constructor);
            continue;
        }
        // Left out: the first argument that this overload does not have.
        let next = &longest.params[given(f) - usize::from(longest.explicit_document)];
        let test = match keyword_dictionary(longest) {
            Some(p) if p.idl_name == next.idl_name => "not options".to_string(),
            _ => format!("{} is MISSING", param_name(longest, next)),
        };
        let _ = writeln!(o, "        if {test}:");
        // The names of the longest overload are the ones in scope.
        let document = longest.explicit_document.then(|| "document".to_string());
        let names = document.into_iter().chain(longest.params.iter().map(|p| p.idl_name.clone()));
        let mut shorter = (*f).clone();
        for (a, b) in shorter.params.iter_mut().zip(names.skip(usize::from(f.explicit_document))) {
            a.idl_name = b;
        }
        call(o, &shorter, "            ", constructor);
        if f.ret == Ty::Undefined {
            o.push_str("            return\n");
        }
    }
}

/// A method that takes either an options dictionary, which is keyword arguments in Python, or plain values:
/// `scroll(top=100)` and `scroll(0, 100)`.
fn options_or_values(o: &mut String, name: &str, options: &Function, values: &Function) {
    let names: Vec<String> = values.params.iter().map(|p| param_name(values, p)).collect();
    let parameters = names.iter().map(|n| format!("{n}=MISSING")).collect::<Vec<_>>().join(", ");
    let test = |joint: &str| names.iter().map(|n| format!("{n} is MISSING")).collect::<Vec<_>>().join(joint);
    let _ = writeln!(o, "\n    def {}(self, {parameters}, **options):", method_name(name));
    let _ = writeln!(o, "        \"\"\"{}; {}\"\"\"", doc(options), doc(values));
    let _ = writeln!(o, "        if {}:", test(" and "));
    call(o, options, "            ", false);
    if options.ret == Ty::Undefined {
        o.push_str("            return\n");
    }
    let _ = writeln!(o, "        if options or {}:", test(" or "));
    let _ = writeln!(o, "            raise TypeError(\"{} takes {}, or keyword arguments\")", method_name(name), names.join(" and "));
    call(o, values, "        ", false);
}

pub(crate) fn method_name(web: &str) -> String {
    match web {
        "toString" => "__str__".into(),
        w => ident(w),
    }
}

/// The conversion of a dictionary's or a union's member as a function: the C value to store.
fn converter(t: &Ty) -> String {
    match t {
        Ty::Bool => "bool".into(),
        Ty::Int(_) => "integer".into(),
        Ty::Float { .. } => "number".into(),
        Ty::Str { null_to_empty: false, .. } => "str_arg".into(),
        Ty::Enum(n) => format!("{}.arg", table(n)),
        // A lambda, because the class or the description it names may be defined further down.
        Ty::Dictionary(n) => format!("lambda x: {}.make(x)", table(n)),
        t => format!("lambda x: {}", arg(t, "x", false)),
    }
}

fn abi_module(s: &Scope) -> String {
    let mut o = String::new();
    let _ = writeln!(o, "\"\"\"The C ABI of the web APIs for ctypes: the structs of the web API's headers (margen/dom.h and the others) and the signature of\nevery function.\n\n{}\n\"\"\"\n", emit_c::BANNER);
    o.push_str("import ctypes\nfrom ctypes import c_bool, c_double, c_float, c_int16, c_int32, c_size_t, c_uint16, c_uint32, c_void_p\n\n");
    o.push_str("from ._runtime import Array, OptionalBool, OptionalF64, OptionalU32, OwnedString, Slice, Str\n");
    let mut structs: BTreeMap<String, String> = BTreeMap::new();
    let mut unions: Vec<(String, Vec<(String, String)>)> = Vec::new();
    for (u, (input, out)) in &s.unions {
        if *input {
            unions.push((abi::union_c(u), u.members.iter().map(|t| (abi::union_field(t), union_member_c(t))).collect()));
        }
        if *out {
            unions.push((abi::union_result(u), u.members.iter().map(|t| (abi::union_field(t), abi::c_out(t))).collect()));
        }
    }
    for (c, fields) in unions {
        let class = struct_class(&c);
        let types: Vec<String> = fields.iter().map(|(_, t)| ctype(t)).collect();
        let _ = writeln!(o, "\n\nclass {class}(ctypes.Structure):\n    \"\"\"`{c}`: a tag and the value it names.\"\"\"\n");
        if types.iter().all(|t| *t == "c_void_p") {
            // ctypes does not classify a union inside a struct passed in registers; a pointer is a pointer whatever its name.
            let _ = writeln!(o, "    _fields_ = [(\"tag\", c_int32), (\"value\", c_void_p)]");
        } else {
            o.push_str("    class Value(ctypes.Union):\n        _fields_ = [");
            o.push_str(&fields.iter().zip(&types).map(|((n, _), t)| format!("(\"{n}\", {t})")).collect::<Vec<_>>().join(", "));
            o.push_str("]\n\n    _fields_ = [(\"tag\", c_int32), (\"value\", Value)]\n");
        }
        structs.insert(c, class);
    }
    for d in s.dicts_out() {
        let c = abi::dict_result(d);
        let class = struct_class(&c);
        let _ = writeln!(o, "\n\nclass {class}(ctypes.Structure):\n    \"\"\"`{c}`.\"\"\"\n\n    _fields_ = [");
        for (t, n, f) in emit_c::dict_result_fields(s.m, d) {
            let _ = writeln!(o, "        (\"{n}\", {}),", ctype_of(&f.ty, &t));
        }
        o.push_str("    ]\n");
        structs.insert(c, class);
    }
    for d in s.dicts_in() {
        let c = abi::dict(d);
        let class = struct_class(&c);
        let _ = writeln!(o, "\n\nclass {class}(ctypes.Structure):\n    \"\"\"`{c}`.\"\"\"\n\n    _fields_ = [\n        (\"struct_size\", c_size_t),");
        for (t, n, _, f) in emit_c::dict_fields(s.m, d) {
            let t = if n.starts_with("has_") && t == "bool" { "c_bool".into() } else { ctype_of(&f.ty, &t) };
            let _ = writeln!(o, "        (\"{n}\", {t}),");
        }
        o.push_str("    ]\n");
        structs.insert(c, class);
    }
    for c in &s.callbacks {
        let name = abi::callback(c);
        let class = struct_class(&name);
        let args: Vec<String> = emit_c::callback_params(s.m, c).iter().map(|(t, _)| ctype(t)).collect();
        let _ = writeln!(o, "\n\nclass {class}(ctypes.Structure):\n    \"\"\"`{name}`.\"\"\"\n");
        let _ = writeln!(o, "    Function = ctypes.CFUNCTYPE({}, c_void_p, {})", ctype(&emit_c::callback_ret(s.m, c)), args.join(", "));
        o.push_str("    _fields_ = [(\"invoke\", Function), (\"user_data\", c_void_p), (\"free_user_data\", c_void_p)]\n");
        structs.insert(name, class);
    }
    o.push_str("\n\n#: The structs above by their C names, for bindings/layout/check.py.\nSTRUCTS = {\n");
    for (c, class) in &structs {
        let _ = writeln!(o, "    \"{c}\": {class},");
    }
    o.push_str("}\n\n#: `function: (result type, argument types)`.\nSIGNATURES = {\n");
    let mut line = |name: &str, ret: &str, args: Vec<String>| {
        let _ = writeln!(o, "    \"{name}\": ({ret}, [{}]),", args.join(", "));
    };
    for h in s.class_order() {
        let c = abi::handle(&h);
        line(&format!("{c}_retain"), "c_void_p", vec!["c_void_p".into()]);
        line(&format!("{c}_release"), "None", vec!["c_void_p".into()]);
        if s.parent(&h).is_some() && crate::adapters::has_downcast(&h) {
            line(&format!("{c}_downcast"), "c_void_p", vec!["c_void_p".into()]);
        }
        if s.callback_interfaces.contains(&h) {
            line(&format!("{c}_new"), "c_void_p", vec!["c_void_p".into(); 3]);
        }
    }
    for d in s.dicts_in() {
        line(&format!("{}_default", abi::dict(d)), "None", vec!["c_void_p".into()]);
    }
    for d in s.dicts_out() {
        line(&format!("{}_clear", abi::dict_result(d)), "None", vec!["c_void_p".into()]);
    }
    let mut arrays: Vec<String> = Vec::new();
    for i in &s.functions {
        let f = &s.plan.functions[*i];
        if let Ty::Sequence(e) = f.ret.inner() {
            let name = abi::array(e);
            if !matches!(**e, Ty::Str { .. }) && !arrays.contains(&name) {
                line(&format!("{name}_free"), "None", vec!["Array".into()]);
                arrays.push(name);
            }
        }
        let mut args: Vec<String> = Vec::new();
        if f.explicit_document {
            args.push("c_void_p".into());
        }
        if !f.is_static && f.kind != FnKind::Constructor {
            args.push("c_void_p".into());
        }
        args.extend(f.params.iter().map(|p| ctype_of(&p.ty, &abi::c_in(&p.ty, p.omittable()))));
        let ret = if f.status {
            if f.ret != Ty::Undefined {
                args.push("c_void_p".into());
            }
            "c_int32".to_string()
        } else if f.ret == Ty::Undefined {
            "None".into()
        } else {
            ctype_of(&f.ret, &abi::c_out(&f.ret))
        };
        line(&f.c_name, &ret, args);
    }
    o.push_str("}\n");
    o
}

/// The C type of a union member: a dictionary is pointed to, everything else is held by value.
fn union_member_c(t: &Ty) -> String {
    match t {
        Ty::Dictionary(d) => format!("const {}*", abi::dict(d)),
        t => abi::c_in(t, false),
    }
}

/// How the runtime recognises the Python value for a union member.
fn member_kind(t: &Ty) -> &'static str {
    match t {
        Ty::Bool => "bool",
        Ty::Int(_) | Ty::Float { .. } => "number",
        Ty::Str { .. } => "string",
        Ty::Interface(_) => "interface",
        Ty::Dictionary(_) => "dictionary",
        Ty::Sequence(_) => "sequence",
        _ => unreachable!("not a union member type"),
    }
}

fn module(s: &Scope) -> String {
    let mut o = String::new();
    let _ = write!(
        o,
        r#""""The web's interfaces: `Document`, `Element`, `Event`, `CSSStyleSheet` and the rest, over the C functions of libmargen.

{}

Names are the web's in snake_case (`querySelector` is `query_selector`); class names are the web's. What each member does
is what the web platform specifies. An options dictionary at the end of a call is given as keyword arguments
(`Event("click", bubbles=True)`), any other dictionary as a `dict`; enumerations are strings; a callback is any callable.
A failing call raises `margen.DOMException` or a subclass. The types are in web.pyi.
"""

from ctypes import byref, c_bool, c_double, c_float, c_int16, c_int32, c_uint16, c_uint32, c_void_p
from typing import Callable, Literal

from . import _web_abi as abi
from ._css_properties import CSSPropertyAttributes
from ._runtime import (
    MISSING, Array, Callback, CallbackInterface, Dictionary, Enumeration, Handle, Library, Named, OptionalBool, OptionalF64,
    OptionalU32, OwnedString, UnionType, check, date_of, document_of_event, handle_arg, handle_slice_arg, integer, list_iter, list_item, milliseconds_of, nullable_list_arg, number, number_slice_arg,
    optional_handle_arg, optional_str_arg, str_arg, str_or_empty_arg, str_slice_arg, take_handle_array, take_nullable_list, take_nullable_string, take_optional, take_string, take_string_array, wrap, wrap_new,
)
from ._keyframes import ComputedKeyframe, Keyframe, PropertyIndexedKeyframes, keyframes_arg, keyframes_from
from ._results import ResultDictionary, copy_nullable_string, copy_numbers, copy_string, copy_union, dictionary_slice_arg, value_or_members

_c = Library(abi.SIGNATURES)
"#,
        emit_c::BANNER
    );
    o.push_str("\n# Enumerations: strings in Python, numbers in C.\n");
    for e in &s.enums {
        let values = s.m.enums[e].values.iter().map(|v| crate::emit_api::quote(v)).collect::<Vec<_>>().join(", ");
        let _ = writeln!(o, "{e} = Literal[{values}]\n{} = Enumeration(\"{e}\", ({values},))", table(e));
    }
    o.push_str("\n# Dictionaries: plain dicts in Python (these names exist to spell one out: `EventInit(bubbles=True)`).\n");
    for d in s.dict_types() {
        let _ = writeln!(o, "\n\nclass {d}(dict):\n    \"\"\"`dictionary {d}`\"\"\"\n\n    __slots__ = ()\n\n");
    }
    for d in s.dicts_in() {
        let _ = writeln!(o, "{} = Dictionary(_c, \"{d}\", abi.{}, \"{}_default\", {{", table(d), struct_class(&abi::dict(d)), abi::dict(d));
        for f in s.dict_fields(d) {
            let flag = f.has_flag();
            let c_type = emit_c::dict_fields(s.m, d).into_iter().find(|(_, n, _, _)| *n == f.c_name).map(|(t, ..)| t).unwrap_or_default();
            let nullable = matches!(f.ty, Ty::Nullable(_));
            let _ = writeln!(
                o,
                "    \"{}\": (\"{}\", {}, {}, {}, {}, {}),",
                ident(&f.idl_name),
                f.c_name,
                converter(&f.ty),
                if f.required { "True" } else { "False" },
                if flag { format!("\"has_{}\"", f.c_name) } else { "None".into() },
                if nullable { "True" } else { "False" },
                if c_type.ends_with('*') && matches!(f.ty.inner(), Ty::Dictionary(_) | Ty::Union(_)) { "True" } else { "False" },
            );
        }
        o.push_str("})\n");
    }
    o.push_str("\n# Unions: the Python value's own type chooses the member.\n");
    for (u, (input, out)) in &s.unions {
        let argument = if *input { format!("abi.{}", struct_class(&abi::union_c(u))) } else { "None".into() };
        let _ = writeln!(o, "{} = UnionType(\"{}\", {argument}, (", union_table(u), hint(&Ty::Union(u.clone()), false));
        for t in &u.members {
            let class = match t {
                Ty::Interface(n) => format!("lambda: {n}"),
                _ => "None".into(),
            };
            let take = if *out { format!("lambda x: {}", result(t, "x")) } else { "None".into() };
            let _ = writeln!(o, "    (\"{}\", \"{}\", {class}, {}, {take}),", member_kind(t), abi::union_field(t), converter(t));
        }
        o.push_str("))\n");
    }
    o.push_str("\n# Dictionaries that a member returns: plain dicts. A member that the engine left out is not there.\n");
    for d in s.dicts_out() {
        let r = abi::dict_result(d);
        let _ = writeln!(o, "{} = ResultDictionary(_c, \"{r}_clear\", {{", result_table(d));
        for (_, n, f) in emit_c::dict_result_fields(s.m, d) {
            let optional = if !f.required && f.default.is_none() { "True" } else { "False" };
            let _ = writeln!(o, "    \"{}\": (\"{n}\", {}, {optional}),", ident(&f.idl_name), copied(&f.ty));
        }
        o.push_str("})\n");
    }
    if s.dicts.contains_key("Keyframe") {
        o.push_str(
            r#"

def check_easing(place, easing):
    """Raises the web's TypeError for an easing that is not one: an effect without a target takes it or refuses it. `place`
    is the document, or what the keyframes are given to."""
    node = place.target if isinstance(place, KeyframeEffect) else place
    if node is not None:
        KeyframeEffect(node.owner_document or node, None, None, easing=easing)

"#,
        );
    }
    o.push_str("\n# Callbacks: any callable. What the engine passes is converted before the call.\n");
    for c in &s.callback_interfaces {
        let ops = emit_c::callback_interface_ops(s.m, c);
        let (_, op, ret, params) = &ops[0];
        let args = params.iter().map(|(_, _, t)| ctype(&abi::c_borrowed(t))).collect::<Vec<_>>().join(", ");
        let convert = params.iter().map(|(_, n, t)| borrowed(t, n)).collect::<Vec<_>>().join(", ");
        let names = params.iter().map(|(_, n, _)| n.clone()).collect::<Vec<_>>().join(", ");
        let _ = writeln!(
            o,
            "{} = CallbackInterface(_c, \"{c}\", \"{}\", \"{}\", {}, ({args},), lambda {names}: ({convert},))",
            table(c),
            abi::handle(c),
            ident(op),
            ctype(ret)
        );
    }
    for c in &s.callbacks {
        let args = s.callback_args(c);
        let convert = args.iter().map(|(n, t)| borrowed(t, n)).collect::<Vec<_>>().join(", ");
        let names = args.iter().map(|(n, _)| n.clone()).collect::<Vec<_>>().join(", ");
        let _ = writeln!(o, "{} = Callback(\"{c}\", abi.{}, lambda {names}: ({convert},))", table(c), struct_class(&abi::callback(c)));
    }
    let mut all: Vec<String> = s.enums.iter().cloned().chain(s.dict_types().into_iter().map(String::from)).chain(s.callbacks.iter().cloned()).collect();
    for c in s.classes() {
        all.push(c.clone());
        class(&mut o, s, &c);
    }
    // Their types are written by hand and imported.
    all.extend(KEYFRAMES.iter().filter(|k| **k != "KeyframeProperty" && s.dicts.contains_key(**k)).map(|k| k.to_string()));
    all.sort();
    let _ = writeln!(o, "\n\n{}\n", "# The types of callables, for annotations.");
    for c in s.callback_interfaces.iter().filter(|c| !s.constants.iter().any(|i| s.plan.constants[*i].0 == **c)) {
        let _ = writeln!(o, "{c} = Callable[[Event], object]");
    }
    for c in &s.callbacks {
        let _ = writeln!(o, "{c} = Callable[[{}], object]", s.callback_args(c).iter().map(|(_, t)| hint(t, true).replace("builtins.list[", "list[")).map(|t| if t.starts_with("list[") { "list".into() } else { t }).collect::<Vec<_>>().join(", "));
    }
    let _ = writeln!(o, "\n__all__ = [\n    {},\n]", all.iter().map(|n| format!("\"{n}\"")).collect::<Vec<_>>().join(",\n    "));
    o
}

/// A callback's argument, which the engine lends for the call: a handle gets a reference of its own.
fn borrowed(t: &Ty, x: &str) -> String {
    match t.inner() {
        Ty::Interface(n) => format!("{n}._borrow({x})"),
        Ty::Sequence(e) => match &**e {
            Ty::Interface(n) => format!("{n}._borrow_all({x})"),
            _ => unreachable!("no callback takes this sequence"),
        },
        _ => x.to_string(),
    }
}

fn class(o: &mut String, s: &Scope, name: &str) {
    let constants = s.constants_of(name);
    if s.callback_interfaces.iter().any(|c| c == name) {
        if constants.is_empty() {
            return; // only a type: see the aliases at the end of the module
        }
        let _ = writeln!(o, "\n\nclass {name}:\n    \"\"\"The constants of `{name}`. Where the web takes a `{name}`, pass a callable.\"\"\"\n\n    __slots__ = ()");
    } else if !s.handle_set.contains(name) {
        let _ = writeln!(o, "\n\nclass {name}:\n    \"\"\"`namespace {name}`\"\"\"\n\n    __slots__ = ()");
    } else {
        let parent = s.parent(name);
        let c = abi::handle(name);
        let base = match (&parent, name) {
            (Some(p), "CSSStyleProperties") => format!("CSSPropertyAttributes, {p}"),
            (Some(p), _) => p.clone(),
            (None, "DOMStringMap") => "Named, Handle".into(),
            (None, _) => "Handle".into(),
        };
        let idl = match &parent {
            Some(p) => format!("interface {name} : {p}"),
            None => format!("interface {name}"),
        };
        let _ = writeln!(o, "\n\nclass {name}({base}):\n    \"\"\"`{idl}`\"\"\"\n\n    __slots__ = ()\n    _library = _c\n    _c_name = \"{c}\"");
        if parent.is_some() && crate::adapters::has_downcast(name) {
            let _ = writeln!(o, "    _downcast_name = \"{c}_downcast\"");
        }
    }
    if !constants.is_empty() {
        o.push('\n');
        for (n, v) in constants {
            let _ = writeln!(o, "    {n} = {v}");
        }
    }
    for (web, g) in s.members(name) {
        if let Some(f) = g.getter {
            let _ = writeln!(o, "\n    @property\n    def {}(self):\n        \"\"\"{}\"\"\"", ident(&web), doc(f));
            call(o, f, "        ", false);
            if let Some(to) = s.forwarded(f) {
                let n = ident(&web);
                let _ = writeln!(o, "\n    @{n}.setter\n    def {n}(self, value):\n        self.{n}.{} = value", ident(&to.idl_name));
            }
        }
        if let Some(f) = g.setter {
            let n = ident(&web);
            let _ = writeln!(o, "\n    @{n}.setter\n    def {n}(self, value):");
            let mut f = f.clone();
            f.params[0].idl_name = "value".into();
            call(o, &f, "        ", false);
        }
        if !g.operations.is_empty() {
            method(o, s, &web, &g.operations);
        }
    }
    if crate::plan::has_pairs(name) {
        pairs(o);
    }
    if s.list_item(name).is_some() {
        o.push_str("\n    def __len__(self):\n        return self.length\n\n    def __getitem__(self, position):\n        return list_item(self, position)\n\n    def __iter__(self):\n        return list_iter(self)\n");
        if s.m.ancestors(name).iter().any(|a| a == "Node" || a == "CSSRule") {
            o.push_str("\n    def __bool__(self):\n        return True   # an element or a rule with an empty list is still something\n");
        }
    }
}

/// `entries()` and iteration of an interface whose names and values have functions.
fn pairs(o: &mut String) {
    o.push_str("\n    def entries(self):\n        \"\"\"The entries: a name and its value each.\"\"\"\n        return list(zip(self.keys(), self.values()))\n\n    def __iter__(self):\n        return iter(self.entries())\n");
}

fn stub_method(o: &mut String, s: &Scope, interface: &str, name: &str, fs: &[&Function]) {
    let overload = if fs.len() > 1 { "    @overload\n" } else { "" };
    // The overloads of one method must stand together, so the calls come first and then their `_async` variants.
    for asynchronous in [false, true] {
        for f in fs {
            let mut params = parameters(s, f, true, usize::MAX);
            let constructor = f.kind == FnKind::Constructor;
            let decorator = if f.is_static && !constructor { "    @staticmethod\n" } else { "" };
            if !f.is_static || constructor {
                params.insert(0, "self".into());
            }
            let py = if constructor { "__init__".to_string() } else { method_name(name) };
            let ret = if constructor { "None".to_string() } else { hint(&f.ret, true) };
            let p = params.join(", ");
            let ignore = if s.widens_parent(interface, name, f) { "  # type: ignore[override]" } else { "" };
            if !asynchronous {
                let _ = writeln!(o, "{overload}{decorator}    def {py}({p}) -> {ret}:{ignore}\n        \"\"\"{}\"\"\"", doc(f));
            } else if !f.is_static && !constructor && !py.starts_with("__") {
                let _ = writeln!(o, "{overload}    async def {py}_async({p}) -> {ret}: ...{ignore}");
            }
        }
    }
}

fn stubs(s: &Scope) -> String {
    let mut o = String::new();
    let _ = writeln!(o, "\"\"\"The types of `margen.web`.\n\n{}\n\"\"\"\n", emit_c::BANNER);
    o.push_str("from __future__ import annotations\n\nimport builtins\nfrom collections.abc import Callable, Iterable, Iterator, Sequence\nfrom datetime import datetime\nfrom typing import Final, Literal, TypedDict, overload\n\nfrom typing_extensions import Required, Self\n\nfrom ._animations import AnimationFuture\nfrom ._css_properties import CSSPropertyAttributes\nfrom ._keyframes import ComputedKeyframe as ComputedKeyframe, Keyframe as Keyframe, PropertyIndexedKeyframes as PropertyIndexedKeyframes\n\n");
    for e in &s.enums {
        let _ = writeln!(o, "{e} = Literal[{}]", s.m.enums[e].values.iter().map(|v| crate::emit_api::quote(v)).collect::<Vec<_>>().join(", "));
    }
    for c in &s.callback_interfaces {
        let (_, _, ret, params) = &emit_c::callback_interface_ops(s.m, c)[0];
        if !s.constants.iter().any(|i| s.plan.constants[*i].0 == *c) {
            let ret = if ret == "void" { "object" } else { "int" };
            let _ = writeln!(o, "{c} = Callable[[{}], {ret}]", params.iter().map(|(_, _, t)| hint(t, true)).collect::<Vec<_>>().join(", "));
        }
    }
    for c in &s.callbacks {
        let _ = writeln!(o, "{c} = Callable[[{}], object]", s.callback_args(c).iter().map(|(_, t)| hint(t, true)).collect::<Vec<_>>().join(", "));
    }
    for d in s.dict_types() {
        let _ = writeln!(o, "\nclass {d}(TypedDict, total=False):\n    \"\"\"`dictionary {d}`: a dict with these keys. A key left out takes its default.\"\"\"");
        for f in s.dict_fields(d) {
            let t = hint(&f.ty, false);
            let _ = writeln!(o, "    {}: {}", ident(&f.idl_name), if f.required { format!("Required[{t}]") } else { t });
        }
    }
    for name in s.classes() {
        let constants = s.constants_of(&name);
        let callback = s.callback_interfaces.contains(&name);
        if callback && constants.is_empty() {
            continue;
        }
        let base = match (s.parent(&name), name.as_str()) {
            (Some(p), "CSSStyleProperties") => format!("({p}, CSSPropertyAttributes)"),
            (Some(p), _) => format!("({p})"),
            _ => String::new(),
        };
        let _ = writeln!(o, "\nclass {name}{base}:\n    \"\"\"`{name}`\"\"\"");
        for (n, v) in constants {
            let _ = writeln!(o, "    {n}: Final = {v}");
        }
        if callback {
            continue;
        }
        if s.parent(&name).is_some() && crate::adapters::has_downcast(&name) {
            let root = s.root(&name);
            let _ = writeln!(o, "    @classmethod\n    def downcast(cls, object: {root}) -> Self | None:\n        \"\"\"`object` as this interface, or None if it is not one.\"\"\"");
        }
        if name == "Animation" {
            for (promise, says) in PROMISES_OF_ANIMATION {
                let _ = writeln!(o, "    @property\n    def {promise}(self) -> AnimationFuture:\n        \"\"\"{says} Fails with `AbortError` when it is canceled.\"\"\"");
            }
        }
        for (web, g) in s.members(&name) {
            let n = ident(&web);
            if let Some(f) = g.getter {
                // Another type than in the parent, and read-only where the parent's can be set: mypy counts these as two mistakes.
                let (read_only, retyped) = if s.retypes_parent(&name, &web, f) { ("  # type: ignore[misc]", "  # type: ignore[override]") } else { ("", "") };
                let _ = writeln!(o, "    @property{read_only}\n    def {n}(self) -> {}:{retyped}\n        \"\"\"{}\"\"\"", if f.is_date() { "datetime | None".into() } else { hint(&f.ret, true) }, doc(f));
            }
            if let Some(f) = g.setter.or_else(|| g.getter.and_then(|f| s.forwarded(f))) {
                let _ = writeln!(o, "    @{n}.setter\n    def {n}(self, value: {}) -> None: ...", if f.is_date() { "datetime | None".into() } else { hint(&f.params[0].ty, false) });
            }
            if !g.operations.is_empty() {
                stub_method(&mut o, s, &name, &web, &g.operations);
            }
        }
        if let Some(f) = s.list_item(&name) {
            let t = hint(f.ret.inner(), true);
            // A list of options is not a list of any elements, says Python's type system: a list can be appended to.
            let ignore = if s.parent(&name).is_some_and(|p| s.list_item(&p).is_some()) { "  # type: ignore[override]" } else { "" };
            let _ = writeln!(o, "    def __len__(self) -> int: ...\n    @overload{ignore}\n    def __getitem__(self, position: int) -> {t}: ...\n    @overload\n    def __getitem__(self, position: slice) -> builtins.list[{t}]: ...\n    def __iter__(self) -> Iterator[{t}]: ...");
        }
        if crate::plan::has_pairs(&name) {
            o.push_str("    def entries(self) -> builtins.list[tuple[str, str]]:\n        \"\"\"The entries: a name and its value each.\"\"\"\n    async def entries_async(self) -> builtins.list[tuple[str, str]]: ...\n    def __iter__(self) -> Iterator[tuple[str, str]]: ...\n");
        }
        if name == "DOMStringMap" {
            o.push_str("    def __getitem__(self, name: str) -> str: ...\n    def __setitem__(self, name: str, value: str) -> None: ...\n    def __delitem__(self, name: str) -> None: ...\n");
        }
    }
    o
}

/// `margen.cssstyle`: the interfaces and dictionaries that the `cssom` headers declare, beside the engine that computes styles.
fn styles_module(s: &Scope, decls: &Decls) -> String {
    let names = s.style_names(decls);
    let mut o = String::new();
    let _ = writeln!(o, "\"\"\"Styles: the `Style` engine for `Window(engines=[Style()])`, and the interfaces of the CSS object model.\n\n{}\n\nThe names are the ones `margen` has too; this module groups them the way the documentation does.\n\"\"\"\n", emit_c::BANNER);
    let _ = writeln!(o, "from .web import (\n    {},\n)\nfrom .window import Style\n", names.join(",\n    "));
    let _ = writeln!(o, "__all__ = [\n    \"Style\",\n    {},\n]", names.iter().map(|n| format!("\"{n}\"")).collect::<Vec<_>>().join(",\n    "));
    o
}

pub fn all(m: &Model, plan: &Plan, decls: &Decls) -> Vec<(String, String)> {
    let s = Scope::new(m, plan, decls);
    vec![(STYLES.to_string(), styles_module(&s, decls)), (ABI.to_string(), abi_module(&s)), (MODULE.to_string(), module(&s)), (STUBS.to_string(), stubs(&s))]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_union_result_is_received_by_a_struct_of_the_abi_module() {
        assert_eq!(result_class(&Ty::Bool, "bool"), "c_bool");
        assert_eq!(result_class(&Ty::Interface("Node".into()), "margen_node*"), "c_void_p");
        let c = "margen_radio_node_list_or_element_result";
        assert_eq!(result_class(&Ty::Undefined, c), "abi.RadioNodeListOrElementResultC");
    }

    #[test]
    fn python_names() {
        assert_eq!(ident("querySelector"), "query_selector");
        assert_eq!(ident("textContent"), "text_content");
        assert_eq!(ident("is"), "is_");
        assert_eq!(struct_class("margen_event_init"), "EventInitC");
        assert_eq!(ctype("margen_optional_u32"), "OptionalU32");
        assert_eq!(ctype("margen_optional_f64"), "OptionalF64");
        assert_eq!(ctype("margen_node_or_string_slice"), "Slice");
    }
}
