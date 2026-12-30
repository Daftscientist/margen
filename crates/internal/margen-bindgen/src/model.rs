//! The resolved model of all IDL files: partial interfaces merged into their interface, mixins included, typedefs and
//! type names resolved, and WebKit's C++ naming rules applied.

use crate::groups::{self, Group};
use crate::idl::{self, Argument, DefKind, Definition, ExtAttrs, Features, Member, MemberKind, Type, Value};
use crate::naming;
use std::collections::{BTreeMap, BTreeSet};

/// One parsed `.idl` file.
pub struct SourceFile {
    /// Path relative to `webkit/Source/WebCore`, with `/` separators.
    pub path: String,
    pub defs: Vec<Definition>,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum InterfaceKind {
    Interface,
    CallbackInterface,
    Namespace,
}

/// A member of an interface after merging, with where it came from.
#[derive(Clone, Debug)]
pub struct IMember {
    pub member: Member,
    /// The file that declares the member (a partial interface or mixin file for members that do not come from the main file).
    pub file: String,
    /// The mixin it came from, if any.
    pub mixin: Option<String>,
}

pub struct Interface {
    pub name: String,
    pub kind: InterfaceKind,
    /// The file with the main (non-partial) definition. `None` if only partial definitions exist.
    pub file: Option<String>,
    pub parent: Option<String>,
    pub ext: ExtAttrs,
    pub members: Vec<IMember>,
    /// Mixins included, in the order the `includes` statements were found.
    pub includes: Vec<String>,
}

pub struct Mixin {
    pub name: String,
    pub file: String,
    pub members: Vec<IMember>,
}

pub struct Dictionary {
    pub name: String,
    pub file: String,
    pub parent: Option<String>,
    pub members: Vec<(idl::DictMember, String)>,
    pub ext: ExtAttrs,
}

pub struct Enumeration {
    pub name: String,
    pub file: String,
    pub values: Vec<String>,
    pub ext: ExtAttrs,
}

pub struct CallbackFunction {
    pub name: String,
    pub file: String,
    pub ret: Type,
    pub args: Vec<Argument>,
    pub ext: ExtAttrs,
}

pub struct Typedef {
    pub name: String,
    pub file: String,
    pub ty: Type,
}

/// What a type name refers to.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum NameKind {
    Interface,
    CallbackInterface,
    Namespace,
    Mixin,
    Dictionary,
    Enum,
    Callback,
    Typedef,
}

pub struct Model {
    pub files: Vec<SourceFile>,
    pub interfaces: BTreeMap<String, Interface>,
    pub mixins: BTreeMap<String, Mixin>,
    pub dictionaries: BTreeMap<String, Dictionary>,
    pub enums: BTreeMap<String, Enumeration>,
    pub callbacks: BTreeMap<String, CallbackFunction>,
    pub typedefs: BTreeMap<String, Typedef>,
    pub features: Features,
    /// Problems found while merging (duplicate definitions, unknown mixins); reported, never fatal.
    pub warnings: Vec<String>,
    /// IDL names of interfaces renamed by `[InterfaceName]`, mapped to the visible name.
    pub aliases: BTreeMap<String, String>,
}

/// WebIDL that Margen adds to WebKit's: declarations of its own, and members that WebKit writes in terms of JavaScript
/// values or in hand-written bindings. A member of a partial interface or mixin in one of these files replaces the members of
/// the same name. The paths start with [`OVERLAY_DIR`], which no WebKit file does; `groups.rs` lists them like the others.
pub const OVERLAYS: &[(&str, &str)] = &[
    ("margen/SVG2.idl", include_str!("../idl/SVG2.idl")),
    ("margen/SVGFetchAttributes.idl", include_str!("../idl/SVGFetchAttributes.idl")),
    ("margen/SVGPathData.idl", include_str!("../idl/SVGPathData.idl")),
    ("margen/WebAnimations.idl", include_str!("../idl/WebAnimations.idl")),
];
pub const OVERLAY_DIR: &str = "margen/";

/// Takes out of `members` those that the file at `path`, if it is an overlay, declares again in `new`. (Partial dictionaries do the
/// same where they are merged.)
fn drop_replaced(members: &mut Vec<IMember>, new: &[IMember], path: &str) {
    if path.starts_with(OVERLAY_DIR) {
        members.retain(|old| !new.iter().any(|n| member_name(&n.member.kind) == member_name(&old.member.kind)));
    }
}

impl Model {
    /// Builds the model from parsed files. `files` may come in any order; they are sorted by path so the result is deterministic.
    pub fn build(mut files: Vec<SourceFile>, features: Features) -> Model {
        files.sort_by(|a, b| a.path.cmp(&b.path));
        let mut m = Model {
            files: Vec::new(),
            interfaces: BTreeMap::new(),
            mixins: BTreeMap::new(),
            dictionaries: BTreeMap::new(),
            enums: BTreeMap::new(),
            callbacks: BTreeMap::new(),
            typedefs: BTreeMap::new(),
            features,
            warnings: Vec::new(),
            aliases: BTreeMap::new(),
        };
        let mut includes: Vec<(String, String, String)> = Vec::new();
        let mut partial_dicts: Vec<(String, Vec<idl::DictMember>, String)> = Vec::new();
        // Main definitions first, so partials always find their interface.
        for f in &files {
            for d in &f.defs {
                match &d.kind {
                    DefKind::Interface { parent, members, partial: false, mixin: false } => {
                        let iface = m.interfaces.entry(d.name.clone()).or_insert_with(|| Interface {
                            name: d.name.clone(),
                            kind: InterfaceKind::Interface,
                            file: None,
                            parent: None,
                            ext: ExtAttrs::default(),
                            members: Vec::new(),
                            includes: Vec::new(),
                        });
                        if iface.file.is_some() {
                            m.warnings.push(format!("interface {} defined twice ({})", d.name, f.path));
                            continue;
                        }
                        iface.file = Some(f.path.clone());
                        iface.parent = parent.clone();
                        iface.ext = d.ext.clone();
                        let main: Vec<IMember> = members.iter().map(|mm| IMember { member: mm.clone(), file: f.path.clone(), mixin: None }).collect();
                        // Members of partials seen earlier stay after the main members.
                        let rest = std::mem::take(&mut iface.members);
                        iface.members = main;
                        iface.members.extend(rest);
                    }
                    DefKind::CallbackInterface { members } => {
                        m.interfaces.insert(
                            d.name.clone(),
                            Interface {
                                name: d.name.clone(),
                                kind: InterfaceKind::CallbackInterface,
                                file: Some(f.path.clone()),
                                parent: None,
                                ext: d.ext.clone(),
                                members: members.iter().map(|mm| IMember { member: mm.clone(), file: f.path.clone(), mixin: None }).collect(),
                                includes: Vec::new(),
                            },
                        );
                    }
                    DefKind::Namespace { members, partial } => {
                        let ns = m.interfaces.entry(d.name.clone()).or_insert_with(|| Interface {
                            name: d.name.clone(),
                            kind: InterfaceKind::Namespace,
                            file: None,
                            parent: None,
                            ext: ExtAttrs::default(),
                            members: Vec::new(),
                            includes: Vec::new(),
                        });
                        if !partial {
                            ns.file = Some(f.path.clone());
                            ns.ext = d.ext.clone();
                        }
                        for mm in members {
                            let mut mm = mm.clone();
                            if *partial {
                                mm.ext.inherit(&partial_member_ext(&d.ext));
                            }
                            ns.members.push(IMember { member: mm, file: f.path.clone(), mixin: None });
                        }
                    }
                    DefKind::Interface { members, partial: false, mixin: true, .. } => {
                        let mx = m.mixins.entry(d.name.clone()).or_insert_with(|| Mixin { name: d.name.clone(), file: f.path.clone(), members: Vec::new() });
                        mx.file = f.path.clone();
                        for mm in members {
                            let mut mm = mm.clone();
                            mm.ext.inherit(&partial_member_ext(&d.ext));
                            mx.members.push(IMember { member: mm, file: f.path.clone(), mixin: Some(d.name.clone()) });
                        }
                    }
                    DefKind::Dictionary { parent, members, partial: false } => {
                        m.dictionaries.insert(
                            d.name.clone(),
                            Dictionary {
                                name: d.name.clone(),
                                file: f.path.clone(),
                                parent: parent.clone(),
                                members: members.iter().map(|x| (x.clone(), f.path.clone())).collect(),
                                ext: d.ext.clone(),
                            },
                        );
                    }
                    DefKind::Dictionary { members, partial: true, .. } => {
                        partial_dicts.push((d.name.clone(), members.clone(), f.path.clone()));
                    }
                    DefKind::Enum { values } => {
                        m.enums.insert(d.name.clone(), Enumeration { name: d.name.clone(), file: f.path.clone(), values: values.clone(), ext: d.ext.clone() });
                    }
                    DefKind::Callback { ret, args } => {
                        m.callbacks.insert(
                            d.name.clone(),
                            CallbackFunction { name: d.name.clone(), file: f.path.clone(), ret: ret.clone(), args: args.clone(), ext: d.ext.clone() },
                        );
                    }
                    DefKind::Typedef { ty } => {
                        m.typedefs.insert(d.name.clone(), Typedef { name: d.name.clone(), file: f.path.clone(), ty: ty.clone() });
                    }
                    DefKind::Includes { mixin } => includes.push((d.name.clone(), mixin.clone(), f.path.clone())),
                    DefKind::Interface { .. } => {}
                }
            }
        }
        // Partial interfaces and partial mixins.
        for f in &files {
            for d in &f.defs {
                if let DefKind::Interface { members, partial: true, mixin, .. } = &d.kind {
                    let ext = partial_member_ext(&d.ext);
                    let ims: Vec<IMember> = members
                        .iter()
                        .map(|mm| {
                            let mut mm = mm.clone();
                            mm.ext.inherit(&ext);
                            IMember { member: mm, file: f.path.clone(), mixin: if *mixin { Some(d.name.clone()) } else { None } }
                        })
                        .collect();
                    if *mixin {
                        match m.mixins.get_mut(&d.name) {
                            Some(mx) => {
                                drop_replaced(&mut mx.members, &ims, &f.path);
                                mx.members.extend(ims);
                            }
                            None => m.warnings.push(format!("partial mixin {} has no mixin ({})", d.name, f.path)),
                        }
                    } else {
                        let iface = m.interfaces.entry(d.name.clone()).or_insert_with(|| Interface {
                            name: d.name.clone(),
                            kind: InterfaceKind::Interface,
                            file: None,
                            parent: None,
                            ext: ExtAttrs::default(),
                            members: Vec::new(),
                            includes: Vec::new(),
                        });
                        drop_replaced(&mut iface.members, &ims, &f.path);
                        iface.members.extend(ims);
                    }
                }
            }
        }
        for (name, members, file) in partial_dicts {
            match m.dictionaries.get_mut(&name) {
                Some(d) => {
                    if file.starts_with(OVERLAY_DIR) {
                        d.members.retain(|(old, _)| !members.iter().any(|new| new.name == old.name));
                    }
                    d.members.extend(members.into_iter().map(|x| (x, file.clone())));
                }
                None => m.warnings.push(format!("partial dictionary {name} has no dictionary ({file})")),
            }
        }
        // `A includes B;`: copy the mixin's members into the interface. The member keeps the mixin's file, so it belongs to the
        // mixin file's group.
        let mut seen = BTreeSet::new();
        for (target, mixin, file) in includes {
            if !seen.insert((target.clone(), mixin.clone())) {
                continue;
            }
            let Some(mx) = m.mixins.get(&mixin) else {
                m.warnings.push(format!("{target} includes unknown mixin {mixin} ({file})"));
                continue;
            };
            let members = mx.members.clone();
            match m.interfaces.get_mut(&target) {
                Some(iface) => {
                    iface.includes.push(mixin.clone());
                    iface.members.extend(members);
                }
                None => m.warnings.push(format!("{mixin} included into unknown interface {target} ({file})")),
            }
        }
        // `[InterfaceName=X]`: scripts know the interface as X (`WebAnimation` is `Animation`, `DOMCSSNamespace` is `CSS`), so
        // the C and Rust names use X too. The interface is keyed by X from here on; its IDL name stays an alias (other IDL
        // files name it that way) and remains the C++ class through `[ImplementedAs]`.
        let renames: Vec<(String, String)> =
            m.interfaces.values().filter_map(|i| i.ext.get_unquoted("InterfaceName").filter(|n| *n != i.name).map(|n| (i.name.clone(), n))).collect();
        for (old, new) in renames {
            if m.interfaces.contains_key(&new) {
                m.warnings.push(format!("[InterfaceName={new}] on {old}: {new} is already an interface; keeping the IDL name"));
                continue;
            }
            let mut iface = m.interfaces.remove(&old).unwrap();
            if !iface.ext.has("ImplementedAs") {
                iface.ext.0.push(("ImplementedAs".into(), Some(old.clone())));
            }
            iface.name = new.clone();
            m.interfaces.insert(new.clone(), iface);
            m.aliases.insert(old, new);
        }
        for iface in m.interfaces.values_mut() {
            if let Some(p) = iface.parent.as_ref().and_then(|p| m.aliases.get(p)) {
                iface.parent = Some(p.clone());
            }
        }
        m.files = files;
        m
    }

    /// The name an interface is keyed by: its `[InterfaceName]` if the IDL renames it, else `name` itself.
    pub fn canonical<'a>(&'a self, name: &'a str) -> &'a str {
        self.aliases.get(name).map(String::as_str).unwrap_or(name)
    }

    pub fn name_kind(&self, name: &str) -> Option<NameKind> {
        let name = self.canonical(name);
        if let Some(i) = self.interfaces.get(name) {
            return Some(match i.kind {
                InterfaceKind::Interface => NameKind::Interface,
                InterfaceKind::CallbackInterface => NameKind::CallbackInterface,
                InterfaceKind::Namespace => NameKind::Namespace,
            });
        }
        if self.dictionaries.contains_key(name) {
            Some(NameKind::Dictionary)
        } else if self.enums.contains_key(name) {
            Some(NameKind::Enum)
        } else if self.callbacks.contains_key(name) {
            Some(NameKind::Callback)
        } else if self.typedefs.contains_key(name) {
            Some(NameKind::Typedef)
        } else if self.mixins.contains_key(name) {
            Some(NameKind::Mixin)
        } else {
            None
        }
    }

    /// The file that defines a type name.
    pub fn file_of(&self, name: &str) -> Option<&str> {
        let name = self.canonical(name);
        if let Some(i) = self.interfaces.get(name) {
            return i.file.as_deref();
        }
        self.dictionaries
            .get(name)
            .map(|d| d.file.as_str())
            .or_else(|| self.enums.get(name).map(|e| e.file.as_str()))
            .or_else(|| self.callbacks.get(name).map(|c| c.file.as_str()))
            .or_else(|| self.typedefs.get(name).map(|t| t.file.as_str()))
            .or_else(|| self.mixins.get(name).map(|x| x.file.as_str()))
    }

    /// The group of the file that defines `name`, or `None` if it is outside the bound set (or unknown).
    pub fn group_of_name(&self, name: &str) -> Option<Group> {
        self.file_of(name).and_then(groups::group_of_file)
    }

    /// Ancestors of an interface, nearest first (not including itself).
    pub fn ancestors(&self, name: &str) -> Vec<String> {
        let mut out = Vec::new();
        let mut cur = self.interfaces.get(name).and_then(|i| i.parent.clone());
        while let Some(p) = cur {
            if out.contains(&p) {
                break;
            }
            cur = self.interfaces.get(&p).and_then(|i| i.parent.clone());
            out.push(p);
        }
        out
    }

    /// The root of an interface's inheritance tree (itself if it has no parent).
    pub fn root_of(&self, name: &str) -> String {
        self.ancestors(name).last().cloned().unwrap_or_else(|| name.to_string())
    }

    pub fn is_ancestor(&self, ancestor: &str, of: &str) -> bool {
        self.ancestors(of).iter().any(|a| a == ancestor)
    }

    /// All interfaces that inherit from `name`, directly or not.
    pub fn descendants(&self, name: &str) -> Vec<String> {
        self.interfaces.values().filter(|i| self.is_ancestor(name, &i.name)).map(|i| i.name.clone()).collect()
    }

    /// The C++ class implementing an interface (`[ImplementedAs]` or the IDL name), in namespace WebCore.
    pub fn cpp_class(&self, name: &str) -> String {
        let n = self.interfaces.get(name).and_then(|i| i.ext.get("ImplementedAs").map(str::to_string)).unwrap_or_else(|| name.to_string());
        format!("WebCore::{n}")
    }

    /// The C++ name of a dictionary or enumeration, by WebKit's rules (CodeGenerator.pm, ProcessDocument): a file's main
    /// definition is its interface, else its callback function, else its dictionary (the only one, or the one named like the
    /// file). The main definition is a top-level class; the file's other dictionaries and enumerations are nested in it, with
    /// the words they share with its name removed (`MutationObserverInit` in `MutationObserver` is `MutationObserver::Init`).
    /// `[ImplementedAs]` overrides all of this.
    pub fn cpp_nested_type(&self, name: &str, file: &str, ext: &ExtAttrs) -> String {
        if let Some(i) = ext.get("ImplementedAs") {
            return format!("WebCore::{i}");
        }
        let base = file.rsplit('/').next().unwrap_or(file).trim_end_matches(".idl");
        if base == name {
            return format!("WebCore::{name}");
        }
        let Some(src) = self.files.iter().find(|f| f.path == file) else { return format!("WebCore::{name}") };
        let interface = src.defs.iter().find_map(|d| match &d.kind {
            DefKind::Interface { partial: false, mixin: false, .. } | DefKind::CallbackInterface { .. } => {
                Some(d.ext.get("ImplementedAs").map(str::to_string).unwrap_or_else(|| d.name.clone()))
            }
            _ => None,
        });
        let callback = || src.defs.iter().find(|d| matches!(d.kind, DefKind::Callback { .. })).map(|d| d.name.clone());
        let dictionary = || {
            let dicts: Vec<&Definition> = src.defs.iter().filter(|d| matches!(d.kind, DefKind::Dictionary { partial: false, .. })).collect();
            match dicts.as_slice() {
                [only] => Some(only.name.clone()),
                _ => dicts.iter().find(|d| d.name == base).map(|d| d.name.clone()),
            }
        };
        match interface.or_else(callback).or_else(dictionary) {
            Some(owner) if owner != name => format!("WebCore::{}", naming::nested_class_name(&owner, name)),
            _ => format!("WebCore::{name}"),
        }
    }

    pub fn cpp_dictionary(&self, name: &str) -> String {
        let d = &self.dictionaries[name];
        self.cpp_nested_type(name, &d.file, &d.ext)
    }

    pub fn cpp_enum(&self, name: &str) -> String {
        let e = &self.enums[name];
        self.cpp_nested_type(name, &e.file, &e.ext)
    }

    /// All members of a dictionary, inherited ones first.
    pub fn dictionary_members(&self, name: &str) -> Vec<(idl::DictMember, String)> {
        let mut chain = Vec::new();
        let mut cur = Some(name.to_string());
        while let Some(n) = cur {
            if chain.contains(&n) {
                break;
            }
            let Some(d) = self.dictionaries.get(&n) else { break };
            chain.push(n);
            cur = d.parent.clone();
        }
        chain.reverse();
        chain.iter().flat_map(|n| self.dictionaries[n].members.clone()).collect()
    }

    /// Is the `[Conditional=...]` value satisfied by the engine build? `A&B` needs both, `A|B` either. Unknown features count as
    /// disabled. Returns the first unsatisfied feature name.
    pub fn conditional_unmet(&self, cond: &str) -> Option<String> {
        if cond.contains('|') {
            let parts: Vec<&str> = cond.split('|').map(str::trim).collect();
            if parts.iter().any(|p| self.features.enable(p) == Some(true)) {
                None
            } else {
                Some(cond.to_string())
            }
        } else {
            cond.split('&').map(str::trim).find(|p| self.features.enable(p) != Some(true)).map(str::to_string)
        }
    }
}

/// Extended attributes of a partial interface or mixin that apply to each of its members.
fn partial_member_ext(ext: &ExtAttrs) -> ExtAttrs {
    let mut out = ExtAttrs::default();
    for key in [
        "Conditional",
        "EnabledBySetting",
        "ImplementedBy",
        "CallWith",
        "SecureContext",
        "EnabledByDeprecatedGlobalSetting",
        "CustomEnabledBy",
        "EnabledByQuirk",
    ] {
        if let Some(v) = ext.get(key) {
            out.0.push((key.to_string(), if v.is_empty() { None } else { Some(v.to_string()) }));
        }
    }
    out
}

/// A loaded IDL tree: reads every `.idl` below `root` (sorted by path).
pub fn load_tree(root: &std::path::Path, features: &Features) -> Result<Vec<SourceFile>, Box<dyn std::error::Error>> {
    load_trees(std::slice::from_ref(&root.to_path_buf()), features)
}

/// Reads every `.idl` below each of `roots` and returns them as one tree, sorted by path relative to its root.
///
/// The IDL files of the engine live in more than one place: `webkit/Source/WebCore` holds the ones no crate has claimed
/// yet, and each crate that owns IDL files keeps them under its own `native/Source/WebCore`, with the same relative
/// paths WebKit uses (`dom/Node.idl`). All roots are one tree to the generator. A file found under two roots is an
/// error: the repository allows one owner per file, and silently choosing one would hide a stale copy.
pub fn load_trees(roots: &[std::path::PathBuf], features: &Features) -> Result<Vec<SourceFile>, Box<dyn std::error::Error>> {
    let mut found: Vec<(String, std::path::PathBuf)> = Vec::new();
    for root in roots {
        let mut paths = Vec::new();
        collect(root, &mut paths)?;
        for p in paths {
            let rel = p.strip_prefix(root)?.components().map(|c| c.as_os_str().to_string_lossy().into_owned()).collect::<Vec<_>>().join("/");
            // Test inputs of WebKit's CSS property generator, not part of the engine's API.
            if rel.starts_with("css/scripts/test/") {
                continue;
            }
            found.push((rel, p));
        }
    }
    found.sort();
    if let Some(pair) = found.windows(2).find(|w| w[0].0 == w[1].0) {
        return Err(format!("{} is in two places: {} and {}", pair[0].0, pair[0].1.display(), pair[1].1.display()).into());
    }
    let mut out = Vec::new();
    for (rel, p) in found {
        let text = std::fs::read_to_string(&p)?;
        let defs = idl::parse(&text, &rel, features)?;
        out.push(SourceFile { path: rel, defs });
    }
    for (path, text) in OVERLAYS {
        out.push(SourceFile { path: path.to_string(), defs: idl::parse(text, path, features)? });
    }
    Ok(out)
}

fn collect(dir: &std::path::Path, out: &mut Vec<std::path::PathBuf>) -> std::io::Result<()> {
    for e in std::fs::read_dir(dir)? {
        let p = e?.path();
        if p.is_dir() {
            collect(&p, out)?;
        } else if p.extension().is_some_and(|x| x == "idl") {
            out.push(p);
        }
    }
    Ok(())
}

/// The names of all interfaces in the bound set (main definition in a bound group), sorted.
pub fn bound_interfaces(m: &Model) -> Vec<String> {
    m.interfaces.values().filter(|i| i.file.as_deref().and_then(groups::group_of_file).is_some()).map(|i| i.name.clone()).collect()
}

pub fn value_is_null(v: &Option<Value>) -> bool {
    matches!(v, Some(Value::Null))
}

pub fn member_name(k: &MemberKind) -> &str {
    match k {
        MemberKind::Const { name, .. } | MemberKind::Attribute { name, .. } | MemberKind::Operation { name, .. } => name,
        MemberKind::Constructor { .. } => "constructor",
        MemberKind::Stringifier => "stringifier",
        MemberKind::Declaration { keyword, .. } => keyword,
    }
}

/// Every type name a type mentions (`sequence<Node>` mentions `Node`).
fn type_names(t: &Type, out: &mut BTreeSet<String>) {
    if !t.union && !t.name.is_empty() {
        out.insert(t.name.clone());
    }
    for a in &t.args {
        type_names(a, out);
    }
}

fn member_type_names(k: &MemberKind, out: &mut BTreeSet<String>) {
    match k {
        MemberKind::Const { ty, .. } | MemberKind::Attribute { ty, .. } => type_names(ty, out),
        MemberKind::Operation { ret, args, .. } => {
            type_names(ret, out);
            for a in args {
                type_names(&a.ty, out);
            }
        }
        MemberKind::Constructor { args } => {
            for a in args {
                type_names(&a.ty, out);
            }
        }
        MemberKind::Declaration { types, .. } => {
            for t in types {
                type_names(t, out);
            }
        }
        MemberKind::Stringifier => {}
    }
}

impl Model {
    /// The IDL files the generated output depends on: the files of the bound set, the files that add members to its
    /// interfaces and dictionaries (partial definitions, mixins and `includes` statements), and the files that define every
    /// type they mention (following typedefs). Generating from only these files gives the same output as generating from the
    /// whole tree; the crate's tests use such a copy (see the README).
    pub fn input_files(&self) -> BTreeSet<String> {
        let bound: BTreeSet<&str> = groups::GROUPS.iter().flat_map(|g| g.files.iter().copied()).collect();
        let bound_names: BTreeSet<String> =
            self.files.iter().filter(|f| bound.contains(f.path.as_str())).flat_map(|f| f.defs.iter().map(|d| self.canonical(&d.name).to_string())).collect();
        let mut files: BTreeSet<String> = bound.iter().map(|s| s.to_string()).collect();
        // Files that extend a bound definition.
        for f in &self.files {
            for d in &f.defs {
                let extends = match &d.kind {
                    DefKind::Interface { partial: true, .. } | DefKind::Namespace { partial: true, .. } | DefKind::Dictionary { partial: true, .. } => true,
                    DefKind::Includes { .. } => true,
                    _ => false,
                };
                if extends && bound_names.contains(self.canonical(&d.name)) {
                    files.insert(f.path.clone());
                    if let DefKind::Includes { mixin } = &d.kind {
                        if let Some(mx) = self.mixins.get(mixin) {
                            files.extend(mx.members.iter().map(|m| m.file.clone()));
                            files.insert(mx.file.clone());
                        }
                    }
                }
            }
        }
        // Files defining the names those files mention, following typedefs, dictionaries, callbacks and parents.
        let mut names = BTreeSet::new();
        for f in self.files.iter().filter(|f| files.contains(&f.path)) {
            for d in &f.defs {
                def_type_names(d, &mut names);
            }
        }
        let mut done = BTreeSet::new();
        let mut work: Vec<String> = names.into_iter().collect();
        while let Some(n) = work.pop() {
            if !done.insert(n.clone()) {
                continue;
            }
            let Some(file) = self.file_of(&n) else { continue };
            files.insert(file.to_string());
            let mut more = BTreeSet::new();
            if let Some(t) = self.typedefs.get(&n) {
                type_names(&t.ty, &mut more);
            }
            if let Some(i) = self.interfaces.get(self.canonical(&n)) {
                more.extend(i.parent.clone());
            }
            if let Some(d) = self.dictionaries.get(&n) {
                more.extend(d.parent.clone());
                for (dm, file) in &d.members {
                    type_names(&dm.ty, &mut more);
                    files.insert(file.clone());
                }
            }
            if let Some(c) = self.callbacks.get(&n) {
                type_names(&c.ret, &mut more);
                for a in &c.args {
                    type_names(&a.ty, &mut more);
                }
            }
            work.extend(more);
        }
        // The overlays are part of the generator, not files that it reads.
        files.retain(|f| !f.starts_with(OVERLAY_DIR) && self.files.iter().any(|s| s.path == *f));
        files
    }
}

fn def_type_names(d: &Definition, out: &mut BTreeSet<String>) {
    out.insert(d.name.clone());
    match &d.kind {
        DefKind::Interface { parent, members, .. } => {
            out.extend(parent.clone());
            for m in members {
                member_type_names(&m.kind, out);
            }
        }
        DefKind::CallbackInterface { members } | DefKind::Namespace { members, .. } => {
            for m in members {
                member_type_names(&m.kind, out);
            }
        }
        DefKind::Dictionary { parent, members, .. } => {
            out.extend(parent.clone());
            for m in members {
                type_names(&m.ty, out);
            }
        }
        DefKind::Callback { ret, args } => {
            type_names(ret, out);
            for a in args {
                type_names(&a.ty, out);
            }
        }
        DefKind::Typedef { ty } => type_names(ty, out),
        DefKind::Includes { mixin } => {
            out.insert(mixin.clone());
        }
        DefKind::Enum { .. } => {}
    }
}
