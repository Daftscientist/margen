//! Examples written once, in the web's notation, and shown in every language with each member's real signature.
//!
//! A reference file writes a member's example like a few lines of script:
//!
//! ```text
//! // Read a link's target.
//! link = document.querySelector("a")
//! href = link.getAttribute("href")
//! link.id = "home"
//! ```
//!
//! One statement per line: `name = receiver.member(args)`, `name = receiver.attribute`, `receiver.attribute = value`,
//! `receiver.member(args)`, `name = new Interface(args)`, `Interface.staticMember(args)`, and `// comments`. Arguments are
//! string, number, `true`/`false`/`null` literals or variable names; calls do not nest. A variable used before it is
//! assigned is an object the reader already has: as a receiver it is the interface it is named after (`document`,
//! `element`, `event`, in any case) or else the interface the page documents, and as an argument it has the parameter's
//! type. Every call is checked against the API: the member must exist
//! and be generated (or in `margen.idl`, for the Margen-only API), and the number of arguments must fit one of its overloads.
//!
//! Dictionaries, callbacks and unions are too different from language to language to write once; a member that needs
//! them gets its examples written per language in the reference file instead.

use crate::api::{Api, Availability, Member, MemberKind};
use crate::lang::{self, Lang};
use margen_bindgen::abi;
use margen_bindgen::idl::Value;
use margen_bindgen::naming;
use margen_bindgen::plan::{FnKind, Function, Param};
use margen_bindgen::types::Ty;
use std::fmt::Write;

#[derive(Clone, Debug, PartialEq)]
pub enum Arg {
    Str(String),
    Num(String),
    Bool(bool),
    Null,
    Var(String),
}

#[derive(Clone, Debug, PartialEq)]
pub enum Expr {
    /// `receiver.attribute`
    Get { recv: String, member: String },
    /// `receiver.member(args)`; the receiver may be an interface name for static members.
    Call { recv: String, member: String, args: Vec<Arg> },
    /// `new Interface(args)`
    New { iface: String, args: Vec<Arg> },
}

#[derive(Clone, Debug, PartialEq)]
pub enum Stmt {
    Let { name: String, expr: Expr },
    Expr(Expr),
    Set { recv: String, member: String, value: Arg },
    Comment(String),
}

#[derive(Clone, Debug, PartialEq)]
pub struct Example {
    pub stmts: Vec<Stmt>,
}

fn is_ident(s: &str) -> bool {
    let mut cs = s.chars();
    cs.next().is_some_and(|c| c.is_ascii_alphabetic() || c == '_') && cs.all(|c| c.is_ascii_alphanumeric() || c == '_')
}

fn parse_args(s: &str) -> Result<Vec<Arg>, String> {
    let mut out = Vec::new();
    let chars: Vec<char> = s.chars().collect();
    let mut i = 0;
    loop {
        while i < chars.len() && chars[i] == ' ' {
            i += 1;
        }
        if i == chars.len() {
            break;
        }
        if chars[i] == '"' {
            let mut v = String::new();
            i += 1;
            while i < chars.len() && chars[i] != '"' {
                if chars[i] == '\\' {
                    return Err("escapes are not supported in example strings".into());
                }
                v.push(chars[i]);
                i += 1;
            }
            if i == chars.len() {
                return Err("unterminated string".into());
            }
            i += 1;
            out.push(Arg::Str(v));
        } else {
            let start = i;
            while i < chars.len() && chars[i] != ',' {
                i += 1;
            }
            let tok: String = chars[start..i].iter().collect::<String>().trim().to_string();
            out.push(match tok.as_str() {
                "true" => Arg::Bool(true),
                "false" => Arg::Bool(false),
                "null" => Arg::Null,
                t if t.parse::<f64>().is_ok() => Arg::Num(t.to_string()),
                t if is_ident(t) => Arg::Var(t.to_string()),
                t => return Err(format!("cannot read the argument {t:?}")),
            });
        }
        while i < chars.len() && chars[i] == ' ' {
            i += 1;
        }
        if i < chars.len() {
            if chars[i] != ',' {
                return Err("arguments are separated by commas".into());
            }
            i += 1;
        }
    }
    Ok(out)
}

fn parse_expr(s: &str) -> Result<Expr, String> {
    let s = s.trim();
    if let Some(rest) = s.strip_prefix("new ") {
        let (iface, args) = rest.split_once('(').ok_or("`new` needs arguments in parentheses")?;
        let args = args.strip_suffix(')').ok_or("missing `)`")?;
        return Ok(Expr::New { iface: iface.trim().to_string(), args: parse_args(args)? });
    }
    let (recv, rest) = s.split_once('.').ok_or_else(|| format!("expected `receiver.member` in {s:?}"))?;
    if !is_ident(recv) {
        return Err(format!("the receiver {recv:?} is not a name (calls do not nest)"));
    }
    if let Some((member, args)) = rest.split_once('(') {
        let args = args.strip_suffix(')').ok_or("missing `)`")?;
        if !is_ident(member) {
            return Err(format!("{member:?} is not a member name (calls do not chain; use a variable)"));
        }
        return Ok(Expr::Call { recv: recv.to_string(), member: member.to_string(), args: parse_args(args)? });
    }
    if !is_ident(rest) {
        return Err(format!("{rest:?} is not a member name (calls do not chain; use a variable)"));
    }
    Ok(Expr::Get { recv: recv.to_string(), member: rest.to_string() })
}

impl Example {
    pub fn parse(text: &str) -> Result<Example, String> {
        let mut stmts = Vec::new();
        for (n, line) in text.lines().enumerate() {
            let l = line.trim().trim_end_matches(';');
            let err = |e: String| format!("line {}: {e}", n + 1);
            if l.is_empty() {
                continue;
            }
            if let Some(c) = l.strip_prefix("//") {
                stmts.push(Stmt::Comment(c.trim().to_string()));
                continue;
            }
            // `a = b...` or `a.b = value`; `==` never appears.
            let split = l.find(" = ");
            match split {
                Some(at) => {
                    let (lhs, rhs) = (l[..at].trim(), l[at + 3..].trim());
                    let lhs = lhs.strip_prefix("const ").or_else(|| lhs.strip_prefix("let ")).unwrap_or(lhs);
                    if let Some((recv, member)) = lhs.split_once('.') {
                        let value = parse_args(rhs).map_err(err)?;
                        if value.len() != 1 {
                            return Err(err("a property is set to one value".into()));
                        }
                        stmts.push(Stmt::Set { recv: recv.to_string(), member: member.to_string(), value: value.into_iter().next().unwrap() });
                    } else if is_ident(lhs) {
                        stmts.push(Stmt::Let { name: lhs.to_string(), expr: parse_expr(rhs).map_err(err)? });
                    } else {
                        return Err(err(format!("cannot assign to {lhs:?}")));
                    }
                }
                None => stmts.push(Stmt::Expr(parse_expr(l).map_err(err)?)),
            }
        }
        if stmts.iter().all(|s| matches!(s, Stmt::Comment(_))) {
            return Err("the example has no statement".into());
        }
        Ok(Example { stmts })
    }

    /// Checks the example against the API (see the module documentation).
    pub fn check(&self, api: &Api, iface: &str) -> Result<(), String> {
        self.resolve(api, iface).map(|_| ())
    }

    /// Resolves every call to its function, every variable to its type.
    pub fn resolve(&self, api: &Api, iface: &str) -> Result<Resolved, String> {
        let mut r = Resolved { lines: Vec::new(), vars: Vec::new() };
        for s in &self.stmts {
            let line = match s {
                Stmt::Comment(c) => Line::Comment(c.clone()),
                Stmt::Let { name, expr } => {
                    if r.var(name).is_some() {
                        return Err(format!("{name} is assigned twice"));
                    }
                    let call = r.resolve_expr(api, iface, expr)?;
                    let ty = call.result.clone();
                    match ty.inner() {
                        Ty::Undefined => return Err(format!("{} returns nothing to assign to {name}", call.display())),
                        Ty::Str { .. } | Ty::Interface(_) | Ty::Sequence(_) => {}
                        t if t.is_plain() => {}
                        Ty::Union(u) if number_or_text(u) => {}
                        other => return Err(format!("{name} would hold a {other}; write this example per language")),
                    }
                    r.vars.push(Var { name: name.clone(), ty: ty.clone(), free: false });
                    Line::Let { name: name.clone(), call }
                }
                Stmt::Expr(expr) => Line::Do { call: r.resolve_expr(api, iface, expr)? },
                Stmt::Set { recv, member, value } => {
                    let rt = r.receiver(api, iface, recv, Some(member))?;
                    let (owner, m) = api.find_member(&rt, member).ok_or_else(|| format!("{rt} has no member {member}"))?;
                    let f = m.setter().ok_or_else(|| format!("{}.{member} cannot be set", owner.name))?.clone();
                    usable(m, &owner.name)?;
                    r.document_arg(api, &f)?;
                    let args = r.args(api, &f, std::slice::from_ref(value))?;
                    Line::Do {
                        call: Call { recv: Some(recv.clone()), recv_ty: rt, iface: owner.name.clone(), member: member.clone(), f, args, result: Ty::Undefined },
                    }
                }
            };
            r.lines.push(line);
        }
        Ok(r)
    }
}

/// A variable of a resolved example.
#[derive(Clone, Debug)]
pub struct Var {
    pub name: String,
    pub ty: Ty,
    /// Used before it is assigned: an object the reader already has.
    pub free: bool,
}

/// One argument after resolution: what was written and the parameter it is passed to (`None` for an omitted trailing
/// optional parameter).
#[derive(Clone, Debug)]
pub struct ResolvedArg {
    pub param: Param,
    pub arg: Option<Arg>,
    /// For variables: their type.
    pub var_ty: Option<Ty>,
    /// The variadic arguments gathered into one sequence.
    pub rest: Vec<Arg>,
    /// The types of the variables among `rest`.
    pub rest_tys: Vec<Option<Ty>>,
}

#[derive(Clone, Debug)]
pub struct Call {
    /// The receiver variable; `None` for constructors and static members.
    pub recv: Option<String>,
    /// The receiver's interface (for statics and constructors, the interface).
    pub recv_ty: String,
    /// The interface that declares the member.
    pub iface: String,
    pub member: String,
    pub f: Function,
    pub args: Vec<ResolvedArg>,
    pub result: Ty,
}

impl Call {
    fn display(&self) -> String {
        format!("{}.{}", self.iface, self.member)
    }
}

#[derive(Clone, Debug)]
pub enum Line {
    Comment(String),
    Let { name: String, call: Call },
    Do { call: Call },
    /// Prints a variable: only in the program that runs the examples ([`crate::trials`]), never on a page.
    Show { name: String },
}

#[derive(Clone, Debug)]
pub struct Resolved {
    pub lines: Vec<Line>,
    pub vars: Vec<Var>,
}

fn usable(m: &Member, iface: &str) -> Result<(), String> {
    match &m.availability {
        Availability::Generated | Availability::MargenOnly => Ok(()),
        Availability::Skipped { reason, .. } => Err(format!("{iface}.{} is not available ({reason})", m.name)),
    }
}

/// The function of an overloaded member that takes `n` arguments.
fn pick_overload<'a>(m: &'a Member, kinds: &[FnKind], n: usize) -> Option<&'a Function> {
    m.functions.iter().filter(|f| kinds.contains(&f.kind)).find(|f| {
        let required = f.params.iter().filter(|p| !p.optional && !p.variadic).count();
        let variadic = f.params.iter().any(|p| p.variadic);
        n >= required && (variadic || n <= f.params.len())
    })
}

impl Resolved {
    pub fn var(&self, name: &str) -> Option<&Var> {
        self.vars.iter().find(|v| v.name == name)
    }

    /// The interface of a receiver. A variable used for the first time is an object the reader already has: one named
    /// after an interface (`document`, `element`, `event`) is that interface, or the first interface inheriting from it
    /// that has `member` (`element.style` is an `HTMLElement`); any other name is the page's interface.
    fn receiver(&mut self, api: &Api, iface: &str, recv: &str, member: Option<&str>) -> Result<String, String> {
        if let Some(v) = self.var(recv) {
            return match v.ty.inner() {
                Ty::Interface(n) => Ok(n.clone()),
                other => Err(format!("{recv} is a {other}, not an object")),
            };
        }
        let named = api.interfaces.keys().find(|n| n.eq_ignore_ascii_case(recv)).cloned();
        let has = |n: &str| member.is_none_or(|m| api.find_member(n, m).is_some());
        let ty = match named {
            Some(n) if has(&n) => n,
            Some(n) if !has(iface) => {
                // Breadth first through the interfaces that inherit from it.
                let mut queue = api.children(&n);
                let mut found = None;
                while !queue.is_empty() {
                    let next = queue.remove(0);
                    if has(&next) {
                        found = Some(next);
                        break;
                    }
                    queue.extend(api.children(&next));
                }
                found.unwrap_or(n)
            }
            _ => iface.to_string(),
        };
        if !api.interfaces.contains_key(&ty) {
            return Err(format!("no interface {ty}"));
        }
        self.vars.push(Var { name: recv.to_string(), ty: Ty::Interface(ty.clone()), free: true });
        Ok(ty)
    }

    fn resolve_expr(&mut self, api: &Api, iface: &str, e: &Expr) -> Result<Call, String> {
        match e {
            Expr::New { iface: target, args } => {
                let i = api.interfaces.get(target).ok_or_else(|| format!("no interface {target}"))?;
                let m = i.members.iter().find(|m| m.kind == MemberKind::Constructor).ok_or_else(|| format!("{target} has no constructor"))?;
                usable(m, target)?;
                let f = pick_overload(m, &[FnKind::Constructor], args.len()).ok_or_else(|| format!("no constructor of {target} takes {} arguments", args.len()))?.clone();
                self.document_arg(api, &f)?;
                let args = self.args(api, &f, args)?;
                Ok(Call { recv: None, recv_ty: target.clone(), iface: target.clone(), member: "constructor".into(), result: Ty::Interface(target.clone()), f, args })
            }
            Expr::Get { recv, member } => {
                let rt = self.receiver(api, iface, recv, Some(member))?;
                let (owner, m) = api.find_member(&rt, member).ok_or_else(|| format!("{rt} has no member {member}"))?;
                usable(m, &owner.name)?;
                let f = m.getter().ok_or_else(|| format!("{}.{member} is a method; call it with ()", owner.name))?.clone();
                self.document_arg(api, &f)?;
                Ok(Call { recv: Some(recv.clone()), recv_ty: rt, iface: owner.name.clone(), member: member.clone(), result: f.ret.clone(), f, args: Vec::new() })
            }
            Expr::Call { recv, member, args } => {
                // An interface name as receiver: a static member or a namespace function.
                let is_static = self.var(recv).is_none() && api.interfaces.contains_key(recv) && recv != "document" && recv != "window";
                let rt = if is_static { recv.clone() } else { self.receiver(api, iface, recv, Some(member))? };
                let (owner, m) = api.find_member(&rt, member).ok_or_else(|| format!("{rt} has no member {member}"))?;
                usable(m, &owner.name)?;
                if is_static != m.kind.is_static() {
                    return Err(format!("{}.{member} is {}a static member", owner.name, if m.kind.is_static() { "" } else { "not " }));
                }
                if matches!(m.kind, MemberKind::Attribute { .. }) {
                    return Err(format!("{}.{member} is a property; read it without ()", owner.name));
                }
                let f = pick_overload(m, &[FnKind::Operation], args.len()).ok_or_else(|| format!("no overload of {}.{member} takes {} arguments", owner.name, args.len()))?.clone();
                self.document_arg(api, &f)?;
                let resolved = self.args(api, &f, args)?;
                Ok(Call {
                    recv: if is_static { None } else { Some(recv.clone()) },
                    recv_ty: rt,
                    iface: owner.name.clone(),
                    member: member.clone(),
                    result: f.ret.clone(),
                    f,
                    args: resolved,
                })
            }
        }
    }

    /// Functions that take an explicit document use the reader's `document`.
    fn document_arg(&mut self, api: &Api, f: &Function) -> Result<(), String> {
        if f.explicit_document && self.var("document").is_none() {
            self.receiver(api, "Document", "document", None)?;
        }
        Ok(())
    }

    fn args(&mut self, api: &Api, f: &Function, args: &[Arg]) -> Result<Vec<ResolvedArg>, String> {
        let mut out = Vec::new();
        let mut it = args.iter();
        for p in &f.params {
            if p.variadic {
                let rest: Vec<Arg> = it.by_ref().cloned().collect();
                let mut rest_tys = Vec::new();
                for a in &rest {
                    rest_tys.push(self.check_arg(api, p, a, true)?);
                }
                out.push(ResolvedArg { param: p.clone(), arg: None, var_ty: None, rest, rest_tys });
                break;
            }
            match it.next() {
                Some(a) => {
                    let var_ty = self.check_arg(api, p, a, false)?;
                    out.push(ResolvedArg { param: p.clone(), arg: Some(a.clone()), var_ty, rest: Vec::new(), rest_tys: Vec::new() });
                }
                None if p.optional => out.push(ResolvedArg { param: p.clone(), arg: None, var_ty: None, rest: Vec::new(), rest_tys: Vec::new() }),
                None => return Err(format!("{} needs the argument {}", f.idl_name, p.idl_name)),
            }
        }
        Ok(out)
    }

    /// Checks that an argument fits its parameter; returns the variable's type for variables.
    fn check_arg(&mut self, api: &Api, p: &Param, a: &Arg, element: bool) -> Result<Option<Ty>, String> {
        let t = if element {
            match &p.ty {
                Ty::Sequence(e) => (**e).clone(),
                t => t.clone(),
            }
        } else {
            p.ty.clone()
        };
        let nullable = t.is_nullable() || p.omittable();
        let inner = t.inner().clone();
        let bad = |what: &str| Err(format!("{what} passed to {} ({})", p.idl_name, p.ty));
        match (a, &inner) {
            (Arg::Null, _) if nullable => Ok(None),
            (Arg::Null, _) => bad("null"),
            (Arg::Str(_), Ty::Str { .. }) => Ok(None),
            (Arg::Str(s), Ty::Enum(e)) => {
                if api.enum_values(e).contains(s) {
                    Ok(None)
                } else {
                    Err(format!("{s:?} is not a value of {e}"))
                }
            }
            (Arg::Num(_), Ty::Int(_) | Ty::Float { .. }) => Ok(None),
            (Arg::Bool(_), Ty::Bool) => Ok(None),
            (Arg::Var(v), Ty::Interface(want)) => {
                let have = match self.var(v) {
                    Some(var) => var.ty.inner().clone(),
                    None => {
                        self.vars.push(Var { name: v.clone(), ty: Ty::Interface(want.clone()), free: true });
                        Ty::Interface(want.clone())
                    }
                };
                match &have {
                    Ty::Interface(h) if h == want || api.ancestors(h).contains(want) => Ok(Some(have.clone())),
                    other => Err(format!("{v} is a {other}, not a {want}")),
                }
            }
            (Arg::Var(v), Ty::Str { .. }) if self.var(v).is_some_and(|x| matches!(x.ty.inner(), Ty::Str { .. })) => Ok(self.var(v).map(|x| x.ty.clone())),
            (Arg::Var(v), t) if t.is_plain() && self.var(v).is_some_and(|x| x.ty.inner() == t) => Ok(self.var(v).map(|x| x.ty.clone())),
            // A number, flag or string the reader already has.
            (Arg::Var(v), t) if (t.is_plain() || matches!(t, Ty::Str { .. })) && self.var(v).is_none() => {
                self.vars.push(Var { name: v.clone(), ty: t.clone(), free: true });
                Ok(Some(t.clone()))
            }
            // A string where a union with a string member is expected (`element.append("text")`).
            (Arg::Str(_), Ty::Union(u)) if u.members.iter().any(|m| matches!(m, Ty::Str { .. })) => Ok(None),
            // A number where a number or a text is expected (`animation.currentTime = 500`).
            (Arg::Num(_), Ty::Union(u)) if number_or_text(u) => Ok(None),
            // An object passed where a union with interfaces is expected (`boxes(window)`): it must be one of them.
            (Arg::Var(v), Ty::Union(u)) if u.members.iter().any(|m| matches!(m, Ty::Interface(_))) && u.members.iter().all(|m| matches!(m, Ty::Interface(_) | Ty::Str { .. })) => {
                let have = match self.var(v) {
                    Some(var) => var.ty.inner().clone(),
                    None => {
                        let named = u
                            .members
                            .iter()
                            .find(|m| matches!(m, Ty::Interface(n) if n.eq_ignore_ascii_case(v)))
                            .or(u.members.iter().find(|m| matches!(m, Ty::Interface(_))))
                            .cloned()
                            .unwrap_or(Ty::Undefined);
                        self.vars.push(Var { name: v.clone(), ty: named.clone(), free: true });
                        named
                    }
                };
                match &have {
                    Ty::Interface(h) if u.members.iter().any(|m| matches!(m, Ty::Interface(w) if w == h || api.ancestors(h).contains(w))) => Ok(Some(have.clone())),
                    other => Err(format!("{v} is a {other}, not one of {}", p.ty)),
                }
            }
            (_, Ty::Dictionary(_) | Ty::Callback(_) | Ty::CallbackInterface(_) | Ty::Union(_) | Ty::Sequence(_)) => {
                Err(format!("{} takes a {}, which examples cannot write once; write this example per language", p.idl_name, p.ty))
            }
            _ => bad(&format!("{a:?}")),
        }
    }

    /// Whether a variable is used by a line after `idx`.
    fn used_after(&self, idx: usize, name: &str) -> bool {
        self.lines[idx + 1..].iter().any(|l| match l {
            Line::Let { call, .. } | Line::Do { call } => {
                call.recv.as_deref() == Some(name) || call.args.iter().any(|a| matches!(&a.arg, Some(Arg::Var(v)) if v == name) || a.rest.iter().any(|x| matches!(x, Arg::Var(v) if v == name)))
            }
            Line::Comment(_) | Line::Show { .. } => false,
        })
    }

    /// The example with a line that prints each result: every value, and every object no later line uses.
    pub fn with_shows(&self) -> Resolved {
        let mut lines = Vec::new();
        for (idx, line) in self.lines.iter().enumerate() {
            lines.push(line.clone());
            if let Line::Let { name, call } = line {
                let object = matches!(call.result.inner(), Ty::Interface(_));
                if !(object && self.used_after(idx, name)) {
                    lines.push(Line::Show { name: name.clone() });
                }
            }
        }
        // The program must be able to tell an example that ran to its end from one that stopped early.
        lines.push(Line::Show { name: String::new() });
        Resolved { lines, vars: self.vars.clone() }
    }

    /// The statement that prints a variable, with the functions the program of [`crate::trials`] starts with.
    fn show(&self, api: &Api, lang: Lang, name: &str) -> String {
        if name.is_empty() {
            return format!("show_finished(){}", if lang == Lang::Python { "" } else { ";" });
        }
        let ty = &self.var(name).expect("only variables are shown").ty;
        let null = ty.is_nullable();
        let end = if lang == Lang::Python { "" } else { ";" };
        // A time is another number in every run, and an enumeration has no text in every language.
        let unsaid = self.lines.iter().any(|l| matches!(l, Line::Let { name: n, call } if n == name && call.member == "timeStamp"));
        let what = match ty.inner() {
            _ if unsaid => return format!("show_nothing({name}){end}"),
            Ty::Str { .. } => "text".to_string(),
            Ty::Bool => "flag".into(),
            Ty::Enum(_) => return format!("show_nothing({name}){end}"),
            Ty::Int(_) => "whole".into(),
            Ty::Float { .. } => "number".into(),
            Ty::Interface(i) if i == "Node" || api.ancestors(i).iter().any(|a| a == "Node") => "node".into(),
            Ty::Interface(i) => {
                let title = lang::type_name(lang, i);
                let is_there = match lang {
                    Lang::C => format!("{name} != NULL"),
                    Lang::Rust if null => format!("{name}.is_some()"),
                    Lang::Cpp if null => format!("{name}.has_value()"),
                    Lang::Python => format!("{name} is not None"),
                    Lang::Bun => format!("{name} !== null"),
                    _ => "true".into(),
                };
                return format!("show_object(\"{name}\", \"{title}\", {is_there}){end}");
            }
            Ty::Union(u) if number_or_text(u) => "number_or_text".into(),
            Ty::Sequence(e) if matches!(e.inner(), Ty::Str { .. }) => "texts".into(),
            Ty::Sequence(_) => "count".into(),
            _ => "other".into(),
        };
        let value = match (lang, ty.inner()) {
            (Lang::C, Ty::Interface(i)) if i != "Node" => format!("{}_as_node({name})", c_handle(i)),
            (Lang::C, Ty::Sequence(_)) if what == "count" => format!("{name}.len"),
            (Lang::Rust, Ty::Sequence(_)) if what == "count" => format!("{name}.len()"),
            (Lang::Cpp, Ty::Sequence(_)) if what == "count" => format!("{name}.size()"),
            (Lang::Rust, Ty::Interface(_)) if null => format!("{name}.as_ref().map(|node| Node::clone(node))"),
            (Lang::Rust, t) if !t.is_plain() => format!("&{name}"),
            _ => name.to_string(),
        };
        // In C a union says itself that there is nothing in it, as a string and a handle do.
        let maybe = if null && (lang != Lang::C || ty.inner().is_plain()) { "maybe_" } else { "" };
        format!("show_{maybe}{what}(\"{name}\", {value}){end}")
    }

    /// The same example with every variable renamed (to follow a language's naming).
    fn renamed(&self, f: impl Fn(&str) -> String) -> Resolved {
        let arg = |a: &Arg| match a {
            Arg::Var(v) => Arg::Var(f(v)),
            other => other.clone(),
        };
        let call = |c: &Call| {
            let mut c = c.clone();
            c.recv = c.recv.as_deref().map(&f);
            for ra in &mut c.args {
                ra.arg = ra.arg.as_ref().map(arg);
                ra.rest = ra.rest.iter().map(arg).collect();
            }
            c
        };
        Resolved {
            lines: self
                .lines
                .iter()
                .map(|l| match l {
                    Line::Comment(t) => Line::Comment(t.clone()),
                    Line::Let { name, call: c } => Line::Let { name: f(name), call: call(c) },
                    Line::Do { call: c } => Line::Do { call: call(c) },
                    Line::Show { name } => Line::Show { name: if name.is_empty() { String::new() } else { f(name) } },
                })
                .collect(),
            vars: self.vars.iter().map(|v| Var { name: f(&v.name), ty: v.ty.clone(), free: v.free }).collect(),
        }
    }

    /// The example in one language. Variables are written in the web's camel case and keep it in JavaScript; the other
    /// languages get them in snake case, as their own code would name them.
    pub fn render(&self, api: &Api, lang: Lang) -> String {
        let named = self.renamed(|v| var_ident(lang, v));
        if lang == Lang::C {
            return render_c(&named, api);
        }
        named.render_lines(api, lang)
    }

    fn render_lines(&self, api: &Api, lang: Lang) -> String {
        match lang {
            Lang::C => render_c(self, api),
            _ => {
                let mut o = String::new();
                for (idx, l) in self.lines.iter().enumerate() {
                    if let Line::Show { name } = l {
                        o.push_str(&self.show(api, lang, name));
                        o.push('\n');
                        continue;
                    }
                    // An object that may be null and is used afterwards gets the language's way to say "it is there".
                    let unwrap = match l {
                        Line::Let { name, call } => is_optional_object(&call.result) && self.used_after(idx, name),
                        _ => false,
                    };
                    o.push_str(&render_line(self, api, lang, l, unwrap));
                    o.push('\n');
                }
                o.trim_end().to_string()
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Rust, C++, Python and Bun

fn comment(lang: Lang, c: &str) -> String {
    match lang {
        Lang::Python => format!("# {c}"),
        Lang::C => format!("/* {c} */"),
        _ => format!("// {c}"),
    }
}

/// Whether a union is a number or a text, as the times of animations are.
pub fn number_or_text(u: &margen_bindgen::types::Union) -> bool {
    matches!(u.members.as_slice(), [Ty::Float { .. }, Ty::Str { .. }])
}

/// The interface of a union a variable of type `have` is passed as.
fn union_member(u: &margen_bindgen::types::Union, have: Option<&Ty>) -> String {
    let names: Vec<&String> = u.members.iter().filter_map(|m| if let Ty::Interface(n) = m { Some(n) } else { None }).collect();
    match have.map(|t| t.inner()) {
        Some(Ty::Interface(h)) if names.contains(&h) => h.clone(),
        _ => names.first().map(|n| (*n).clone()).unwrap_or_default(),
    }
}

fn literal(lang: Lang, a: &Arg, p: &Param, ty: &Ty, var_ty: Option<&Ty>) -> String {
    let wrap_some = |s: String| if lang == Lang::Rust && (p.ty.is_nullable() || p.omittable()) && !matches!(a, Arg::Null) && !matches!(ty, Ty::Sequence(_)) { format!("Some({s})") } else { s };
    match a {
        Arg::Null => match lang {
            Lang::Rust => "None".into(),
            Lang::Python => "None".into(),
            Lang::Cpp => match p.ty.inner() {
                Ty::Interface(_) => "nullptr".into(),
                _ => "std::nullopt".into(),
            },
            _ => "null".into(),
        },
        Arg::Bool(b) => wrap_some(if lang == Lang::Python { if *b { "True".into() } else { "False".into() } } else { b.to_string() }),
        Arg::Num(n) => wrap_some(match (lang, ty.inner()) {
            (Lang::Rust, Ty::Union(u)) => format!("&{}::F64({n}{})", lang::rust_union(u), if n.contains('.') { "" } else { ".0" }),
            (Lang::Cpp, Ty::Union(_)) if !n.contains('.') => format!("{n}.0"),
            (Lang::Rust | Lang::Cpp, Ty::Float { .. }) if !n.contains('.') => format!("{n}.0"),
            _ => n.clone(),
        }),
        Arg::Str(s) => match (lang, ty.inner()) {
            (Lang::Rust, Ty::Union(u)) => format!("{}::String(\"{s}\".into())", lang::rust_union(u)),
            (Lang::Rust, Ty::Enum(e)) => wrap_some(format!("{}::{}", lang::type_name(lang, e), naming::enum_value_rust(s))),
            (Lang::Cpp, Ty::Enum(e)) => format!("margen::{}::{}", lang::type_name(lang, e), naming::enum_value_rust(s)),
            _ => wrap_some(format!("\"{s}\"")),
        },
        Arg::Var(v) => match (lang, ty.inner()) {
            (Lang::Rust, t) if t.is_plain() => wrap_some(v.clone()),
            (Lang::Rust, Ty::Union(u)) => {
                let member = union_member(u, var_ty);
                let mty = lang::type_name(Lang::Rust, &member);
                // A variable of a derived interface is converted through Deref (`Node::clone(&element)`).
                let value = match var_ty.map(|t| t.inner()) {
                    Some(Ty::Interface(h)) if *h != member => format!("{mty}::clone(&{v})"),
                    _ => format!("{v}.clone()"),
                };
                // A variadic item is a value in a slice; a single argument is passed by reference.
                let amp = if p.variadic { "" } else { "&" };
                format!("{amp}{}::{mty}({value})", lang::rust_union(u))
            }
            (Lang::Rust, _) => wrap_some(format!("&{v}")),
            (Lang::Cpp, Ty::Union(_)) if p.variadic => v.clone(),
            (Lang::Cpp, Ty::Union(_)) => format!("&{v}"),
            (Lang::Cpp, Ty::Interface(_)) if p.ty.is_nullable() || p.omittable() => format!("&{v}"),
            _ => v.clone(),
        },
    }
}

fn omitted_rust(p: &Param) -> Option<String> {
    if p.omittable() || p.variadic {
        return Some(if p.variadic { "&[]".into() } else { "None".into() });
    }
    p.default.as_ref().map(|v| match (&p.ty, v) {
        (Ty::Enum(e), Value::Str(s)) => format!("{}::{}", naming::rust_type(e), naming::enum_value_rust(s)),
        (Ty::Float { .. }, Value::Int(i)) => format!("{i}.0"),
        (_, v) => v.to_string(),
    })
}

/// A variable's name in a language: the web's camel case in JavaScript, snake case elsewhere, with `_` added to a word
/// the language reserves (`type` in Rust, `class` in Python and C++, `default` in JavaScript), so the example compiles.
pub fn var_ident(lang: Lang, web_name: &str) -> String {
    const RUST: &[&str] = &["as", "async", "await", "box", "break", "const", "continue", "crate", "dyn", "else", "enum", "extern", "false", "fn", "for", "if", "impl", "in", "let", "loop", "match", "mod", "move", "mut", "pub", "ref", "return", "self", "static", "struct", "super", "trait", "true", "try", "type", "unsafe", "use", "where", "while", "yield"];
    const PYTHON: &[&str] = &["and", "as", "assert", "async", "await", "break", "class", "continue", "def", "del", "elif", "else", "except", "finally", "for", "from", "global", "if", "import", "in", "is", "lambda", "nonlocal", "not", "or", "pass", "raise", "return", "try", "while", "with", "yield"];
    const C: &[&str] = &["auto", "bool", "break", "case", "char", "const", "continue", "default", "do", "double", "else", "enum", "extern", "false", "float", "for", "goto", "if", "inline", "int", "long", "register", "restrict", "return", "short", "signed", "sizeof", "static", "struct", "switch", "true", "typedef", "union", "unsigned", "void", "volatile", "while"];
    const CPP: &[&str] = &["class", "delete", "explicit", "export", "friend", "mutable", "namespace", "new", "operator", "private", "protected", "public", "template", "this", "throw", "typeid", "typename", "using", "virtual"];
    const JS: &[&str] = &["break", "case", "catch", "class", "const", "continue", "debugger", "default", "delete", "do", "else", "enum", "export", "extends", "false", "finally", "for", "function", "if", "import", "in", "instanceof", "let", "new", "null", "return", "super", "switch", "this", "throw", "true", "try", "typeof", "var", "void", "while", "with", "yield"];
    let name = if lang == Lang::Bun { web_name.to_string() } else { naming::snake(web_name) };
    let reserved = match lang {
        Lang::Rust => RUST.contains(&name.as_str()),
        Lang::Python => PYTHON.contains(&name.as_str()),
        Lang::C => C.contains(&name.as_str()),
        Lang::Cpp => C.contains(&name.as_str()) || CPP.contains(&name.as_str()),
        Lang::Bun => JS.contains(&name.as_str()),
    };
    if reserved {
        format!("{name}_")
    } else {
        name
    }
}

fn call_args(lang: Lang, call: &Call) -> String {
    let mut parts: Vec<String> = Vec::new();
    if call.f.explicit_document {
        let document = var_ident(lang, "document");
        parts.push(if lang == Lang::Rust { format!("&{document}") } else { document });
    }
    for ra in &call.args {
        if ra.param.variadic {
            let e = match &ra.param.ty {
                Ty::Sequence(e) => (**e).clone(),
                t => t.clone(),
            };
            let items: Vec<String> = ra.rest.iter().zip(ra.rest_tys.iter()).map(|(a, t)| literal(lang, a, &ra.param, &e, t.as_ref())).collect();
            match lang {
                Lang::Rust => parts.push(format!("&[{}]", items.join(", "))),
                Lang::Cpp if matches!(e.inner(), Ty::Union(_)) => {
                    let Ty::Union(u) = e.inner() else { unreachable!() };
                    parts.push(format!("std::vector<margen::{}>{{ {} }}", lang::rust_union(u), items.join(", ")));
                }
                Lang::Cpp => parts.push(format!("{{ {} }}", items.join(", "))),
                _ => parts.extend(items),
            }
            continue;
        }
        match &ra.arg {
            Some(a) => parts.push(literal(lang, a, &ra.param, &ra.param.ty, ra.var_ty.as_ref())),
            None => {
                if lang == Lang::Rust {
                    if let Some(s) = omitted_rust(&ra.param) {
                        parts.push(s);
                    }
                }
            }
        }
    }
    // Trailing omitted arguments are simply left out where the language allows it.
    parts.join(", ")
}

fn callee(api: &Api, lang: Lang, call: &Call) -> String {
    let iface = &api.interfaces[&call.iface];
    let m = iface.members.iter().find(|m| m.name == call.member).expect("resolved member");
    match lang {
        Lang::Rust => {
            let name = if iface.margen_only { lang::rust_signature(api, &call.f).split('(').next().unwrap().rsplit(' ').next().unwrap().to_string() } else { margen_bindgen::emit_rust::method_name(&call.f) };
            match &call.recv {
                Some(r) => format!("{r}.{name}"),
                None if iface.margen_only && iface.kind == crate::api::IfaceKind::Namespace => format!("{}::{name}", iface.package.replace('-', "_")),
                None => format!("{}::{name}", lang::type_name(lang, &iface.name)),
            }
        }
        Lang::Cpp => {
            // The header's own name, which differs where C++ or a base class already uses the plain one.
            let given = call.args.iter().filter(|a| a.arg.is_some() || a.param.variadic).count() + usize::from(call.f.explicit_document);
            let name = match api.cpp_name(&iface.name, &m.name, call.f.kind, given) {
                Some(name) if call.f.kind != FnKind::Constructor => name.rsplit("::").next().unwrap_or(name).to_string(),
                Some(name) => return format!("margen::{}::{name}", lang::type_name(lang, &iface.name)),
                None => lang::member_name(lang, iface, m),
            };
            match (&call.recv, call.f.kind) {
                (_, FnKind::Constructor) => format!("margen::{name}"),
                (Some(r), FnKind::Setter) => format!("{r}.set_{}", lang::member_name(lang, iface, m)),
                (Some(r), _) => format!("{r}.{name}"),
                (None, _) if iface.margen_only => format!("margen::{}::{name}", iface.name),
                (None, _) => format!("margen::{}::{name}", lang::type_name(lang, &iface.name)),
            }
        }
        Lang::Python => {
            let name = lang::member_name(lang, iface, m);
            match &call.recv {
                // Python asks an object for its text with `str`.
                Some(r) if m.name == "toString" => format!("str({r})"),
                Some(r) => format!("{r}.{name}"),
                None if call.f.kind == FnKind::Constructor => iface.name.clone(),
                None if iface.margen_only => name,
                None => format!("{}.{name}", iface.name),
            }
        }
        Lang::Bun => match &call.recv {
            Some(r) => format!("{r}.{}", call.member),
            None if call.f.kind == FnKind::Constructor => format!("new {}", iface.name),
            None if iface.margen_only => call.member.clone(),
            None => format!("{}.{}", iface.name, call.member),
        },
        Lang::C => call.f.c_name.clone(),
    }
}

fn expr(api: &Api, lang: Lang, call: &Call) -> String {
    let c = callee(api, lang, call);
    let args = call_args(lang, call);
    let q = if lang == Lang::Rust && call.f.status { "?" } else { "" };
    match (lang, call.f.kind) {
        (Lang::Python | Lang::Bun, FnKind::Getter) => c,
        (Lang::Python, _) if call.member == "toString" => c,
        (Lang::Python | Lang::Bun, FnKind::Setter) => format!("{c} = {args}"),
        (Lang::Cpp, FnKind::Getter) => format!("{c}({args})"),
        _ => format!("{c}({args}){q}"),
    }
}

/// An object that may be missing.
fn is_optional_object(t: &Ty) -> bool {
    matches!(t, Ty::Nullable(x) if matches!(**x, Ty::Interface(_)))
}

/// One line. `unwrap`: the result may be null and is used later, so the example says it is there: Rust returns early
/// on `None`, C++ takes the optional's `value()` (which throws if it is empty), TypeScript asserts it with `!`.
fn render_line(r: &Resolved, api: &Api, lang: Lang, l: &Line, unwrap: bool) -> String {
    let _ = r;
    match l {
        Line::Comment(c) => comment(lang, c),
        Line::Show { .. } => String::new(),
        Line::Let { name, call } => {
            let e = expr(api, lang, call);
            match lang {
                Lang::Rust if unwrap => format!("let Some({name}) = {e} else {{ return Ok(()) }};"),
                Lang::Rust => format!("let {name} = {e};"),
                Lang::Cpp if unwrap => format!("auto {name} = {e}.value();"),
                Lang::Cpp => format!("auto {name} = {e};"),
                Lang::Python => format!("{name} = {e}"),
                Lang::Bun if unwrap => format!("const {name} = {e}!;"),
                Lang::Bun => format!("const {name} = {e};"),
                Lang::C => unreachable!(),
            }
        }
        Line::Do { call } => {
            let e = expr(api, lang, call);
            if lang == Lang::Python {
                e
            } else {
                format!("{e};")
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// C: a whole function, so that every result is released and every error path is shown.

fn c_handle(n: &str) -> String {
    abi::handle(n)
}

/// The C expression for a variable of type `have` passed where `want` is expected (an upcast when they differ).
fn c_cast(var: &str, have: &str, want: &str) -> String {
    if have == want {
        var.to_string()
    } else {
        format!("{}_as_{}({var})", c_handle(have), naming::snake(want))
    }
}

fn c_null(p: &Param) -> String {
    match p.ty.inner() {
        _ if p.ty.inner().is_plain() && !(p.omittable() || p.ty.is_nullable()) => p.default.as_ref().map(|v| c_value(&p.ty, v)).unwrap_or_else(|| "0".into()),
        t if t.is_plain() => format!("({}){{ .has_value = false }}", abi::optional(t)),
        Ty::Str { .. } => "margen_str_from_cstr(NULL)".into(),
        Ty::Sequence(e) => format!("({}){{ NULL, 0 }}", abi::slice(e)),
        _ => "NULL".into(),
    }
}

fn c_value(t: &Ty, v: &Value) -> String {
    match (t.inner(), v) {
        (Ty::Enum(e), Value::Str(s)) => format!("MARGEN_{}_{}", naming::upper_snake(e), naming::enum_value_c(s)),
        (_, v) => v.to_string(),
    }
}

fn c_arg(r: &Resolved, ra: &ResolvedArg, pre: &mut Vec<String>, n: &mut usize) -> String {
    let p = &ra.param;
    if p.variadic {
        let e = match &p.ty {
            Ty::Sequence(e) => (**e).clone(),
            t => t.clone(),
        };
        *n += 1;
        let items: Vec<String> = ra
            .rest
            .iter()
            .map(|a| match (a, e.inner()) {
                (Arg::Str(s), Ty::Union(u)) => {
                    let st = Ty::Str { atom: false, null_to_empty: false };
                    let m = u.members.iter().find(|m| matches!(m, Ty::Str { .. })).unwrap_or(&st);
                    format!("{{ .tag = {}, .value.{} = margen_str_from_cstr(\"{s}\") }}", abi::union_tag_value(u, m), abi::union_field(m))
                }
                (Arg::Str(s), _) => format!("margen_str_from_cstr(\"{s}\")"),
                (Arg::Var(v), _) => {
                    let have = r.var(v).map(|x| x.ty.inner().clone());
                    match (have, e.inner()) {
                        (Some(Ty::Interface(h)), Ty::Interface(w)) => c_cast(v, &h, w),
                        (Some(Ty::Interface(h)), Ty::Union(u)) => {
                            let member = union_member(u, Some(&Ty::Interface(h.clone())));
                            let mt = Ty::Interface(member.clone());
                            format!("{{ .tag = {}, .value.{} = {} }}", abi::union_tag_value(u, &mt), abi::union_field(&mt), c_cast(v, &h, &member))
                        }
                        _ => v.clone(),
                    }
                }
                (Arg::Num(x), _) => x.clone(),
                (Arg::Bool(b), _) => b.to_string(),
                (Arg::Null, _) => "NULL".into(),
            })
            .collect();
        if items.is_empty() {
            return format!("({}){{ NULL, 0 }}", abi::slice(&e));
        }
        let elem = match e.inner() {
            Ty::Str { .. } => "margen_str".to_string(),
            Ty::Interface(w) => format!("{}* const", c_handle(w)),
            Ty::Union(u) => abi::union_c(u),
            t => abi::scalar(t),
        };
        // One array per variadic call; the second and later ones in an example are numbered so the names differ.
        let name = if *n == 1 { format!("{}_items", naming::snake(&p.idl_name)) } else { format!("{}_items_{n}", naming::snake(&p.idl_name)) };
        pre.push(format!("{elem} {name}[] = {{ {} }};", items.join(", ")));
        return format!("({}){{ {name}, {} }}", abi::slice(&e), items.len());
    }
    let Some(a) = &ra.arg else { return c_null(p) };
    let optional = p.omittable() || p.ty.is_nullable();
    match (a, p.ty.inner()) {
        (Arg::Null, _) => c_null(p),
        (Arg::Str(s), Ty::Enum(e)) if !optional => format!("MARGEN_{}_{}", naming::upper_snake(e), naming::enum_value_c(s)),
        (Arg::Str(s), Ty::Enum(e)) => format!("({}){{ .has_value = true, .value = MARGEN_{}_{} }}", abi::optional(p.ty.inner()), naming::upper_snake(e), naming::enum_value_c(s)),
        (Arg::Str(s), _) => format!("margen_str_from_cstr(\"{s}\")"),
        (Arg::Num(x) | Arg::Var(x), t) if t.is_plain() && optional => format!("({}){{ .has_value = true, .value = {x} }}", abi::optional(t)),
        (Arg::Bool(b), t) if optional => format!("({}){{ .has_value = true, .value = {b} }}", abi::optional(t)),
        (Arg::Num(x), Ty::Union(u)) => {
            format!("&({}){{ .tag = {}, .value.{} = {x} }}", abi::union_c(u), abi::union_tag_value(u, &u.members[0]), abi::union_field(&u.members[0]))
        }
        (Arg::Num(x), _) => x.clone(),
        (Arg::Bool(b), _) => b.to_string(),
        (Arg::Var(v), Ty::Interface(want)) => match ra.var_ty.as_ref().map(|t| t.inner()) {
            Some(Ty::Interface(have)) => c_cast(v, have, want),
            _ => v.clone(),
        },
        (Arg::Var(v), Ty::Str { .. }) if r.var(v).is_some_and(|x| x.free) => v.clone(),
        (Arg::Var(v), Ty::Str { .. }) => format!("margen_string_view({v})"),
        (Arg::Var(v), Ty::Union(u)) => {
            let have = ra.var_ty.as_ref().and_then(|t| if let Ty::Interface(h) = t.inner() { Some(h.clone()) } else { None }).unwrap_or_default();
            let member = union_member(u, ra.var_ty.as_ref());
            let mt = Ty::Interface(member.clone());
            format!("({}){{ .tag = {}, .value.{} = {} }}", abi::union_c(u), abi::union_tag_value(u, &mt), abi::union_field(&mt), c_cast(v, &have, &member))
        }
        (Arg::Var(v), _) => v.clone(),
    }
}

/// The C declaration, initial value and release statement of a result variable.
fn c_local(t: &Ty, name: &str) -> (String, Option<String>) {
    match t {
        Ty::Nullable(x) if x.is_plain() => (format!("{} {name} = {{ 0 }};", abi::optional(x)), None),
        Ty::Nullable(x) => c_local(x, name),
        Ty::Str { .. } => (format!("margen_string {name} = {{ NULL, 0 }};"), Some(format!("margen_string_free({name});"))),
        Ty::Union(u) => (format!("{} {name} = {{ .tag = MARGEN_{}_NONE }};", abi::union_result(u), u.name.to_uppercase()), Some(format!("{}_clear(&{name});", abi::union_result(u)))),
        Ty::Interface(n) => (format!("{}* {name} = NULL;", c_handle(n)), Some(format!("{}_release({name});", c_handle(n)))),
        Ty::Sequence(e) => (format!("{} {name} = {{ NULL, 0 }};", abi::array(e)), Some(format!("{}_free({name});", abi::array(e)))),
        Ty::Bool => (format!("bool {name} = false;"), None),
        t if t.is_plain() => (format!("{} {name} = 0;", abi::scalar(t)), None),
        other => (format!("/* {other} */ {name};"), None),
    }
}

fn render_c(r: &Resolved, api: &Api) -> String {
    render_c_function(r, api, "example", None)
}

/// The example as a C function called `function`. With `keep`, the function gives that variable to its caller through
/// a last parameter instead of releasing it.
pub fn render_c_function(r: &Resolved, api: &Api, function: &str, keep: Option<&str>) -> String {
    let r = &r.renamed(|v| var_ident(Lang::C, v));
    // Free variables become parameters: objects the caller already holds and keeps.
    let mut params: Vec<String> = r
        .vars
        .iter()
        .filter(|v| v.free)
        .map(|v| match v.ty.inner() {
            Ty::Interface(n) => format!("{}* {}", c_handle(n), v.name),
            Ty::Str { .. } => format!("margen_str {}", v.name),
            t if t.is_plain() => format!("{} {}", abi::scalar(t), v.name),
            other => format!("/* {other} */ {}", v.name),
        })
        .collect();
    if let Some(Ty::Interface(n)) = keep.and_then(|k| r.var(k)).map(|v| v.ty.inner()) {
        params.push(format!("{}** kept", c_handle(n)));
    }
    let mut decls: Vec<String> = vec!["margen_status status = MARGEN_OK;".into()];
    let mut releases: Vec<String> = Vec::new();
    let mut body: Vec<String> = Vec::new();
    let mut n = 0;
    // Whether any line jumps to `done:` (a function with no failing call needs no label).
    let mut jumps = false;
    let used_later = |idx: usize, name: &str| {
        r.lines[idx + 1..].iter().any(|l| match l {
            Line::Let { call, .. } | Line::Do { call } => call.recv.as_deref() == Some(name) || call.args.iter().any(|a| matches!(&a.arg, Some(Arg::Var(v)) if v == name)),
            Line::Comment(_) | Line::Show { .. } => false,
        })
    };
    for (idx, l) in r.lines.iter().enumerate() {
        match l {
            Line::Comment(c) => body.push(comment(Lang::C, c)),
            Line::Show { name } => body.push(r.show(api, Lang::C, name)),
            Line::Let { call, .. } | Line::Do { call } => {
                // A failing call with a result writes it through a pointer even when the example ignores it: C needs
                // somewhere to put it (and to free it from).
                let target = match l {
                    Line::Let { name, .. } => Some(name.clone()),
                    _ if call.f.status && call.f.ret != Ty::Undefined => Some(format!("{}_result", naming::snake(&call.member))),
                    _ => None,
                };
                let mut pre = Vec::new();
                let mut args: Vec<String> = Vec::new();
                if call.f.explicit_document {
                    args.push(var_ident(Lang::C, "document"));
                }
                let has_self = !call.f.is_static && call.f.kind != FnKind::Constructor;
                if has_self {
                    let recv = call.recv.clone().unwrap_or_default();
                    args.push(c_cast(&recv, &call.recv_ty, &call.f.iface));
                }
                for ra in &call.args {
                    args.push(c_arg(r, ra, &mut pre, &mut n));
                }
                body.extend(pre);
                if let Some(t) = &target {
                    let (decl, release) = c_local(&call.result, t);
                    decls.push(decl);
                    if let Some(rel) = release.filter(|_| keep != Some(t.as_str())) {
                        releases.push(rel);
                    }
                }
                if call.f.status {
                    if let Some(t) = &target {
                        args.push(format!("&{t}"));
                    }
                    body.push(format!("status = {}({});", call.f.c_name, args.join(", ")));
                    body.push("if (status != MARGEN_OK)\n        goto done;".into());
                    jumps = true;
                } else if let Some(t) = &target {
                    body.push(format!("{t} = {}({});", call.f.c_name, args.join(", ")));
                } else {
                    body.push(format!("{}({});", call.f.c_name, args.join(", ")));
                }
                if let Some(t) = &target {
                    if matches!(&call.result, Ty::Nullable(x) if matches!(**x, Ty::Interface(_))) && used_later(idx, t) {
                        body.push(format!("if ({t} == NULL)\n        goto done; /* null: nothing matched */"));
                        jumps = true;
                    }
                }
            }
        }
    }
    let mut o = String::new();
    let _ = writeln!(o, "static margen_status {function}({})\n{{", if params.is_empty() { "void".to_string() } else { params.join(", ") });
    for d in &decls {
        let _ = writeln!(o, "    {d}");
    }
    let _ = writeln!(o);
    for b in &body {
        let _ = writeln!(o, "    {b}");
    }
    let _ = writeln!(o, "{}", if jumps { "\ndone:" } else { "" });
    if let Some(k) = keep {
        let _ = writeln!(o, "    *kept = {k};");
    }
    // Release in reverse order of creation; releasing NULL and freeing a null string do nothing.
    for rel in releases.iter().rev() {
        let _ = writeln!(o, "    {rel}");
    }
    let _ = writeln!(o, "    return status;\n}}");
    o.trim_end().to_string()
}
