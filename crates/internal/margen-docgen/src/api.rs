//! The documented API: every interface Margen exposes, with every member, its C functions and whether it is available.
//!
//! Two sources feed it. The web APIs come from margen-bindgen's model and binding plan, so a member is listed with exactly
//! the C functions the generated headers declare, or with the reason the generator skipped it. The Margen-only parts of
//! the public API (`Window`, the engines, the output functions) are written by hand in each binding, and some are only
//! planned; they are described as WebIDL in `docs/reference/margen.idl` and get their signatures here by the same rules
//! (docs/BINDINGS.md, sections 9 to 13). Which language has which of them is not said here: [`crate::surface`] reads that
//! from the bindings.

use margen_bindgen::groups::{self, Group};
use margen_bindgen::idl::{self, Argument, DefKind, Definition, ExtAttrs, Member as IdlMember, MemberKind as IdlKind, Type, Value};
use margen_bindgen::model::{self, InterfaceKind, Model};
use margen_bindgen::naming;
use margen_bindgen::plan::{Call, FnKind, Function, Param, Plan};
use margen_bindgen::types::{self, IntKind, Ty, Union};
use margen_bindgen::Bindings;
use std::collections::BTreeMap;

/// What kind of thing an interface page documents.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum IfaceKind {
    Interface,
    /// A WebIDL `namespace` (`CSS`) or a Margen output module (`boxlayout`): functions without an object.
    Namespace,
    /// An object the caller implements (`EventListener`, `NodeFilter`).
    CallbackInterface,
}

/// The kind of one member.
#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub enum MemberKind {
    Constructor,
    Attribute { readonly: bool, is_static: bool },
    Operation { is_static: bool },
    Constant,
}

impl MemberKind {
    pub fn is_static(self) -> bool {
        matches!(self, MemberKind::Attribute { is_static: true, .. } | MemberKind::Operation { is_static: true })
    }
    /// Section of the reference page the member is listed in.
    pub fn section(self) -> &'static str {
        match self {
            MemberKind::Constructor => "Constructor",
            MemberKind::Attribute { is_static: false, .. } => "Properties",
            MemberKind::Operation { is_static: false } => "Methods",
            MemberKind::Attribute { is_static: true, .. } | MemberKind::Operation { is_static: true } => "Static members",
            MemberKind::Constant => "Constants",
        }
    }
}

/// Whether a member can be called today.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Availability {
    /// Generated: the C ABI declares it and every language binding wraps it.
    Generated,
    /// Not generated; `reason` is margen-bindgen's label for why, `detail` its explanation.
    Skipped { reason: String, detail: String },
    /// A Margen-only member. The bindings write it by hand, or it is only planned: [`crate::surface::Surface::built`] knows,
    /// for each language.
    MargenOnly,
}

impl Availability {
    pub fn is_generated(&self) -> bool {
        matches!(self, Availability::Generated)
    }
}

/// A constant: its C macro, type and value.
#[derive(Clone, Debug)]
pub struct Constant {
    pub c_name: String,
    pub ty: Ty,
    pub value: Value,
}

#[derive(Clone, Debug)]
pub struct Member {
    /// The web name: `getAttribute`, `id`, `constructor`, `toString`, `ELEMENT_NODE`.
    pub name: String,
    pub kind: MemberKind,
    /// Each WebIDL declaration of the member (one per overload).
    pub idl: Vec<String>,
    /// The IDL file that declares it (a partial interface or mixin file for members that come from one).
    pub file: String,
    /// The mixin it comes from (`ParentNode` for `querySelector`), which names its anchor in the spec.
    pub mixin: Option<String>,
    /// Its C functions: the getter then the setter of an attribute, every overload of an operation.
    pub functions: Vec<Function>,
    pub constant: Option<Constant>,
    pub availability: Availability,
}

impl Member {
    pub fn getter(&self) -> Option<&Function> {
        self.functions.iter().find(|f| f.kind == FnKind::Getter)
    }
    pub fn setter(&self) -> Option<&Function> {
        self.functions.iter().find(|f| f.kind == FnKind::Setter)
    }
}

#[derive(Clone, Debug)]
pub struct Interface {
    /// The web name (`Element`, `DOMTokenList`, `CSS`, `Window`, `boxlayout`).
    pub name: String,
    pub kind: IfaceKind,
    pub parent: Option<String>,
    /// The main IDL file.
    pub file: String,
    /// Its group in the C ABI; `None` for the Margen-only interfaces, which no generator writes.
    pub group: Option<Group>,
    /// The package that provides it in every language (`margen`, `margen-boxlayout`).
    pub package: String,
    pub members: Vec<Member>,
    /// From `docs/reference/margen.idl`: no web standard has it.
    pub margen_only: bool,
}

/// Everything the documentation describes.
pub struct Api {
    /// The C++ header's names: by interface, member and kind, with the number of arguments each declaration takes.
    pub cpp_names: BTreeMap<(String, String), Vec<(bool, usize, String)>>,
    pub bindings: Bindings,
    /// Interfaces by name, web APIs and Margen-only together.
    pub interfaces: BTreeMap<String, Interface>,
    /// Dictionaries, enumerations and callbacks of the Margen-only API (the web ones are in `bindings.model`).
    pub margen_defs: Vec<Definition>,
}

/// The package a group's members are installed with (docs/BINDINGS.md, "The public API": packages mirror the crates, and
/// `margen` holds `Window` and the DOM).
pub fn package_of_group(g: Group) -> String {
    match groups::info(g).crate_name {
        "domtree" | "markdom" | "svgdom" => "margen".to_string(),
        other => format!("margen-{other}"),
    }
}

impl Api {
    /// Builds the API from parsed WebIDL files and the text of `docs/reference/margen.idl`.
    pub fn build(files: Vec<model::SourceFile>, features: idl::Features, margen_idl: &str) -> Result<Api, String> {
        let bindings = Bindings::build(files, features.clone());
        let mut interfaces = BTreeMap::new();
        for report in &bindings.plan.reports {
            if report.interface_skip.is_some() {
                continue;
            }
            let Some(group) = report.group else { continue };
            let iface = web_interface(&bindings.model, &bindings.plan, &report.name, group);
            interfaces.insert(iface.name.clone(), iface);
        }
        let margen_defs = idl::parse(margen_idl, "margen.idl", &features).map_err(|e| format!("docs/reference/margen.idl: {e}"))?;
        let resolver = Resolver { model: &bindings.model, local: &margen_defs };
        for def in &margen_defs {
            if let Some(iface) = margen_interface(&resolver, def)? {
                if interfaces.contains_key(&iface.name) {
                    return Err(format!("docs/reference/margen.idl: {} is already a web interface", iface.name));
                }
                interfaces.insert(iface.name.clone(), iface);
            }
        }
        Ok(Api { cpp_names: BTreeMap::new(), bindings, interfaces, margen_defs })
    }

    /// What the C++ header calls a member: the declaration that takes as many arguments, or the longest one.
    pub fn cpp_name(&self, interface: &str, member: &str, kind: FnKind, arguments: usize) -> Option<&str> {
        let all = self.cpp_names.get(&(interface.to_string(), member.to_string()))?;
        let mut same = all.iter().filter(|(setter, ..)| *setter == (kind == FnKind::Setter));
        let exact = same.clone().find(|(_, n, _)| *n == arguments);
        exact.or_else(|| same.next()).map(|(_, _, name)| name.as_str())
    }

    pub fn model(&self) -> &Model {
        &self.bindings.model
    }

    /// The ancestors of an interface, nearest first, across web and Margen-only interfaces.
    pub fn ancestors(&self, name: &str) -> Vec<String> {
        let mut out = Vec::new();
        let mut cur = self.interfaces.get(name).and_then(|i| i.parent.clone());
        while let Some(p) = cur {
            cur = self.interfaces.get(&p).and_then(|i| i.parent.clone());
            out.push(p);
        }
        out
    }

    /// The interfaces whose parent is `name`, sorted.
    pub fn children(&self, name: &str) -> Vec<String> {
        self.interfaces.values().filter(|i| i.parent.as_deref() == Some(name)).map(|i| i.name.clone()).collect()
    }

    /// Finds a member by interface and web name, looking through ancestors (as a script would).
    pub fn find_member(&self, iface: &str, member: &str) -> Option<(&Interface, &Member)> {
        let mut names = vec![iface.to_string()];
        names.extend(self.ancestors(iface));
        for n in names {
            if let Some(i) = self.interfaces.get(&n) {
                if let Some(m) = i.members.iter().find(|m| m.name == member) {
                    return Some((i, m));
                }
            }
        }
        None
    }

    /// The dictionary members of a Margen-only or web dictionary: (name, type, default, required), inherited first.
    pub fn dictionary_fields(&self, name: &str) -> Vec<(String, Ty, Option<Value>, bool)> {
        let resolver = Resolver { model: &self.bindings.model, local: &self.margen_defs };
        if let Some(Definition { kind: DefKind::Dictionary { members, parent, .. }, .. }) = self.margen_defs.iter().find(|d| d.name == name && matches!(d.kind, DefKind::Dictionary { .. })) {
            let mut out = parent.as_deref().map(|p| self.dictionary_fields(p)).unwrap_or_default();
            for dm in members {
                if let Ok(t) = resolver.resolve(&dm.ty) {
                    out.push((dm.name.clone(), t, dm.default.clone(), dm.required));
                }
            }
            return out;
        }
        let m = &self.bindings.model;
        if !m.dictionaries.contains_key(name) {
            return Vec::new();
        }
        m.dictionary_members(name)
            .into_iter()
            .filter_map(|(dm, _)| types::resolve(m, &dm.ty, &dm.ext, true).ok().map(|t| (dm.name.clone(), t, dm.default.clone(), dm.required)))
            // `(FramesPerSecond or AnimationFrameRatePreset) frameRate = "auto"` has no form in C, so the bindings leave it out.
            .filter(|(_, t, default, _)| !(matches!(t, Ty::Int(_) | Ty::Float { .. }) && matches!(default, Some(Value::Str(_)))))
            .collect()
    }

    /// The values of an enumeration, web or Margen-only.
    pub fn enum_values(&self, name: &str) -> Vec<String> {
        if let Some(e) = self.bindings.model.enums.get(name) {
            return e.values.clone();
        }
        self.margen_defs
            .iter()
            .find_map(|d| match &d.kind {
                DefKind::Enum { values } if d.name == name => Some(values.clone()),
                _ => None,
            })
            .unwrap_or_default()
    }

    /// The argument and return types of a callback function, web or Margen-only.
    pub fn callback_signature(&self, name: &str) -> Option<(Vec<(String, Ty)>, Ty)> {
        let resolver = Resolver { model: &self.bindings.model, local: &self.margen_defs };
        let (args, ret) = if let Some(c) = self.bindings.model.callbacks.get(name) {
            (c.args.clone(), c.ret.clone())
        } else {
            self.margen_defs.iter().find_map(|d| match &d.kind {
                DefKind::Callback { ret, args } if d.name == name => Some((args.clone(), ret.clone())),
                _ => None,
            })?
        };
        let args = args.iter().filter_map(|a| resolver.resolve(&a.ty).ok().map(|t| (a.name.clone(), t))).collect();
        let ret = resolver.resolve(&ret).unwrap_or(Ty::Undefined);
        Some((args, ret))
    }

    /// The operation of a callback interface (`handleEvent`, `acceptNode`): its arguments and return type.
    pub fn callback_interface_operation(&self, name: &str) -> Option<(String, Vec<(String, Ty)>, Ty)> {
        let m = &self.bindings.model;
        let iface = m.interfaces.get(name)?;
        iface.members.iter().find_map(|im| match &im.member.kind {
            IdlKind::Operation { name: op, args, ret, .. } => {
                let args = args.iter().filter_map(|a| types::resolve(m, &a.ty, &a.ext, false).ok().map(|t| (a.name.clone(), t))).collect();
                let ret = types::resolve(m, ret, &Default::default(), true).unwrap_or(Ty::Undefined);
                Some((op.clone(), args, ret))
            }
            _ => None,
        })
    }
}

/// One web interface from the plan: its members in IDL declaration order with their C functions or skip reasons.
fn web_interface(m: &Model, plan: &Plan, name: &str, group: Group) -> Interface {
    let src = &m.interfaces[name];
    let kind = match src.kind {
        InterfaceKind::Namespace => IfaceKind::Namespace,
        InterfaceKind::CallbackInterface => IfaceKind::CallbackInterface,
        InterfaceKind::Interface if name == "EventListener" => IfaceKind::CallbackInterface,
        InterfaceKind::Interface => IfaceKind::Interface,
    };
    let report = plan.reports.iter().find(|r| r.name == name);
    let fns: Vec<&Function> = plan.functions.iter().filter(|f| f.iface == name).collect();
    let mut members: Vec<Member> = Vec::new();
    for im in &src.members {
        let (mname, mkind) = match &im.member.kind {
            IdlKind::Const { name, .. } => (name.clone(), MemberKind::Constant),
            IdlKind::Attribute { name, readonly, is_static, .. } => (name.clone(), MemberKind::Attribute { readonly: *readonly, is_static: *is_static }),
            IdlKind::Operation { name, is_static, .. } if !name.is_empty() => (name.clone(), MemberKind::Operation { is_static: *is_static }),
            IdlKind::Constructor { .. } => ("constructor".to_string(), MemberKind::Constructor),
            // Unnamed getters, bare stringifiers and iterable declarations have no member of their own.
            _ => continue,
        };
        let decl = idl_decl(&im.member);
        if let Some(existing) = members.iter_mut().find(|x| x.name == mname && x.kind == mkind) {
            existing.idl.push(decl);
            continue;
        }
        let functions: Vec<Function> = fns
            .iter()
            .filter(|f| f.idl_name == mname && fn_matches(f.kind, f.is_static, mkind))
            .map(|f| (*f).clone())
            .collect();
        let constant = if mkind == MemberKind::Constant {
            plan.constants.iter().find(|c| c.0 == name && c.1 == mname).map(|c| Constant { c_name: c.2.clone(), ty: c.3.clone(), value: c.4.clone() })
        } else {
            None
        };
        let availability = if !functions.is_empty() || constant.is_some() {
            Availability::Generated
        } else {
            let described = describe(&im.member.kind);
            match report.and_then(|r| r.skipped.iter().find(|s| s.member == described)) {
                Some(s) => Availability::Skipped { reason: s.skip.kind.label().to_string(), detail: s.skip.detail.clone() },
                None => Availability::Skipped { reason: "not generated".into(), detail: "margen-bindgen generates no function for it".into() },
            }
        };
        members.push(Member { name: mname, kind: mkind, idl: vec![decl], file: im.file.clone(), mixin: im.mixin.clone(), functions, constant, availability });
    }
    // Functions with no member of their own in the IDL list: stringifiers (`toString`).
    for f in &fns {
        if members.iter().any(|x| x.functions.iter().any(|g| g.c_name == f.c_name)) {
            continue;
        }
        let kind = match f.kind {
            FnKind::Constructor => MemberKind::Constructor,
            FnKind::Getter | FnKind::Setter => MemberKind::Attribute { readonly: f.kind == FnKind::Getter, is_static: f.is_static },
            FnKind::Operation => MemberKind::Operation { is_static: f.is_static },
        };
        if let Some(existing) = members.iter_mut().find(|x| x.name == f.idl_name && x.kind == kind) {
            existing.functions.push((*f).clone());
            continue;
        }
        members.push(Member {
            name: f.idl_name.clone(),
            kind,
            idl: vec![f.idl.clone()],
            file: src.file.clone().unwrap_or_default(),
            mixin: None,
            functions: vec![(*f).clone()],
            constant: None,
            availability: Availability::Generated,
        });
    }
    Interface {
        name: name.to_string(),
        kind,
        parent: src.parent.clone(),
        file: src.file.clone().unwrap_or_default(),
        group: Some(group),
        package: package_of_group(group),
        members,
        margen_only: false,
    }
}

fn fn_matches(fk: FnKind, is_static: bool, mk: MemberKind) -> bool {
    match mk {
        MemberKind::Constructor => fk == FnKind::Constructor,
        MemberKind::Attribute { is_static: s, .. } => (fk == FnKind::Getter || fk == FnKind::Setter) && s == is_static,
        MemberKind::Operation { is_static: s } => fk == FnKind::Operation && s == is_static,
        MemberKind::Constant => false,
    }
}

/// The member as margen-bindgen names it in its skip list (`readonly attribute foo`, `bar(a, b)`).
fn describe(k: &IdlKind) -> String {
    match k {
        IdlKind::Const { name, .. } => format!("const {name}"),
        IdlKind::Attribute { name, readonly, is_static, .. } => {
            format!("{}{}attribute {name}", if *is_static { "static " } else { "" }, if *readonly { "readonly " } else { "" })
        }
        IdlKind::Operation { name, args, is_static, .. } => format!(
            "{}{}({})",
            if *is_static { "static " } else { "" },
            if name.is_empty() { "(unnamed)" } else { name },
            args.iter().map(|a| a.name.clone()).collect::<Vec<_>>().join(", ")
        ),
        IdlKind::Constructor { args } => format!("constructor({})", args.iter().map(|a| a.name.clone()).collect::<Vec<_>>().join(", ")),
        IdlKind::Stringifier => "stringifier".into(),
        IdlKind::Declaration { keyword, .. } => keyword.clone(),
    }
}

fn args_text(args: &[Argument]) -> String {
    args.iter()
        .map(|a| {
            let mut s = String::new();
            if a.optional {
                s.push_str("optional ");
            }
            s.push_str(&a.ty.to_string());
            if a.variadic {
                s.push_str("...");
            }
            s.push(' ');
            s.push_str(&a.name);
            if let Some(d) = &a.default {
                s.push_str(&format!(" = {d}"));
            }
            s
        })
        .collect::<Vec<_>>()
        .join(", ")
}

/// The WebIDL declaration of a member, without extended attributes: `readonly attribute DOMString id;`.
pub fn idl_decl(member: &IdlMember) -> String {
    match &member.kind {
        IdlKind::Const { ty, name, value } => format!("const {ty} {name} = {value};"),
        IdlKind::Attribute { ty, name, readonly, is_static, .. } => {
            format!("{}{}attribute {ty} {name};", if *is_static { "static " } else { "" }, if *readonly { "readonly " } else { "" })
        }
        IdlKind::Operation { ret, name, args, is_static, .. } => {
            format!("{}{ret} {name}({});", if *is_static { "static " } else { "" }, args_text(args))
        }
        IdlKind::Constructor { args } => format!("constructor({});", args_text(args)),
        IdlKind::Stringifier => "stringifier;".into(),
        IdlKind::Declaration { keyword, types, .. } => {
            format!("{keyword}<{}>;", types.iter().map(|t| t.to_string()).collect::<Vec<_>>().join(", "))
        }
    }
}

/// Resolves the types of `margen.idl`: its own definitions first, then the web model's.
struct Resolver<'a> {
    model: &'a Model,
    local: &'a [Definition],
}

impl Resolver<'_> {
    fn resolve(&self, t: &Type) -> Result<Ty, String> {
        let ty = self.resolve_inner(t)?;
        Ok(if t.nullable { Ty::Nullable(Box::new(ty)) } else { ty })
    }

    fn resolve_inner(&self, t: &Type) -> Result<Ty, String> {
        if t.union {
            let members = t.args.iter().map(|a| self.resolve(a)).collect::<Result<Vec<_>, _>>()?;
            let name = members.iter().map(|m| m.slug()).collect::<Vec<_>>().join("_or_");
            return Ok(Ty::Union(Union { name, members }));
        }
        let int = |k| Ok(Ty::Int(k));
        match t.name.as_str() {
            "undefined" | "void" => Ok(Ty::Undefined),
            "boolean" => Ok(Ty::Bool),
            "byte" => int(IntKind::I8),
            "octet" => int(IntKind::U8),
            "short" => int(IntKind::I16),
            "unsigned short" => int(IntKind::U16),
            "long" => int(IntKind::I32),
            "unsigned long" => int(IntKind::U32),
            "long long" => int(IntKind::I64),
            "unsigned long long" => int(IntKind::U64),
            "float" => Ok(Ty::Float { double: false, unrestricted: false }),
            "unrestricted float" => Ok(Ty::Float { double: false, unrestricted: true }),
            "double" => Ok(Ty::Float { double: true, unrestricted: false }),
            "unrestricted double" | "DOMHighResTimeStamp" => Ok(Ty::Float { double: true, unrestricted: true }),
            "DOMString" | "USVString" | "ByteString" | "CSSOMString" => Ok(Ty::Str { atom: false, null_to_empty: false }),
            "sequence" | "FrozenArray" => Ok(Ty::Sequence(Box::new(self.resolve(t.args.first().ok_or("sequence without a type")?)?))),
            name => {
                if let Some(d) = self.local.iter().find(|d| d.name == name && !matches!(d.kind, DefKind::Includes { .. })) {
                    return Ok(match &d.kind {
                        DefKind::Interface { .. } | DefKind::Namespace { .. } => Ty::Interface(name.to_string()),
                        DefKind::CallbackInterface { .. } => Ty::CallbackInterface(name.to_string()),
                        DefKind::Dictionary { .. } => Ty::Dictionary(name.to_string()),
                        DefKind::Enum { .. } => Ty::Enum(name.to_string()),
                        DefKind::Callback { .. } => Ty::Callback(name.to_string()),
                        DefKind::Typedef { ty } => return self.resolve(ty),
                        DefKind::Includes { .. } => unreachable!(),
                    });
                }
                types::resolve(self.model, t, &ExtAttrs::default(), true).map(|ty| ty.inner().clone()).map_err(|s| format!("type {name}: {}", s.detail))
            }
        }
    }
}

/// The C name of a Margen-only member, by the generator's rules (docs/BINDINGS.md, sections 10 and 16).
fn margen_c_name(iface: &str, member: &str, kind: FnKind) -> String {
    let p = format!("margen_{}", naming::snake(iface));
    match kind {
        FnKind::Constructor => format!("{p}_new"),
        FnKind::Setter => format!("{p}_set_{}", naming::snake(member)),
        _ => format!("{p}_{}", naming::snake(member)),
    }
}

fn margen_params(r: &Resolver, args: &[Argument]) -> Result<Vec<Param>, String> {
    args.iter()
        .map(|a| {
            let ty = r.resolve(&a.ty)?;
            let ty = if a.variadic { Ty::Sequence(Box::new(ty)) } else { ty };
            Ok(Param {
                idl_name: a.name.clone(),
                c_name: naming::c_ident(&naming::snake(&a.name)),
                ty,
                optional: a.optional,
                default: a.default.clone(),
                variadic: a.variadic,
                narrowed: false,
            })
        })
        .collect()
}

fn margen_function(iface: &str, member: &str, kind: FnKind, is_static: bool, idl: String, params: Vec<Param>, ret: Ty) -> Function {
    Function {
        c_name: margen_c_name(iface, member, kind),
        iface: iface.to_string(),
        idl_name: member.to_string(),
        group: groups::RUNTIME,
        kind,
        is_static,
        idl,
        ctx: Vec::new(),
        explicit_document: false,
        params,
        ret,
        // Getters return their value; everything else can fail (docs/BINDINGS.md, section 9).
        status: kind != FnKind::Getter,
        call: Call::Glue { name: String::new() },
        result_field: None,
        return_value_arg: None,
        setting: None,
        geometry: None,
        conditional: Vec::new(),
        renamed_from: None,
    }
}

/// One interface or namespace of `margen.idl`. Its `[Package=...]` extended attribute names the package that provides it.
fn margen_interface(r: &Resolver, def: &Definition) -> Result<Option<Interface>, String> {
    let (members, parent, kind) = match &def.kind {
        DefKind::Interface { members, parent, mixin: false, .. } => (members, parent.clone(), IfaceKind::Interface),
        DefKind::Namespace { members, .. } => (members, None, IfaceKind::Namespace),
        _ => return Ok(None),
    };
    let package = def.ext.get_unquoted("Package").unwrap_or_else(|| "margen".to_string());
    let mut out: Vec<Member> = Vec::new();
    for im in members {
        let decl = idl_decl(im);
        let (name, mkind, functions) = match &im.kind {
            IdlKind::Constructor { args } => {
                let f = margen_function(&def.name, "constructor", FnKind::Constructor, false, decl.clone(), margen_params(r, args)?, Ty::Interface(def.name.clone()));
                ("constructor".to_string(), MemberKind::Constructor, vec![f])
            }
            IdlKind::Attribute { ty, name, readonly, is_static, .. } => {
                let t = r.resolve(ty).map_err(|e| format!("{}.{name}: {e}", def.name))?;
                let mut fs = vec![margen_function(&def.name, name, FnKind::Getter, *is_static, decl.clone(), Vec::new(), t.clone())];
                if !readonly {
                    let p = Param { idl_name: "value".into(), c_name: "value".into(), ty: t, optional: false, default: None, variadic: false, narrowed: false };
                    fs.push(margen_function(&def.name, name, FnKind::Setter, *is_static, decl.clone(), vec![p], Ty::Undefined));
                }
                (name.clone(), MemberKind::Attribute { readonly: *readonly, is_static: *is_static }, fs)
            }
            IdlKind::Operation { ret, name, args, is_static, .. } => {
                let t = r.resolve(ret).map_err(|e| format!("{}.{name}: {e}", def.name))?;
                let st = *is_static || kind == IfaceKind::Namespace;
                let f = margen_function(&def.name, name, FnKind::Operation, st, decl.clone(), margen_params(r, args).map_err(|e| format!("{}.{name}: {e}", def.name))?, t);
                (name.clone(), MemberKind::Operation { is_static: st }, vec![f])
            }
            _ => continue,
        };
        out.push(Member { name, kind: mkind, idl: vec![decl], file: "margen.idl".into(), mixin: None, functions, constant: None, availability: Availability::MargenOnly });
    }
    Ok(Some(Interface { name: def.name.clone(), kind, parent, file: "margen.idl".into(), group: None, package, members: out, margen_only: true }))
}

/// The IDL text of a Margen-only dictionary, enumeration or callback, for the pages that list them.
pub fn margen_type_decl(def: &Definition) -> Option<String> {
    match &def.kind {
        DefKind::Dictionary { members, parent, .. } => {
            let mut s = format!("dictionary {}{} {{\n", def.name, parent.as_ref().map(|p| format!(" : {p}")).unwrap_or_default());
            for m in members {
                s.push_str(&format!(
                    "    {}{} {}{};\n",
                    if m.required { "required " } else { "" },
                    m.ty,
                    m.name,
                    m.default.as_ref().map(|d| format!(" = {d}")).unwrap_or_default()
                ));
            }
            s.push_str("};");
            Some(s)
        }
        DefKind::Enum { values } => Some(format!("enum {} {{ {} }};", def.name, values.iter().map(|v| format!("\"{v}\"")).collect::<Vec<_>>().join(", "))),
        DefKind::Callback { ret, args } => Some(format!("callback {} = {ret} ({});", def.name, args_text(args))),
        _ => None,
    }
}
