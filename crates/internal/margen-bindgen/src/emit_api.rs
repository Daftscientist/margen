//! `api.json`: the web API of the wired groups as data, from the same plan the headers and wrappers are written from.
//!
//! It is the one list of what every language binding exposes. The check that compares the languages
//! (`bindings/parity/check.py`), the templates of the languages that are not generated here
//! (`bindings/templates/render.py`), the struct layout check (`bindings/layout/check.py`) and the test tools read it, so none
//! of them keeps a list of members of its own. Its format is described in `bindings/templates/README.md`.

use crate::abi;
use crate::decls::Decls;
use crate::emit_c;
use crate::idl::Value;
use crate::model::{InterfaceKind, Model};
use crate::plan::{FnKind, Function, Param, Plan};
use crate::scope::Scope;
use crate::types::{self, Ty, Union};
use std::fmt::Write;

/// The output name (see [`crate::groups::output_path`]).
pub const FILE: &str = "api/api.json";

/// A JSON string.
pub fn quote(s: &str) -> String {
    let mut o = String::from("\"");
    for c in s.chars() {
        match c {
            '"' => o.push_str("\\\""),
            '\\' => o.push_str("\\\\"),
            '\n' => o.push_str("\\n"),
            '\t' => o.push_str("\\t"),
            c if (c as u32) < 0x20 => {
                let _ = write!(o, "\\u{:04x}", c as u32);
            }
            c => o.push(c),
        }
    }
    o.push('"');
    o
}

fn opt(s: Option<String>) -> String {
    s.map(|s| quote(&s)).unwrap_or_else(|| "null".into())
}

fn list(items: Vec<String>) -> String {
    format!("[{}]", items.join(", "))
}

/// A type as JSON: `{"kind": ...}`, with the name of an interface, dictionary, enumeration, callback or union and the
/// element type of a sequence, and `"nullable": true` where null is a value.
fn ty(t: &Ty) -> String {
    let (nullable, inner) = match t {
        Ty::Nullable(x) => (true, &**x),
        x => (false, x),
    };
    let body = match inner {
        Ty::Undefined => return "null".into(),
        Ty::Bool => "\"kind\": \"bool\"".to_string(),
        Ty::Int(k) => format!("\"kind\": {}", quote(k.rust())),
        Ty::Float { double, .. } => format!("\"kind\": \"{}\"", if *double { "f64" } else { "f32" }),
        Ty::Str { .. } => "\"kind\": \"string\"".to_string(),
        Ty::Interface(n) => format!("\"kind\": \"interface\", \"name\": {}", quote(n)),
        Ty::CallbackInterface(n) => format!("\"kind\": \"callback_interface\", \"name\": {}", quote(n)),
        Ty::Dictionary(n) => format!("\"kind\": \"dictionary\", \"name\": {}", quote(n)),
        Ty::Enum(n) => format!("\"kind\": \"enum\", \"name\": {}", quote(n)),
        Ty::Callback(n) => format!("\"kind\": \"callback\", \"name\": {}", quote(n)),
        Ty::Union(u) => format!("\"kind\": \"union\", \"name\": {}", quote(&u.name)),
        Ty::Sequence(e) => format!("\"kind\": \"sequence\", \"of\": {}", ty(e)),
        Ty::Nullable(_) => unreachable!("a nullable type is not nested"),
    };
    format!("{{{body}{}}}", if nullable { ", \"nullable\": true" } else { "" })
}

/// An IDL default value as JSON. `{}` and `[]` mean "every default" and "an empty list"; the C function applies them.
fn default(v: Option<&Value>) -> String {
    match v {
        None => "null".into(),
        Some(v) => quote(&v.to_string()),
    }
}

fn param(p: &Param) -> String {
    format!(
        "{{\"name\": {}, \"c\": {}, \"type\": {}, \"optional\": {}, \"omittable\": {}, \"variadic\": {}, \"default\": {}}}",
        quote(&p.idl_name),
        quote(&p.c_name),
        ty(&p.ty),
        p.optional,
        p.omittable(),
        p.variadic,
        default(p.default.as_ref())
    )
}

fn function(f: &Function) -> String {
    let kind = match f.kind {
        FnKind::Getter => "getter",
        FnKind::Setter => "setter",
        FnKind::Operation => "operation",
        FnKind::Constructor => "constructor",
    };
    format!(
        "{{\"c\": {}, \"name\": {}, \"kind\": \"{kind}\", \"static\": {}, \"document\": {}, \"status\": {}, \"params\": {}, \"returns\": {}, \"group\": {}, \"idl\": {}}}",
        quote(&f.c_name),
        quote(&f.idl_name),
        f.is_static,
        f.explicit_document,
        f.status,
        list(f.params.iter().map(param).collect()),
        ty(&f.ret),
        quote(crate::groups::info(f.group).name),
        quote(f.idl.replace('\n', " ").trim_end_matches(';'))
    )
}

fn block(o: &mut String, key: &str, items: Vec<String>, last: bool) {
    let _ = write!(o, " {}: [", quote(key));
    for (i, item) in items.iter().enumerate() {
        let _ = write!(o, "{}\n  {item}", if i > 0 { "," } else { "" });
    }
    let _ = writeln!(o, "\n ]{}", if last { "" } else { "," });
}

fn interface(s: &Scope, name: &str) -> String {
    let is_handle = s.handle_set.contains(name);
    let callback = s.callback_interfaces.iter().any(|c| c == name);
    let kind = match s.m.interfaces.get(name).map(|i| i.kind) {
        _ if callback => "callback",
        Some(InterfaceKind::Namespace) => "namespace",
        _ => "interface",
    };
    let parent = s.parent(name);
    let c = abi::handle(name);
    let mut o = format!(
        "{{\"name\": {}, \"kind\": \"{kind}\", \"c\": {}, \"parent\": {}, \"root\": {}, \"downcast\": {}",
        quote(name),
        if is_handle { quote(&c) } else { "null".into() },
        opt(parent.clone()),
        quote(&s.root(name)),
        opt((parent.is_some() && crate::adapters::has_downcast(name)).then(|| format!("{c}_downcast"))),
    );
    if callback {
        // One operation each today; the function that makes a handle takes one function pointer per operation.
        let ops = emit_c::callback_interface_ops(s.m, name)
            .iter()
            .map(|(_, op, ret, params)| {
                let params = params.iter().map(|(_, n, t)| format!("{{\"name\": {}, \"type\": {}}}", quote(n), ty(t))).collect();
                format!("{{\"name\": {}, \"params\": {}, \"returns_c\": {}}}", quote(op), list(params), quote(ret))
            })
            .collect();
        let _ = write!(o, ", \"operations\": {}", list(ops));
    }
    let consts: Vec<String> = s
        .constants
        .iter()
        .map(|i| &s.plan.constants[*i])
        .filter(|c| c.0 == name)
        .map(|(_, idl, c, t, v, _)| format!("{{\"name\": {}, \"c\": {}, \"type\": {}, \"value\": {}}}", quote(idl), quote(c), ty(t), v))
        .collect();
    let _ = write!(o, ",\n   \"constants\": {},\n   \"functions\": [", list(consts));
    for (i, f) in s.functions.iter().map(|i| &s.plan.functions[*i]).filter(|f| f.iface == name).enumerate() {
        let _ = write!(o, "{}\n    {}", if i > 0 { "," } else { "" }, function(f));
    }
    o.push_str("]}");
    o
}

fn dictionary(s: &Scope, name: &str, input: bool, output: bool) -> String {
    let fields = types::dictionary_fields(s.m, name)
        .0
        .iter()
        .map(|f| {
            let flag = !f.required && f.default.is_none() && f.ty.is_plain();
            format!(
                "{{\"name\": {}, \"c\": {}, \"type\": {}, \"required\": {}, \"default\": {}, \"flag\": {}}}",
                quote(&f.idl_name),
                quote(&f.c_name),
                ty(&f.ty),
                f.required,
                default(f.default.as_ref()),
                opt(flag.then(|| format!("has_{}", f.c_name)))
            )
        })
        .collect::<Vec<_>>();
    let c = abi::dict(name);
    format!(
        "{{\"name\": {}, \"c\": {}, \"default_fn\": {}, \"input\": {input}, \"output\": {output}, \"fields\": {}}}",
        quote(name),
        quote(&c),
        quote(&format!("{c}_default")),
        list(fields)
    )
}

fn union(u: &Union, input: bool, output: bool) -> String {
    let members = u
        .members
        .iter()
        .enumerate()
        .map(|(i, t)| format!("{{\"type\": {}, \"tag\": {i}, \"tag_c\": {}, \"field\": {}}}", ty(t), quote(&abi::union_tag_value(u, t)), quote(&abi::union_field(t))))
        .collect();
    format!(
        "{{\"name\": {}, \"c\": {}, \"idl\": {}, \"input\": {input}, \"output\": {output}, \"members\": {}}}",
        quote(&u.name),
        quote(&abi::union_c(u)),
        quote(&Ty::Union(u.clone()).to_string()),
        list(members)
    )
}

/// The whole description.
pub fn json(m: &Model, plan: &Plan, decls: &Decls) -> String {
    let s = Scope::new(m, plan, decls);
    let mut o = String::from("{\n");
    let _ = writeln!(o, " \"comment\": {},", quote(emit_c::BANNER));
    let headers = crate::groups::wired().iter().map(|g| quote(&format!("margen/{}.h", crate::groups::info(*g).name))).collect();
    let _ = writeln!(o, " \"headers\": {},", list(headers));
    block(&mut o, "enums", s.enums.iter().map(|e| format!("{{\"name\": {}, \"c\": {}, \"values\": {}}}", quote(e), quote(&abi::enum_c(e)), list(m.enums[e].values.iter().map(|v| quote(v)).collect()))).collect(), false);
    let callbacks = s.callbacks.iter().map(|c| {
        let params = s.callback_args(c).iter().map(|(n, t)| format!("{{\"name\": {}, \"type\": {}}}", quote(n), ty(t))).collect();
        format!("{{\"name\": {}, \"c\": {}, \"params\": {}, \"returns_c\": {}}}", quote(c), quote(&abi::callback(c)), list(params), quote(&emit_c::callback_ret(m, c)))
    });
    block(&mut o, "callbacks", callbacks.collect(), false);
    block(&mut o, "dictionaries", s.dicts.iter().map(|(n, (i, out))| dictionary(&s, n, *i, *out)).collect(), false);
    block(&mut o, "unions", s.unions.iter().map(|(u, (i, out))| union(u, *i, *out)).collect(), false);
    block(&mut o, "interfaces", s.classes().iter().map(|n| interface(&s, n)).collect(), true);
    o.push_str("}\n");
    o
}

pub fn all(m: &Model, plan: &Plan, decls: &Decls) -> Vec<(String, String)> {
    vec![(FILE.to_string(), json(m, plan, decls))]
}
