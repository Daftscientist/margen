//! C spellings of resolved types (docs/BINDINGS.md sections 2 to 8). Shared by the header, glue and Rust emitters, so all
//! three always agree.

use crate::naming;
use crate::types::{Skip, SkipKind, Ty};

pub fn handle(name: &str) -> String {
    format!("margen_{}", naming::snake(name))
}

pub fn dict(name: &str) -> String {
    format!("margen_{}", naming::snake(name))
}

pub fn dict_result(name: &str) -> String {
    format!("margen_{}_result", naming::snake(name))
}

pub fn enum_c(name: &str) -> String {
    format!("margen_{}", naming::snake(name))
}

pub fn callback(name: &str) -> String {
    format!("margen_{}", naming::snake(name))
}

pub fn union_c(u: &crate::types::Union) -> String {
    format!("margen_{}", u.name)
}

pub fn union_result(u: &crate::types::Union) -> String {
    format!("margen_{}_result", u.name)
}

pub fn union_tag(u: &crate::types::Union) -> String {
    format!("margen_{}_tag", u.name)
}

pub fn union_tag_value(u: &crate::types::Union, member: &Ty) -> String {
    format!("MARGEN_{}_{}", u.name.to_uppercase(), member.slug().to_uppercase())
}

/// Field name of a union member inside the `value` union.
pub fn union_field(member: &Ty) -> String {
    match member {
        Ty::Bool => "bool_value".into(),
        Ty::Int(_) | Ty::Float { .. } => format!("{}_value", member.slug()),
        _ => member.slug(),
    }
}

/// The name part used for slice, array and optional types of an element type.
pub fn elem_slug(t: &Ty) -> String {
    match t {
        Ty::Nullable(inner) => elem_slug(inner),
        Ty::Str { .. } => "str".into(),
        t => t.slug(),
    }
}

pub fn slice(elem: &Ty) -> String {
    format!("margen_{}_slice", elem_slug(elem))
}

pub fn array(elem: &Ty) -> String {
    match elem.inner() {
        Ty::Str { .. } => "margen_string_array".into(),
        _ => format!("margen_{}_array", elem_slug(elem)),
    }
}

pub fn optional(t: &Ty) -> String {
    format!("margen_optional_{}", elem_slug(t))
}

/// C scalar type of a plain value.
pub fn scalar(t: &Ty) -> String {
    match t {
        Ty::Bool => "bool".into(),
        Ty::Int(k) => k.c().into(),
        Ty::Float { double: true, .. } => "double".into(),
        Ty::Float { double: false, .. } => "float".into(),
        Ty::Enum(n) => enum_c(n),
        _ => panic!("not a scalar: {t}"),
    }
}

/// The C type of an argument the caller passes in. `omittable`: an optional argument without a usable default.
pub fn c_in(t: &Ty, omittable: bool) -> String {
    match t {
        Ty::Nullable(inner) => match &**inner {
            x if x.is_plain() => optional(x),
            Ty::Dictionary(d) => format!("const {}*", dict(d)),
            Ty::Union(u) => format!("const {}*", union_c(u)),
            x => c_in(x, false),
        },
        x if omittable && x.is_plain() => optional(x),
        Ty::Union(u) if omittable => format!("const {}*", union_c(u)),
        x if x.is_plain() => scalar(x),
        Ty::Str { .. } => "margen_str".into(),
        Ty::Interface(n) | Ty::CallbackInterface(n) => format!("{}*", handle(n)),
        Ty::Dictionary(d) => format!("const {}*", dict(d)),
        Ty::Callback(c) => callback(c),
        Ty::Sequence(e) => slice(e),
        Ty::Union(u) => union_c(u),
        Ty::Undefined => "void".into(),
        _ => unreachable!(),
    }
}

/// The dictionaries that a function may return as null (`SVGPathSegment?`), with the C name of a string that every one of them
/// has. The result struct of a null dictionary is all zeros, so this string is null there and nowhere else.
pub const NULLABLE_RESULTS: &[(&str, &str)] = &[("SVGPathSegment", "type")];

/// The string that says whether the returned dictionary `d` is null.
pub fn null_mark(d: &str) -> &'static str {
    NULLABLE_RESULTS.iter().find(|(name, _)| *name == d).map(|(_, member)| *member).expect("checked by `plan::make_function`")
}

/// The C type of a value returned to the caller (owned).
pub fn c_out(t: &Ty) -> String {
    match t {
        Ty::Nullable(inner) => match &**inner {
            x if x.is_plain() => optional(x),
            x => c_out(x),
        },
        x if x.is_plain() => scalar(x),
        Ty::Str { .. } => "margen_string".into(),
        Ty::Interface(n) => format!("{}*", handle(n)),
        Ty::Sequence(e) => array(e),
        Ty::Dictionary(d) => dict_result(d),
        Ty::Union(u) => union_result(u),
        Ty::Undefined => "void".into(),
        _ => unreachable!("not an output type: {t}"),
    }
}

/// The C type of a callback argument: values the engine lends to the callback (borrowed, like inputs).
pub fn c_borrowed(t: &Ty) -> String {
    match t {
        Ty::Nullable(inner) if inner.is_plain() => optional(inner),
        Ty::Nullable(inner) => c_borrowed(inner),
        x if x.is_plain() => scalar(x),
        Ty::Str { .. } => "margen_str".into(),
        Ty::Interface(n) => format!("{}*", handle(n)),
        Ty::Sequence(e) => slice(e),
        _ => unreachable!("not a borrowed type: {t}"),
    }
}

/// Is `t` representable in the C ABI in the given direction? Unsupported shapes are reported, never emitted.
pub fn supported(t: &Ty, out: bool) -> Result<(), Skip> {
    let no = |what: String| Err(Skip::new(SkipKind::NotExposed, what));
    match t {
        Ty::Nullable(inner) => {
            if let Ty::Sequence(_) = &**inner {
                if out {
                    return supported(inner, out);
                }
            }
            supported(inner, out)
        }
        Ty::Sequence(e) => match &**e {
            Ty::Sequence(_) => no(format!("nested sequence {t}")),
            Ty::Nullable(x) if x.is_plain() => no(format!("sequence of nullable numbers {t}")),
            Ty::Nullable(x) if !matches!(**x, Ty::Interface(_)) => no(format!("sequence of nullable values {t}")),
            Ty::Union(_) if out => no(format!("returned sequence of {e}")),
            Ty::Callback(_) | Ty::CallbackInterface(_) => no(format!("sequence of callbacks {t}")),
            x => supported(x, out),
        },
        Ty::Union(u) => {
            for m in &u.members {
                match m {
                    Ty::Sequence(_) if out => return no(format!("returned union with a sequence {t}")),
                    Ty::Dictionary(_) if out => return no(format!("returned union with a dictionary {t}")),
                    Ty::Callback(_) | Ty::CallbackInterface(_) => return no(format!("union with a callback {t}")),
                    Ty::Union(_) | Ty::Nullable(_) => return no(format!("nested union {t}")),
                    x => supported(x, out)?,
                }
            }
            Ok(())
        }
        Ty::Callback(_) | Ty::CallbackInterface(_) if out => no(format!("returns a callback {t}")),
        _ => Ok(()),
    }
}

/// The C literal for an IDL default value of a plain type.
pub fn c_default(t: &Ty, v: &crate::idl::Value) -> Option<String> {
    use crate::idl::Value;
    Some(match (t.inner(), v) {
        (Ty::Bool, Value::Bool(b)) => b.to_string(),
        (Ty::Int(_), Value::Int(i)) => i.to_string(),
        (Ty::Float { .. }, Value::Int(i)) => format!("{i}.0"),
        (Ty::Float { .. }, Value::Float(f)) => {
            let s = f.to_string();
            if s.contains('.') || s.contains('e') {
                s
            } else {
                format!("{s}.0")
            }
        }
        (Ty::Float { .. }, Value::Ident(i)) if i == "NaN" => "NAN".into(),
        (Ty::Float { .. }, Value::Ident(i)) if i == "Infinity" => "INFINITY".into(),
        (Ty::Float { .. }, Value::Ident(i)) if i == "-Infinity" => "(-INFINITY)".into(),
        (Ty::Enum(e), Value::Str(s)) => format!("MARGEN_{}_{}", naming::upper_snake(e), naming::enum_value_c(s)),
        _ => return None,
    })
}
