//! Documentation for editors: files the bindings consume so that hovering a name in an editor shows what it does.
//!
//! Written to `crates/internal/margen-docgen/generated/editor/` and committed, like margen-bindgen's headers, so the
//! bindings can use them without running this generator; `margen-docgen editor --check` fails when they are stale.
//!
//! ```text
//! docs.json                      every description keyed by C function and by interface, with ready-made rustdoc text
//! c/margen/<group>.doxygen.h     every generated C prototype again, with a Doxygen comment (include after the header)
//! c/margen/window.h, ...         the designed Margen-only C API (Window, engines, output), declared with Doxygen
//! cpp/margen/margen.hpp          the C++ layer's declarations with Doxygen, one header for all packages
//! cpp/margen/<x>.hpp             the per-group and per-package headers the documentation names; each includes margen.hpp
//! python/margen/*.pyi            stubs with docstrings, one per package
//! typescript/margen.d.ts         declarations with JSDoc, one `declare module` per package
//! ```
//!
//! The C files compile against the generated headers, and the C++ header compiles on its own; the docs workflow checks
//! both, and parses the stubs and declarations, so the files stay valid as the API changes.

use crate::api::{Api, Availability, IfaceKind, Interface, Member, MemberKind};
use crate::example::Example;
use crate::lang::{self, Lang};
use crate::pages;
use crate::reference::{Description, Engine};
use crate::site::json_string;
use crate::Docs;
use margen_bindgen::abi;
use margen_bindgen::emit_c;
use margen_bindgen::groups;
use margen_bindgen::idl::{DefKind, Value};
use margen_bindgen::naming;
use margen_bindgen::plan::FnKind;
use margen_bindgen::types::{self, Ty};
use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write;

/// Where the site is published.
pub const SITE: &str = "https://daftscientist.github.io/margen";

/// One generated file: path relative to the output directory, and its text.
pub type File = (String, String);

// ---------------------------------------------------------------------------------------------------------------------
// The text of one doc comment, before it is put into a language's comment syntax

#[derive(Clone, Debug, Default)]
pub struct Doc {
    /// The first sentence.
    pub summary: String,
    /// The whole description (starting with the summary), Markdown with absolute links.
    pub text: String,
    pub returns: Option<String>,
    pub errors: Option<String>,
    pub engine: Option<String>,
    pub notes: Vec<String>,
    pub example: Option<String>,
    pub spec: String,
    pub mdn: Option<String>,
    /// The reference page of the member in the language.
    pub page: String,
    /// "Designed, not implemented yet", for the Margen-only API.
    pub status: Option<String>,
}

/// The page of the site about an interface or a member in a language. These files also describe what a language does not
/// have yet, which has no page: the status page says so.
fn page_of(docs: &Docs, lang: Lang, interface: &str, member: Option<&str>) -> String {
    if docs.surface.members(lang, interface).is_none() {
        return format!("{SITE}/status.html");
    }
    let place = member.filter(|m| docs.surface.has(lang, interface, m)).map(|m| format!("#{m}")).unwrap_or_default();
    format!("{SITE}/{}/reference/{interface}.html{place}", lang.slug())
}

/// Links between descriptions (`Node.md#appendChild`) made absolute for a language.
pub fn absolute_links(docs: &Docs, text: &str, lang: Lang) -> String {
    let mut out = String::new();
    let mut rest = text;
    while let Some(i) = rest.find("](") {
        out.push_str(&rest[..i + 2]);
        rest = &rest[i + 2..];
        let end = rest.find(')').unwrap_or(rest.len());
        let url = &rest[..end];
        if url.contains("://") || url.starts_with('#') {
            out.push_str(url);
        } else {
            let (path, member) = url.split_once('#').map_or((url, None), |(p, m)| (p, Some(m)));
            out.push_str(&page_of(docs, lang, path.trim_end_matches(".md"), member));
        }
        rest = &rest[end..];
    }
    out.push_str(rest);
    out
}

fn engine_line(e: Engine) -> Option<String> {
    match e {
        Engine::None => None,
        Engine::Style => Some("Needs the Style engine in the window.".into()),
        Engine::Layout => Some("Needs the Layout engine (and Style) in the window.".into()),
        Engine::Animations => Some("Needs the Animations engine (and Style) in the window.".into()),
        Engine::LayoutLater => Some("Not finished: it answers without the layout, also in a window with the Layout engine.".into()),
    }
}

/// The doc comment of a member in a language.
pub fn member_doc(docs: &Docs, lang: Lang, iface: &Interface, m: &Member) -> Doc {
    let page = docs.reference.pages.get(&iface.name);
    let d = page.and_then(|p| p.member(&m.name));
    let mut doc = Doc {
        spec: pages::member_spec(iface, m, d),
        mdn: pages::member_mdn(iface, m, d),
        page: page_of(docs, lang, &iface.name, Some(&m.name)),
        engine: engine_line(pages::member_engine(iface, m, page, d)),
        status: matches!(m.availability, Availability::Designed).then(|| "Designed, not implemented yet.".to_string()),
        ..Doc::default()
    };
    if let Some(d) = d {
        fill(&mut doc, docs, lang, &iface.name, d);
    } else {
        doc.summary = format!("The `{}` {} of `{}`, as the specification defines it.", m.name, kind_word(m), iface.name);
        doc.text = doc.summary.clone();
    }
    doc
}

fn kind_word(m: &Member) -> &'static str {
    match m.kind {
        MemberKind::Constructor => "constructor",
        MemberKind::Attribute { .. } => "property",
        MemberKind::Operation { .. } => "method",
        MemberKind::Constant => "constant",
    }
}

fn fill(doc: &mut Doc, docs: &Docs, lang: Lang, iface: &str, d: &Description) {
    doc.summary = absolute_links(docs, &d.summary(), lang);
    doc.text = absolute_links(docs, &d.text, lang);
    doc.returns = d.returns.as_ref().map(|r| absolute_links(docs, r, lang));
    doc.errors = d.errors.as_ref().map(|e| absolute_links(docs, &pages::errors_text(lang, e), lang));
    doc.notes = d.notes.iter().map(|n| absolute_links(docs, n, lang)).collect();
    doc.example = pages::example_in(&docs.api, lang, iface, d).map(|(e, _)| e);
}

/// The doc comment of an interface in a language.
pub fn interface_doc(docs: &Docs, lang: Lang, iface: &Interface) -> Doc {
    let page = docs.reference.pages.get(&iface.name);
    let mut doc = Doc {
        spec: pages::interface_spec(iface, page).0,
        mdn: pages::interface_mdn(iface, page),
        page: page_of(docs, lang, &iface.name, None),
        engine: page.and_then(|p| engine_line(p.engine)),
        status: iface.margen_only.then(|| "Designed, not implemented yet.".to_string()),
        ..Doc::default()
    };
    match page {
        Some(p) if !p.intro.text.is_empty() => fill(&mut doc, docs, lang, &iface.name, &p.intro),
        _ => {
            doc.summary = format!("The `{}` interface, as the specification defines it.", iface.name);
            doc.text = doc.summary.clone();
        }
    }
    doc
}

/// Lines of plain comment text: the description, then the facts and links.
fn doc_lines(doc: &Doc, tags: &Tags) -> Vec<String> {
    let mut out: Vec<String> = Vec::new();
    for l in doc.text.lines() {
        out.push(l.trim_end().to_string());
    }
    if let Some(s) = &doc.status {
        out.push(String::new());
        out.push(s.clone());
    }
    if let Some(e) = &doc.engine {
        out.push(String::new());
        out.push(e.clone());
    }
    for n in &doc.notes {
        out.push(String::new());
        out.push(format!("{}{n}", tags.note));
    }
    if let Some(r) = &doc.returns {
        out.push(String::new());
        out.push(format!("{}{r}", tags.returns));
    }
    if let Some(e) = &doc.errors {
        out.push(String::new());
        out.push(format!("{}{e}", tags.errors));
    }
    if let Some(e) = &doc.example {
        out.push(String::new());
        out.push(tags.example.to_string());
        out.push(format!("```{}", tags.fence));
        out.extend(e.lines().map(|l| l.to_string()));
        out.push("```".into());
    }
    out.push(String::new());
    out.push(format!("{}{}", tags.see, doc.page));
    out.push(format!("{}{}", tags.see, doc.spec));
    if let Some(m) = &doc.mdn {
        out.push(format!("{}{m}", tags.see));
    }
    out
}

struct Tags {
    note: &'static str,
    returns: &'static str,
    errors: &'static str,
    example: &'static str,
    see: &'static str,
    fence: &'static str,
}

const DOXYGEN_C: Tags = Tags { note: "@note ", returns: "@return ", errors: "@par Errors\n", example: "@par Example", see: "@see ", fence: "c" };
const DOXYGEN_CPP: Tags = Tags { note: "@note ", returns: "@return ", errors: "@throws margen::DomException ", example: "@par Example", see: "@see ", fence: "cpp" };
const JSDOC: Tags = Tags { note: "Note: ", returns: "@returns ", errors: "@throws ", example: "@example", see: "@see ", fence: "ts" };
const PYDOC: Tags = Tags { note: "Note: ", returns: "Returns: ", errors: "Raises: ", example: "Example:", see: "See: ", fence: "python" };
const RUSTDOC: Tags = Tags { note: "Note: ", returns: "Returns: ", errors: "# Errors\n\n", example: "# Example", see: "See: ", fence: "ignore" };

/// A `/** ... */` block comment (Doxygen and JSDoc) at an indentation.
fn block_comment(doc: &Doc, tags: &Tags, indent: &str) -> String {
    let mut o = format!("{indent}/**\n");
    for l in doc_lines(doc, tags) {
        for l in l.split('\n') {
            // A `/* ... */` comment inside an example becomes `// ...`, which can sit inside a block comment.
            let l = match (l.find("/*"), l.rfind("*/")) {
                (Some(a), Some(b)) if a < b => format!("{}// {}", &l[..a], l[a + 2..b].trim()),
                _ => l.to_string(),
            };
            let l = l.replace("/*", "/ *").replace("*/", "*\\/");
            if l.is_empty() {
                let _ = writeln!(o, "{indent} *");
            } else {
                let _ = writeln!(o, "{indent} * {l}");
            }
        }
    }
    let _ = writeln!(o, "{indent} */");
    o
}

fn python_docstring(doc: &Doc, indent: &str) -> String {
    let lines: Vec<String> = doc_lines(doc, &PYDOC).into_iter().map(|l| l.replace('\\', "\\\\").replace("\"\"\"", "\\\"\\\"\\\"")).collect();
    let mut o = format!("{indent}\"\"\"");
    for (i, l) in lines.iter().enumerate() {
        if i == 0 {
            o.push_str(l);
            o.push('\n');
        } else if l.is_empty() {
            o.push('\n');
        } else {
            let _ = writeln!(o, "{indent}{l}");
        }
    }
    let _ = writeln!(o, "{indent}\"\"\"");
    o
}

/// The rustdoc text of a member (without `///`): Rust's conventions, with `# Errors` and `# Example` sections.
pub fn rustdoc(doc: &Doc) -> String {
    doc_lines(doc, &RUSTDOC).join("\n")
}

// ---------------------------------------------------------------------------------------------------------------------
// Which package defines each type

/// Named types a signature mentions: (kind, name), kind one of `interface`, `dictionary`, `enum`, `callback`.
fn named_types(t: &Ty, out: &mut BTreeSet<(&'static str, String)>) {
    match t {
        Ty::Interface(n) | Ty::CallbackInterface(n) => {
            out.insert(("interface", n.clone()));
        }
        Ty::Dictionary(n) => {
            out.insert(("dictionary", n.clone()));
        }
        Ty::Enum(n) => {
            out.insert(("enum", n.clone()));
        }
        Ty::Callback(n) => {
            out.insert(("callback", n.clone()));
        }
        Ty::Nullable(x) | Ty::Sequence(x) => named_types(x, out),
        Ty::Union(u) => u.members.iter().for_each(|m| named_types(m, out)),
        _ => {}
    }
}

/// The members a declaration file lists: generated and designed ones.
fn listed(i: &Interface) -> impl Iterator<Item = &Member> {
    i.members.iter().filter(|m| !matches!(m.availability, Availability::Skipped { .. }))
}

/// The named types used by everything listed, closed over dictionary members and callback arguments.
fn used_types(api: &Api) -> BTreeSet<(&'static str, String)> {
    let mut set = BTreeSet::new();
    for i in api.interfaces.values() {
        for m in listed(i) {
            for f in &m.functions {
                named_types(&f.ret, &mut set);
                f.params.iter().for_each(|p| named_types(&p.ty, &mut set));
            }
        }
    }
    loop {
        let mut more = BTreeSet::new();
        for (k, n) in &set {
            match *k {
                "dictionary" => {
                    if let Some(p) = dict_parent(api, n) {
                        more.insert(("dictionary", p));
                    }
                    api.dictionary_fields(n).iter().for_each(|(_, t, _, _)| named_types(t, &mut more));
                }
                "callback" => {
                    if let Some((args, ret)) = api.callback_signature(n) {
                        args.iter().for_each(|(_, t)| named_types(t, &mut more));
                        named_types(&ret, &mut more);
                    }
                }
                _ => {}
            }
        }
        let before = set.len();
        set.extend(more);
        if set.len() == before {
            break;
        }
    }
    set
}

fn dict_parent(api: &Api, name: &str) -> Option<String> {
    if let Some(d) = api.margen_defs.iter().find(|d| d.name == name) {
        return match &d.kind {
            DefKind::Dictionary { parent, .. } => parent.clone(),
            _ => None,
        };
    }
    api.model().dictionaries.get(name).and_then(|d| d.parent.clone())
}

/// The dictionary's own members (without inherited ones).
fn own_fields(api: &Api, name: &str) -> Vec<(String, Ty, Option<Value>, bool)> {
    let all = api.dictionary_fields(name);
    let inherited = dict_parent(api, name).map(|p| api.dictionary_fields(&p).len()).unwrap_or(0);
    all.into_iter().skip(inherited).collect()
}

/// The package that defines each named type.
pub struct Owners {
    map: BTreeMap<String, String>,
}

impl Owners {
    pub fn new(api: &Api) -> Owners {
        let mut map = BTreeMap::new();
        for i in api.interfaces.values() {
            map.insert(i.name.clone(), i.package.clone());
        }
        // A Margen-only type belongs to the package of the first interface that uses it, else to `margen`.
        for i in api.interfaces.values().filter(|i| i.margen_only) {
            let mut set = BTreeSet::new();
            for m in listed(i) {
                for f in &m.functions {
                    named_types(&f.ret, &mut set);
                    f.params.iter().for_each(|p| named_types(&p.ty, &mut set));
                }
            }
            for (_, n) in set {
                if api.margen_defs.iter().any(|d| d.name == n) {
                    map.entry(n).or_insert_with(|| i.package.clone());
                }
            }
        }
        for d in &api.margen_defs {
            map.entry(d.name.clone()).or_insert_with(|| "margen".into());
        }
        Owners { map }
    }

    pub fn of(&self, api: &Api, kind: &str, name: &str) -> String {
        if let Some(p) = self.map.get(name) {
            return p.clone();
        }
        let ty = match kind {
            "dictionary" => Ty::Dictionary(name.into()),
            "enum" => Ty::Enum(name.into()),
            "callback" => Ty::Callback(name.into()),
            _ => Ty::Interface(name.into()),
        };
        crate::api::package_of_group(types::group_of(api.model(), &ty))
    }
}

/// The packages in a stable order: `margen` first.
fn packages(api: &Api) -> Vec<String> {
    let mut ps: BTreeSet<String> = api.interfaces.values().map(|i| i.package.clone()).collect();
    ps.remove("margen");
    let mut out = vec!["margen".to_string()];
    out.extend(ps);
    out
}

/// Interfaces of a package, bases before the interfaces that inherit from them.
fn package_interfaces<'a>(api: &'a Api, package: &str) -> Vec<&'a Interface> {
    let mut list: Vec<&Interface> = api.interfaces.values().filter(|i| i.package == package).collect();
    list.sort_by_key(|i| (api.ancestors(&i.name).len(), i.name.clone()));
    list
}

fn short(package: &str) -> &str {
    package.strip_prefix("margen-").unwrap_or("")
}

// ---------------------------------------------------------------------------------------------------------------------
// docs.json

/// One entry of `docs.json`. Fields without a value are left out.
fn json_doc(doc: &Doc, extra: &[(&str, String)]) -> String {
    let mut fields: Vec<String> = extra.iter().map(|(k, v)| format!("{}: {v}", json_string(k))).collect();
    fields.push(format!("\"summary\": {}", json_string(&doc.summary)));
    if doc.text != doc.summary {
        fields.push(format!("\"text\": {}", json_string(&doc.text)));
    }
    for (k, v) in [("returns", &doc.returns), ("errors", &doc.errors), ("engine", &doc.engine), ("status", &doc.status)] {
        if let Some(v) = v {
            fields.push(format!("{}: {}", json_string(k), json_string(v)));
        }
    }
    if !doc.notes.is_empty() {
        fields.push(format!("\"notes\": [{}]", doc.notes.iter().map(|n| json_string(n)).collect::<Vec<_>>().join(", ")));
    }
    fields.push(format!("\"spec\": {}", json_string(&doc.spec)));
    if let Some(m) = &doc.mdn {
        fields.push(format!("\"mdn\": {}", json_string(m)));
    }
    fields.push(format!("\"page\": {}", json_string(&doc.page)));
    format!("{{{}}}", fields.join(", "))
}

/// `docs.json`: every interface and every function (generated or designed), with its description in the C wording and
/// a rustdoc text in the Rust wording, keyed by web name and C name.
pub fn docs_json(docs: &Docs) -> String {
    let api = &docs.api;
    let mut o = String::from("{\n\"about\": \"Margen API descriptions for editors. Generated by margen-docgen from docs/reference; do not edit.\",\n");
    let _ = writeln!(o, "\"site\": {},\n\"interfaces\": {{", json_string(SITE));
    let ifaces: Vec<String> = api
        .interfaces
        .values()
        .map(|i| {
            let doc = interface_doc(docs, Lang::C, i);
            let rdoc = interface_doc(docs, Lang::Rust, i);
            format!(
                "{}: {}",
                json_string(&i.name),
                json_doc(&doc, &[("package", json_string(&i.package)), ("available", json_string(if i.margen_only { "designed" } else { "generated" })), ("rustdoc", json_string(&rustdoc(&rdoc)))])
            )
        })
        .collect();
    let _ = writeln!(o, "{}\n}},\n\"functions\": {{", ifaces.join(",\n"));
    let mut fns: Vec<String> = Vec::new();
    for i in api.interfaces.values() {
        for m in listed(i) {
            let doc = member_doc(docs, Lang::C, i, m);
            let rdoc = member_doc(docs, Lang::Rust, i, m);
            for f in &m.functions {
                fns.push(format!(
                    "{}: {}",
                    json_string(&f.c_name),
                    json_doc(
                        &doc,
                        &[
                            ("interface", json_string(&i.name)),
                            ("member", json_string(&m.name)),
                            ("kind", json_string(match f.kind {
                                FnKind::Constructor => "constructor",
                                FnKind::Getter => "getter",
                                FnKind::Setter => "setter",
                                FnKind::Operation => "operation",
                            })),
                            ("available", json_string(if i.margen_only { "designed" } else { "generated" })),
                            ("rustdoc", json_string(&rustdoc(&rdoc))),
                        ]
                    )
                ));
            }
        }
    }
    let _ = writeln!(o, "{}\n}}\n}}", fns.join(",\n"));
    o
}

// ---------------------------------------------------------------------------------------------------------------------
// C: Doxygen redeclarations of the generated headers, and the designed Margen-only headers

const C_LICENSE: &str = " * Generated by margen-docgen from docs/reference and the WebIDL. Do not edit; regenerate instead.\n * SPDX-License-Identifier: LGPL-2.1-or-later";

/// `c/margen/<group>.doxygen.h`: each prototype of a group again, after its Doxygen comment.
pub fn c_doxygen(docs: &Docs, g: groups::Group) -> String {
    let info = groups::info(g);
    let guard = format!("MARGEN_{}_DOXYGEN_H", info.name.to_uppercase());
    let mut o = format!(
        "/*\n * Documentation of margen/{0}.h ({1}) for Doxygen and editors: every function of the header declared again,\n * after its description. Include it after margen/{0}.h, or point Doxygen at it.\n *\n{C_LICENSE}\n */\n\n#ifndef {guard}\n#define {guard}\n\n#include <margen/{0}.h>\n\n#ifdef __cplusplus\nextern \"C\" {{\n#endif\n\n",
        info.name, info.title
    );
    // A function is in the header of its own group, which is not always its interface's (a DOM interface's method that
    // returns an HTML type is in margen/html.h).
    for i in docs.api.interfaces.values().filter(|i| !i.margen_only && i.members.iter().any(|m| m.functions.iter().any(|f| f.group == g))) {
        if i.group == Some(g) {
            let mut idoc = interface_doc(docs, Lang::C, i);
            idoc.text = format!("@struct {}\n{}", abi::handle(&i.name), idoc.text);
            o.push_str(&block_comment(&idoc, &DOXYGEN_C, ""));
            o.push('\n');
        }
        for m in listed(i) {
            if m.kind == MemberKind::Constant {
                continue;
            }
            let doc = member_doc(docs, Lang::C, i, m);
            for f in m.functions.iter().filter(|f| f.group == g) {
                let mut d = doc.clone();
                d.notes.extend(pages::c_ownership(f).into_iter().map(|l| l.replace("`", "")));
                o.push_str(&block_comment(&d, &DOXYGEN_C, ""));
                let _ = writeln!(o, "{};\n", emit_c::prototype_with(f, false));
            }
        }
    }
    let _ = writeln!(o, "#ifdef __cplusplus\n}} /* extern \"C\" */\n#endif\n\n#endif /* {guard} */");
    o
}

fn c_field_type(t: &Ty, required: bool, has_default: bool) -> Vec<(String, String)> {
    // (type, name prefix) pairs: a plain member with no default gets a has_ flag first, as margen-bindgen does.
    let mut out = Vec::new();
    if !required && !has_default && t.is_plain() {
        out.push(("bool".to_string(), "has_".to_string()));
    }
    let ty = match t {
        Ty::Dictionary(d) => format!("const {}*", abi::dict(d)),
        x => abi::c_in(x, false),
    };
    out.push((ty, String::new()));
    out
}

fn c_value(t: &Ty, v: &Value) -> String {
    match (t.inner(), v) {
        (Ty::Enum(e), Value::Str(s)) => format!("MARGEN_{}_{}", naming::upper_snake(e), naming::enum_value_c(s)),
        (_, v) => v.to_string(),
    }
}

/// The designed C header of a package (`margen/window.h` for `margen`, `margen/boxlayout.h`, ...).
pub fn c_designed(docs: &Docs, owners: &Owners, package: &str) -> Option<String> {
    let api = &docs.api;
    let ifaces: Vec<&Interface> = package_interfaces(api, package).into_iter().filter(|i| i.margen_only).collect();
    if ifaces.is_empty() {
        return None;
    }
    let name = if short(package).is_empty() { "window" } else { short(package) };
    let guard = format!("MARGEN_{}_H", name.to_uppercase());
    let mut o = format!(
        "/*\n * The designed C API of the `{package}` package: {}.\n *\n * DESIGNED, NOT IMPLEMENTED YET. These declarations follow the public API decided in docs/BINDINGS.md and the\n * ABI rules every generated header follows (docs/BINDINGS.md, sections 2 to 16), so examples can be checked against\n * them today. No library exports these functions yet.\n *\n{C_LICENSE}\n */\n\n#ifndef {guard}\n#define {guard}\n\n",
        ifaces.iter().map(|i| i.name.as_str()).collect::<Vec<_>>().join(", ")
    );
    // The web headers the declarations use, and the designed headers of the packages they build on.
    let mut used = BTreeSet::new();
    for i in &ifaces {
        if let Some(p) = &i.parent {
            used.insert(("interface", p.clone()));
        }
        for m in listed(i) {
            for f in &m.functions {
                named_types(&f.ret, &mut used);
                f.params.iter().for_each(|p| named_types(&p.ty, &mut used));
            }
        }
    }
    // Everything reachable through dictionary fields and callback signatures, to any depth (a callback's request
    // dictionary has an enumeration and a sequence of header dictionaries).
    let mut closure = used.clone();
    loop {
        let mut next = closure.clone();
        for (k, n) in &closure {
            if *k == "dictionary" {
                api.dictionary_fields(n).iter().for_each(|(_, t, _, _)| named_types(t, &mut next));
            }
            if *k == "callback" {
                if let Some((args, ret)) = api.callback_signature(n) {
                    args.iter().for_each(|(_, t)| named_types(t, &mut next));
                    named_types(&ret, &mut next);
                }
            }
        }
        if next.len() == closure.len() {
            break;
        }
        closure = next;
    }
    let mut includes = BTreeSet::new();
    for (k, n) in &closure {
        let margen_def = api.margen_defs.iter().any(|d| &d.name == n) || api.interfaces.get(n).is_some_and(|i| i.margen_only);
        if margen_def {
            let p = owners.of(api, k, n);
            if p != package {
                includes.insert(format!("margen/{}.h", if short(&p).is_empty() { "window" } else { short(&p) }));
            }
        } else {
            let ty = match *k {
                "dictionary" => Ty::Dictionary(n.clone()),
                "enum" => Ty::Enum(n.clone()),
                "callback" => Ty::Callback(n.clone()),
                _ => Ty::Interface(n.clone()),
            };
            includes.insert(format!("margen/{}.h", groups::info(types::group_of(api.model(), &ty)).name));
        }
    }
    includes.insert("margen/common.h".into());
    for inc in &includes {
        let _ = writeln!(o, "#include <{inc}>");
    }
    let _ = writeln!(o, "\n#ifdef __cplusplus\nextern \"C\" {{\n#endif\n");
    // Handles.
    let _ = writeln!(o, "/* Handle types. Each handle owns one reference; release it with margen_<interface>_release. */");
    for i in ifaces.iter().filter(|i| i.kind == IfaceKind::Interface) {
        let _ = writeln!(o, "typedef struct {0} {0};", abi::handle(&i.name));
    }
    let _ = writeln!(o);
    // Types this package defines: enumerations, then callbacks, unions, slices, dictionaries.
    let own = |n: &str| api.margen_defs.iter().any(|d| d.name == n) && owners.of(api, "", n) == package;
    for (k, n) in closure.iter().filter(|(k, n)| *k == "enum" && own(n)) {
        let _ = k;
        let c = abi::enum_c(n);
        let _ = writeln!(o, "typedef enum {c} {{");
        for (idx, v) in api.enum_values(n).iter().enumerate() {
            let _ = writeln!(o, "    MARGEN_{}_{} = {idx}, /* \"{v}\" */", naming::upper_snake(n), naming::enum_value_c(v));
        }
        let _ = writeln!(o, "}} {c};\ntypedef struct {0} {{ bool has_value; {c} value; }} {0};\n", abi::optional(&Ty::Enum(n.clone())));
    }
    // Slices and arrays of this package's handles, used by its own signatures.
    let mut seqs = BTreeSet::new();
    let mut dict_seqs = BTreeSet::new();
    let mut unions: BTreeMap<String, types::Union> = BTreeMap::new();
    let mut collect = |t: &Ty| {
        fn walk(t: &Ty, seqs: &mut BTreeSet<String>, dict_seqs: &mut BTreeSet<String>, unions: &mut BTreeMap<String, types::Union>) {
            match t {
                Ty::Sequence(e) => {
                    match e.inner() {
                        Ty::Interface(n) => {
                            seqs.insert(n.clone());
                        }
                        Ty::Dictionary(n) => {
                            dict_seqs.insert(n.clone());
                        }
                        _ => {}
                    }
                    walk(e, seqs, dict_seqs, unions);
                }
                Ty::Nullable(x) => walk(x, seqs, dict_seqs, unions),
                Ty::Union(u) => {
                    unions.insert(u.name.clone(), u.clone());
                    u.members.iter().for_each(|m| walk(m, seqs, dict_seqs, unions));
                }
                _ => {}
            }
        }
        walk(t, &mut seqs, &mut dict_seqs, &mut unions);
    };
    for i in &ifaces {
        for m in listed(i) {
            for f in &m.functions {
                collect(&f.ret);
                f.params.iter().for_each(|p| collect(&p.ty));
            }
        }
    }
    for (k, n) in closure.iter().filter(|(k, n)| *k == "dictionary" && own(n)) {
        let _ = k;
        for (_, t, _, _) in api.dictionary_fields(n) {
            collect(&t);
        }
    }
    // This package's dictionaries are declared ahead, so callbacks and slices can point to them.
    for (k, n) in closure.iter().filter(|(k, n)| *k == "dictionary" && own(n)) {
        let _ = k;
        let _ = writeln!(o, "typedef struct {0} {0};", abi::dict(n));
    }
    for n in dict_seqs.iter().filter(|n| own(n)) {
        let e = Ty::Dictionary(n.clone());
        let _ = writeln!(o, "typedef struct {0} {{ const {1}* items; size_t len; }} {0};", abi::slice(&e), abi::dict(n));
    }
    let _ = writeln!(o);
    for n in seqs.iter().filter(|n| api.interfaces.get(*n).is_some_and(|i| i.margen_only && i.package == package)) {
        let e = Ty::Interface(n.clone());
        let h = abi::handle(n);
        let _ = writeln!(o, "typedef struct {0} {{ {h}* const* items; size_t len; }} {0};", abi::slice(&e));
        let _ = writeln!(o, "typedef struct {0} {{ {h}** items; size_t len; }} {0};", abi::array(&e));
        let _ = writeln!(o, "/* Releases every handle in the array, then the array. */\nMARGEN_API void {}_free({} array);\n", abi::array(&e), abi::array(&e));
    }
    for u in unions.values() {
        let tag = abi::union_tag(u);
        // Several designed headers use the same union; whichever comes first defines it.
        let guard = format!("MARGEN_UNION_{}_DEFINED", u.name.to_uppercase());
        let _ = writeln!(o, "#ifndef {guard}\n#define {guard}");
        let _ = writeln!(o, "typedef enum {tag} {{");
        for (idx, mbr) in u.members.iter().enumerate() {
            let _ = writeln!(o, "    {} = {idx},", abi::union_tag_value(u, mbr));
        }
        let _ = writeln!(o, "    MARGEN_{}_NONE = -1 /* null; only in results */\n}} {tag};", u.name.to_uppercase());
        let _ = writeln!(o, "/* One of the union's types: set tag and the matching member of value. */\ntypedef struct {0} {{\n    {tag} tag;\n    union {{", abi::union_c(u));
        for mbr in &u.members {
            let _ = writeln!(o, "        {} {};", abi::c_in(mbr, false), abi::union_field(mbr));
        }
        let _ = writeln!(o, "    }} value;\n}} {};\n#endif\n", abi::union_c(u));
    }
    for (k, n) in closure.iter().filter(|(k, n)| *k == "callback" && own(n)) {
        let _ = k;
        let c = abi::callback(n);
        let (args, ret) = api.callback_signature(n).unwrap_or((Vec::new(), Ty::Undefined));
        let mut params = vec!["void* user_data".to_string()];
        // A dictionary is lent to the callback by pointer; a dictionary result is written through `out`, which the
        // engine has initialised with the defaults. Strings and slices the callback puts in `out` need only stay
        // valid until the callback returns: the engine copies them.
        params.extend(args.iter().map(|(an, t)| {
            let ty = match t.inner() {
                Ty::Dictionary(d) => format!("const {}*", abi::dict(d)),
                t => abi::c_borrowed(t),
            };
            format!("{ty} {}", naming::c_ident(&naming::snake(an)))
        }));
        let r = match &ret {
            Ty::Undefined => "void".to_string(),
            Ty::Dictionary(d) => {
                params.push(format!("{}* out", abi::dict(d)));
                "void".to_string()
            }
            t => abi::scalar(t),
        };
        let _ = writeln!(
            o,
            "/* callback {n}. Called on the document thread; arguments are borrowed for the duration of the call. */\ntypedef {r} (*{c}_fn)({});\ntypedef struct {c} {{\n    {c}_fn invoke;\n    void* user_data;\n    margen_free_fn free_user_data; /* called once when the engine drops the callback; may be NULL */\n}} {c};\n",
            params.join(", ")
        );
    }
    for (k, n) in closure.iter().filter(|(k, n)| *k == "dictionary" && own(n)) {
        let _ = k;
        let c = abi::dict(n);
        let idl = api.margen_defs.iter().find(|d| &d.name == n).and_then(crate::api::margen_type_decl).unwrap_or_default();
        let _ = writeln!(o, "/*\n * {}\n *\n * Initialise with {c}_default, then set the members you need.\n */\ntypedef struct {c} {{\n    size_t struct_size; /* sizeof({c}) */", idl.replace('\n', "\n * "));
        for (fname, t, def, required) in api.dictionary_fields(n) {
            let cname = naming::c_ident(&naming::snake(&fname));
            let note = if required {
                " /* required */".to_string()
            } else if let Some(v) = &def {
                format!(" /* default: {} */", c_value(&t, v).replace("*/", ""))
            } else {
                " /* absent unless set */".to_string()
            };
            for (ty, prefix) in c_field_type(&t, required, def.is_some()) {
                if prefix.is_empty() {
                    let _ = writeln!(o, "    {ty} {cname};{note}");
                } else {
                    let _ = writeln!(o, "    {ty} {prefix}{cname};");
                }
            }
        }
        let _ = writeln!(o, "}} {c};\n/* Sets struct_size and every member to its default. */\nMARGEN_API void {c}_default({c}* out);\n");
    }
    // Functions.
    for i in &ifaces {
        let idoc = interface_doc(docs, Lang::C, i);
        o.push_str(&block_comment(&idoc, &DOXYGEN_C, ""));
        if i.kind == IfaceKind::Interface {
            let h = abi::handle(&i.name);
            let _ = writeln!(o, "MARGEN_API {h}* {h}_retain({h}* self);\nMARGEN_API void {h}_release({h}* self);");
            for a in api.ancestors(&i.name) {
                let _ = writeln!(o, "MARGEN_INLINE {}* {h}_as_{}({h}* self) {{ return ({}*)self; }}", abi::handle(&a), naming::snake(&a), abi::handle(&a));
            }
            let _ = writeln!(o);
        }
        for m in listed(i) {
            let doc = member_doc(docs, Lang::C, i, m);
            for f in &m.functions {
                let mut d = doc.clone();
                d.notes.extend(pages::c_ownership(f).into_iter().map(|l| l.replace("`", "")));
                o.push_str(&block_comment(&d, &DOXYGEN_C, ""));
                let _ = writeln!(o, "MARGEN_API {};\n", emit_c::prototype_with(f, false));
            }
        }
    }
    let _ = writeln!(o, "#ifdef __cplusplus\n}} /* extern \"C\" */\n#endif\n\n#endif /* {guard} */");
    Some(o)
}

// ---------------------------------------------------------------------------------------------------------------------
// C++: the layer's declarations

fn cpp_field(api: &Api, t: &Ty, required: bool, default: Option<&Value>) -> (String, String) {
    let rty = |n: &str| lang::type_name(Lang::Cpp, n);
    let optional = !required && default.is_none();
    let base = match t.inner() {
        p if p.is_plain() => match p {
            Ty::Bool => "bool".to_string(),
            Ty::Enum(e) => rty(e),
            Ty::Float { double: true, .. } => "double".into(),
            Ty::Float { .. } => "float".into(),
            Ty::Int(k) => format!("std::{}", k.c()),
            _ => unreachable!(),
        },
        Ty::Str { .. } => "std::string".into(),
        Ty::Interface(n) | Ty::CallbackInterface(n) => return (format!("const {}*", rty(n)), "nullptr".into()),
        Ty::Dictionary(n) => return (format!("const {}*", rty(n)), "nullptr".into()),
        Ty::Sequence(e) => match e.inner() {
            Ty::Interface(n) => format!("std::vector<const {}*>", rty(n)),
            Ty::Str { .. } => "std::vector<std::string>".into(),
            x if x.is_plain() => format!("std::vector<{}>", cpp_field(api, x, true, None).0),
            Ty::Dictionary(n) => format!("std::vector<{}>", rty(n)),
            _ => "std::vector<std::monostate>".into(),
        },
        Ty::Union(u) => format!(
            "std::variant<{}>",
            u.members
                .iter()
                .map(|m| match m {
                    Ty::Interface(n) => format!("const {}*", rty(n)),
                    other => cpp_field(api, other, true, None).0,
                })
                .collect::<Vec<_>>()
                .join(", ")
        ),
        Ty::Callback(_) => "std::function<void()>".into(),
        _ => "std::monostate".into(),
    };
    let nullable = t.is_nullable();
    let ty = if optional || nullable { format!("std::optional<{base}>") } else { base };
    let init = match default {
        // A union's default is a value of its first member type that can hold it.
        Some(v @ (Value::Int(_) | Value::Float(_))) if matches!(t.inner(), Ty::Union(_)) => {
            let Ty::Union(u) = t.inner() else { unreachable!() };
            let m = u.members.iter().find(|m| matches!(m, Ty::Int(_) | Ty::Float { .. })).cloned().unwrap_or(Ty::Float { double: true, unrestricted: false });
            format!("{}({v})", cpp_field(api, &m, true, None).0)
        }
        Some(Value::Str(s)) => match t.inner() {
            Ty::Enum(e) => format!("{}::{}", rty(e), naming::enum_value_rust(s)),
            _ => format!("\"{s}\""),
        },
        Some(Value::Null) | None => "{}".into(),
        Some(Value::EmptySeq) | Some(Value::EmptyDict) => "{}".into(),
        Some(Value::Int(i)) if matches!(t.inner(), Ty::Float { .. }) => format!("{i}.0"),
        Some(v) => v.to_string(),
    };
    (ty, init)
}

/// `cpp/margen/margen.hpp`: the declarations of the C++ layer for every package, with Doxygen comments.
pub fn cpp_header(docs: &Docs) -> String {
    let api = &docs.api;
    let rty = |n: &str| lang::type_name(Lang::Cpp, n);
    let mut o = String::from(
        "/*\n * Margen's C++ API: the declarations of the header-only C++20 layer over the C ABI (docs/BINDINGS.md), for Doxygen,\n * editors and checking examples. The C++ layer implements exactly these declarations.\n *\n * Handles release themselves (RAII), failing calls throw margen::DomException, strings go in as std::string_view and\n * come out as std::string, and null is std::optional or a null pointer.\n *\n",
    );
    let _ = writeln!(o, "{C_LICENSE}\n */\n\n#pragma once\n");
    for h in ["cmath", "cstdint", "functional", "initializer_list", "optional", "span", "stdexcept", "string", "string_view", "variant", "vector"] {
        let _ = writeln!(o, "#include <{h}>");
    }
    let _ = writeln!(
        o,
        "\nnamespace margen {{\n\n/**\n * The error every failing call throws: a DOMException with the web's name (`NotFoundError`, `SyntaxError`, ...),\n * or `TypeError` and `RangeError` for wrong arguments.\n * @see {SITE}/cpp/errors.html\n */\nclass DomException : public std::runtime_error {{\npublic:\n    DomException(std::string name, const std::string& message);\n    /** The web's name of the error, such as `NotFoundError`. */\n    const std::string& name() const noexcept;\n    /** The legacy numeric code, as DOMException.code; 0 for names without one. */\n    int code() const noexcept;\n\nprivate:\n    std::string name_;\n}};\n"
    );
    let classes: Vec<&Interface> = {
        let mut l: Vec<&Interface> = api.interfaces.values().filter(|i| i.kind == IfaceKind::Interface).collect();
        l.sort_by_key(|i| (api.ancestors(&i.name).len(), i.name.clone()));
        l
    };
    let _ = writeln!(o, "// Every class, declared first so that any signature can name any other.");
    for i in api.interfaces.values().filter(|i| i.kind != IfaceKind::Namespace) {
        let _ = writeln!(o, "class {};", rty(&i.name));
    }
    let used = used_types(api);
    let _ = writeln!(o);
    for (_, n) in used.iter().filter(|(k, _)| *k == "dictionary") {
        let _ = writeln!(o, "struct {};", rty(n));
    }
    let _ = writeln!(o, "\n// Enumerations: one enumerator per WebIDL string value.");
    for (_, n) in used.iter().filter(|(k, _)| *k == "enum") {
        let vals: Vec<String> = api.enum_values(n).iter().map(|v| naming::enum_value_rust(v)).collect();
        let _ = writeln!(o, "/** `enum {n}`: {}. */\nenum class {} {{ {} }};", api.enum_values(n).iter().map(|v| format!("\"{v}\"")).collect::<Vec<_>>().join(", "), rty(n), vals.join(", "));
    }
    let _ = writeln!(o, "\n// Callback interfaces: objects made from a function, compared by identity as on the web.");
    for i in api.interfaces.values().filter(|i| i.kind == IfaceKind::CallbackInterface) {
        if let Some((op, args, ret)) = api.callback_interface_operation(&i.name) {
            let a: Vec<String> = args
                .iter()
                .map(|(_, t)| match t.inner() {
                    Ty::Interface(n) => format!("const {}&", rty(n)),
                    Ty::Str { .. } => "std::string_view".into(),
                    other => cpp_field(api, other, true, None).0,
                })
                .collect();
            let r = if ret == Ty::Undefined { "void".to_string() } else { cpp_field(api, &ret, true, None).0 };
            let idoc = interface_doc(docs, Lang::Cpp, i);
            o.push_str(&block_comment(&idoc, &DOXYGEN_CPP, ""));
            let _ = writeln!(o, "class {0} {{\npublic:\n    /** Makes a `{1}` that calls `function` for `{op}`. */\n    explicit {0}(std::function<{r}({2})> function);", rty(&i.name), i.name, a.join(", "));
            // Its constants (NodeFilter's SHOW_ELEMENT, FILTER_ACCEPT, ...), as on the reference page.
            for m in i.members.iter().filter(|m| m.kind == MemberKind::Constant) {
                for sig in lang::signatures(api, Lang::Cpp, i, m) {
                    let _ = writeln!(o, "    {sig}");
                }
            }
            let _ = writeln!(o, "}};");
        }
    }
    let _ = writeln!(o, "\n// Dictionaries: option bags with the WebIDL defaults; members left alone keep them.");
    // Dictionaries in an order where each parent comes first.
    let mut dicts: Vec<&String> = used.iter().filter(|(k, _)| *k == "dictionary").map(|(_, n)| n).collect();
    dicts.sort_by_key(|n| {
        let mut depth = 0;
        let mut cur = dict_parent(api, n);
        while let Some(p) = cur {
            depth += 1;
            cur = dict_parent(api, &p);
        }
        (depth, (*n).clone())
    });
    for n in dicts {
        let parent = dict_parent(api, n).map(|p| format!(" : {}", rty(&p))).unwrap_or_default();
        let _ = writeln!(o, "/** `dictionary {n}`. */\nstruct {}{parent} {{", rty(n));
        for (fname, t, def, required) in own_fields(api, n) {
            let (ty, init) = cpp_field(api, &t, required, def.as_ref());
            let _ = writeln!(o, "    {ty} {}{};", lang::cpp_ident(&fname), if init == "{}" { "{}".to_string() } else { format!(" = {init}") });
        }
        let _ = writeln!(o, "}};");
    }
    let _ = writeln!(o);
    for i in &classes {
        let idoc = interface_doc(docs, Lang::Cpp, i);
        o.push_str(&block_comment(&idoc, &DOXYGEN_CPP, ""));
        let parent = i.parent.as_ref().filter(|p| api.interfaces.contains_key(*p)).map(|p| format!(" : public {}", rty(p))).unwrap_or_default();
        let _ = writeln!(o, "class {}{parent} {{\npublic:", rty(&i.name));
        let mut seen = BTreeSet::new();
        for m in listed(i) {
            let doc = member_doc(docs, Lang::Cpp, i, m);
            let sigs = lang::signatures(api, Lang::Cpp, i, m);
            for s in sigs {
                // Overloads that are the same in C++ (two IDL types that map to one C++ type) are declared once.
                if !seen.insert(s.clone()) {
                    continue;
                }
                o.push_str(&block_comment(&doc, &DOXYGEN_CPP, "    "));
                let _ = writeln!(o, "    {s}");
            }
        }
        let _ = writeln!(o, "}};\n");
    }
    for i in api.interfaces.values().filter(|i| i.kind == IfaceKind::Namespace) {
        let idoc = interface_doc(docs, Lang::Cpp, i);
        o.push_str(&block_comment(&idoc, &DOXYGEN_CPP, ""));
        let ns = if i.margen_only { i.name.clone() } else { rty(&i.name) };
        let _ = writeln!(o, "namespace {ns} {{");
        for m in listed(i) {
            let doc = member_doc(docs, Lang::Cpp, i, m);
            for s in lang::signatures(api, Lang::Cpp, i, m) {
                o.push_str(&block_comment(&doc, &DOXYGEN_CPP, "    "));
                let _ = writeln!(o, "    {}", s.trim_start_matches("static "));
            }
        }
        let _ = writeln!(o, "}} // namespace {ns}\n");
    }
    let _ = writeln!(o, "}} // namespace margen");
    o
}

/// The headers the documentation tells C++ readers to include (`margen/dom.hpp`, `margen/window.hpp`, ...): each
/// includes `margen.hpp`.
pub fn cpp_forwarders(api: &Api) -> Vec<File> {
    let mut names: BTreeSet<String> = groups::all().skip(1).map(|g| groups::info(g).name.to_string()).collect();
    for p in packages(api) {
        if api.interfaces.values().any(|i| i.margen_only && i.package == p) {
            names.insert(if short(&p).is_empty() { "window".into() } else { short(&p).to_string() });
        }
    }
    names
        .into_iter()
        .map(|n| (format!("cpp/margen/{n}.hpp"), format!("/* Generated by margen-docgen. The C++ declarations of `{n}`: see margen.hpp. */\n#pragma once\n#include \"margen.hpp\"\n")))
        .collect()
}

// ---------------------------------------------------------------------------------------------------------------------
// Python stubs

fn py_module(package: &str) -> String {
    if short(package).is_empty() {
        "margen".into()
    } else {
        format!("margen.{}", short(package))
    }
}

fn py_file(package: &str) -> String {
    if short(package).is_empty() {
        "python/margen/__init__.pyi".into()
    } else {
        format!("python/margen/{}.pyi", short(package))
    }
}

/// The `.pyi` stub of one package.
pub fn python_stub(docs: &Docs, owners: &Owners, package: &str) -> String {
    let api = &docs.api;
    let ifaces = package_interfaces(api, package);
    let used = used_types(api);
    let module = py_module(package);
    let mut body = String::new();
    let mut referenced: BTreeSet<(&'static str, String)> = BTreeSet::new();
    // Enumerations and dictionaries this package defines.
    for (k, n) in used.iter().filter(|(k, n)| (*k == "enum" || *k == "dictionary") && owners.of(api, k, n) == package) {
        if *k == "enum" {
            let _ = writeln!(body, "{n} = Literal[{}]\n", api.enum_values(n).iter().map(|v| format!("\"{v}\"")).collect::<Vec<_>>().join(", "));
        } else {
            let parent = dict_parent(api, n);
            if let Some(p) = &parent {
                referenced.insert(("dictionary", p.clone()));
            }
            let _ = writeln!(body, "class {n}({}total=False):\n    \"\"\"The `{n}` dictionary: a dict with these keys; keys left out take their defaults.\"\"\"", parent.map(|p| format!("{p}, ")).unwrap_or_else(|| "TypedDict, ".into()));
            let fields = own_fields(api, n);
            if fields.is_empty() {
                let _ = writeln!(body, "    pass");
            }
            for (fname, t, _, required) in fields {
                named_types(&t, &mut referenced);
                let ty = lang::py_in_type(api, &t);
                let _ = writeln!(body, "    {}: {}", lang::py_ident(&fname), if required { format!("Required[{ty}]") } else { ty });
            }
            let _ = writeln!(body);
        }
    }
    for i in &ifaces {
        if i.kind == IfaceKind::CallbackInterface {
            // A callback interface is a plain function in Python; its constants (NodeFilter.SHOW_ELEMENT) are on a
            // class of the same name.
            let consts: Vec<&Member> = i.members.iter().filter(|m| m.kind == MemberKind::Constant).collect();
            if !consts.is_empty() {
                let _ = writeln!(body, "class {}:", i.name);
                body.push_str(&python_docstring(&interface_doc(docs, Lang::Python, i), "    "));
                for m in consts {
                    let _ = writeln!(body, "    {}: Final = {}", m.name, m.constant.as_ref().map(|c| c.value.to_string()).unwrap_or_default());
                }
                let _ = writeln!(body);
            }
            continue;
        }
        let module_functions = i.kind == IfaceKind::Namespace && i.margen_only;
        let idoc = interface_doc(docs, Lang::Python, i);
        let indent = if module_functions { "" } else { "    " };
        if !module_functions {
            let parent = i.parent.clone().filter(|p| api.interfaces.contains_key(p));
            if let Some(p) = &parent {
                referenced.insert(("interface", p.clone()));
            }
            let _ = writeln!(body, "class {}{}:", i.name, parent.map(|p| format!("({p})")).unwrap_or_default());
            body.push_str(&python_docstring(&idoc, "    "));
        } else {
            let _ = writeln!(body, "# {}: {}", i.name, idoc.summary);
        }
        for m in listed(i) {
            let doc = member_doc(docs, Lang::Python, i, m);
            if m.kind == MemberKind::Constant {
                let _ = writeln!(body, "{indent}{}: Final = {}", m.name, m.constant.as_ref().map(|c| c.value.to_string()).unwrap_or_default());
                continue;
            }
            for f in &m.functions {
                named_types(&f.ret, &mut referenced);
                f.params.iter().for_each(|p| named_types(&p.ty, &mut referenced));
            }
            let overload = m.functions.iter().filter(|f| matches!(f.kind, FnKind::Operation | FnKind::Constructor)).count() > 1;
            for f in &m.functions {
                let sig = lang::py_signature(api, i, f);
                let sig = if overload { format!("@overload\n{sig}") } else { sig };
                // Decorator lines, then `def ...:`.
                for l in sig.lines() {
                    let colon = if l.starts_with('@') { "" } else { ":" };
                    let _ = writeln!(body, "{indent}{l}{colon}");
                }
                if f.kind == FnKind::Setter {
                    let _ = writeln!(body, "{indent}    ...");
                } else {
                    body.push_str(&python_docstring(&doc, &format!("{indent}    ")));
                    let _ = writeln!(body, "{indent}    ...");
                }
            }
        }
        let _ = writeln!(body);
    }
    // Imports of the names defined by other packages.
    let mut imports: BTreeMap<String, BTreeSet<String>> = BTreeMap::new();
    for (k, n) in &referenced {
        let p = owners.of(api, k, n);
        if p != package && *k != "callback" && !(api.interfaces.get(n).is_some_and(|i| i.kind == IfaceKind::CallbackInterface)) {
            imports.entry(py_module(&p)).or_default().insert(n.clone());
        }
    }
    let mut o = format!(
        "# Type stubs of the `{module}` module, with the descriptions from docs/reference as docstrings.\n# Generated by margen-docgen; do not edit. The full reference: {SITE}/python/reference/index.html\n\nfrom __future__ import annotations\n\nfrom collections.abc import Callable, Sequence\nfrom typing import Any, Final, Literal, Required, TypedDict, overload\n\n"
    );
    for (m, names) in imports {
        let _ = writeln!(o, "from {m} import {}", names.into_iter().collect::<Vec<_>>().join(", "));
    }
    o.push('\n');
    o.push_str(&body);
    o.trim_end().to_string() + "\n"
}

// ---------------------------------------------------------------------------------------------------------------------
// TypeScript declarations

fn ts_module(package: &str) -> String {
    if short(package).is_empty() {
        "margen".into()
    } else {
        format!("@margen/{}", short(package))
    }
}

fn ts_callback_type(api: &Api, args: &[(String, Ty)], ret: &Ty) -> String {
    format!(
        "({}) => {}",
        args.iter().map(|(n, t)| format!("{}: {}", lang::js_param(n), lang::ts_type(api, t))).collect::<Vec<_>>().join(", "),
        lang::ts_type(api, ret)
    )
}

/// `typescript/margen.d.ts`: one `declare module` per package.
pub fn typescript(docs: &Docs, owners: &Owners) -> String {
    let api = &docs.api;
    let used = used_types(api);
    let mut o = format!(
        "// TypeScript declarations of Margen's packages for Bun, with the descriptions from docs/reference as JSDoc.\n// Generated by margen-docgen; do not edit. The full reference: {SITE}/bun/reference/index.html\n//\n// Names and shapes are the web's, as in lib.dom.d.ts. Members that are not available are left out.\n"
    );
    for package in packages(api) {
        let module = ts_module(&package);
        let mut body = String::new();
        let mut referenced: BTreeSet<(&'static str, String)> = BTreeSet::new();
        for (k, n) in used.iter().filter(|(k, n)| owners.of(api, k, n) == package && *k != "interface") {
            match *k {
                "enum" => {
                    let _ = writeln!(body, "    /** The `{n}` enumeration. */\n    export type {n} = {};\n", api.enum_values(n).iter().map(|v| format!("\"{v}\"")).collect::<Vec<_>>().join(" | "));
                }
                "callback" => {
                    if let Some((args, ret)) = api.callback_signature(n) {
                        args.iter().for_each(|(_, t)| named_types(t, &mut referenced));
                        let _ = writeln!(body, "    /** The `{n}` callback. */\n    export type {n} = {};\n", ts_callback_type(api, &args, &ret));
                    }
                }
                _ => {
                    let parent = dict_parent(api, n);
                    if let Some(p) = &parent {
                        referenced.insert(("dictionary", p.clone()));
                    }
                    let _ = writeln!(body, "    /** The `{n}` dictionary: members left out take their defaults. */\n    export interface {n}{} {{", parent.map(|p| format!(" extends {p}")).unwrap_or_default());
                    for (fname, t, def, required) in own_fields(api, n) {
                        named_types(&t, &mut referenced);
                        let d = def.map(|v| format!(" /** Default: {v}. */")).unwrap_or_default();
                        let _ = writeln!(body, "       {d} {fname}{}: {};", if required { "" } else { "?" }, lang::ts_type(api, &t));
                    }
                    let _ = writeln!(body, "    }}\n");
                }
            }
        }
        for i in package_interfaces(api, &package) {
            let idoc = interface_doc(docs, Lang::Bun, i);
            if i.kind == IfaceKind::CallbackInterface {
                if let Some((op, args, ret)) = api.callback_interface_operation(&i.name) {
                    args.iter().for_each(|(_, t)| named_types(t, &mut referenced));
                    body.push_str(&block_comment(&idoc, &JSDOC, "    "));
                    let _ = writeln!(
                        body,
                        "    export type {} = ({}) | {{ {op}({}): {} }};\n",
                        i.name,
                        ts_callback_type(api, &args, &ret),
                        args.iter().map(|(n, t)| format!("{}: {}", lang::js_param(n), lang::ts_type(api, t))).collect::<Vec<_>>().join(", "),
                        lang::ts_type(api, &ret)
                    );
                    // Its constants live on a value of the same name, as in lib.dom.d.ts (`NodeFilter.SHOW_ELEMENT`).
                    let consts: Vec<String> = i.members.iter().filter(|m| m.kind == MemberKind::Constant).flat_map(|m| lang::signatures(api, Lang::Bun, i, m)).collect();
                    if !consts.is_empty() {
                        let _ = writeln!(body, "    export const {}: {{\n{}\n    }};\n", i.name, consts.iter().map(|c| format!("        {c}")).collect::<Vec<_>>().join("\n"));
                    }
                }
                continue;
            }
            body.push_str(&block_comment(&idoc, &JSDOC, "    "));
            let margen_ns = i.kind == IfaceKind::Namespace && i.margen_only;
            let (open, close, indent) = if margen_ns {
                (String::new(), String::new(), "    ")
            } else if i.kind == IfaceKind::Namespace {
                (format!("    export namespace {} {{\n", i.name), "    }\n".to_string(), "        ")
            } else {
                let parent = i.parent.clone().filter(|p| api.interfaces.contains_key(p));
                if let Some(p) = &parent {
                    referenced.insert(("interface", p.clone()));
                }
                (format!("    export class {}{} {{\n", i.name, parent.map(|p| format!(" extends {p}")).unwrap_or_default()), "    }\n".to_string(), "        ")
            };
            body.push_str(&open);
            for m in listed(i) {
                for f in &m.functions {
                    named_types(&f.ret, &mut referenced);
                    f.params.iter().for_each(|p| named_types(&p.ty, &mut referenced));
                }
                let doc = member_doc(docs, Lang::Bun, i, m);
                for s in lang::signatures(api, Lang::Bun, i, m) {
                    body.push_str(&block_comment(&doc, &JSDOC, indent));
                    let s = if margen_ns { format!("export {s}") } else { s };
                    let s = if i.kind == IfaceKind::Namespace && !margen_ns { format!("export {}", s.trim_start_matches("static ")) } else { s };
                    let _ = writeln!(body, "{indent}{s}");
                }
            }
            body.push_str(&close);
            body.push('\n');
        }
        let mut imports: BTreeMap<String, BTreeSet<String>> = BTreeMap::new();
        for (k, n) in &referenced {
            let p = owners.of(api, k, n);
            if p != package {
                imports.entry(ts_module(&p)).or_default().insert(n.clone());
            }
        }
        let _ = writeln!(o, "\ndeclare module \"{module}\" {{");
        for (m, names) in imports {
            let _ = writeln!(o, "    import type {{ {} }} from \"{m}\";", names.into_iter().collect::<Vec<_>>().join(", "));
        }
        o.push_str(&body);
        let _ = writeln!(o, "}}");
    }
    o
}

// ---------------------------------------------------------------------------------------------------------------------
// Everything

/// Every editor file.
pub fn files(docs: &Docs) -> Vec<File> {
    let api = &docs.api;
    let owners = Owners::new(api);
    let mut out: Vec<File> = vec![("docs.json".into(), docs_json(docs))];
    for g in groups::all().skip(1) {
        if api.interfaces.values().any(|i| i.group == Some(g)) {
            out.push((format!("c/margen/{}.doxygen.h", groups::info(g).name), c_doxygen(docs, g)));
        }
    }
    for p in packages(api) {
        if let Some(h) = c_designed(docs, &owners, &p) {
            out.push((format!("c/margen/{}.h", if short(&p).is_empty() { "window" } else { short(&p) }), h));
        }
        out.push((py_file(&p), python_stub(docs, &owners, &p)));
    }
    out.push(("cpp/margen/margen.hpp".into(), cpp_header(docs)));
    out.extend(cpp_forwarders(api));
    out.push(("typescript/margen.d.ts".into(), typescript(docs, &owners)));
    out.sort();
    out
}

// ---------------------------------------------------------------------------------------------------------------------
// Examples, for checking

/// Every example of the reference as a file that can be checked on its own: C and C++ compile against
/// the generated headers and the declarations above, Rust, Python and TypeScript parse. Returned as (path, text).
pub fn extract_examples(docs: &Docs) -> Result<Vec<File>, String> {
    let api = &docs.api;
    let mut out: Vec<File> = Vec::new();
    let c_prelude = {
        let mut s = String::from("/* Generated by margen-docgen for checking; compiled with -fsyntax-only. */\n#include <stddef.h>\n#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n#include <margen/abi.h>\n");
        for g in groups::all().skip(1) {
            let _ = writeln!(s, "#include <margen/{}.h>", groups::info(g).name);
        }
        for p in packages(api) {
            if api.interfaces.values().any(|i| i.margen_only && i.package == p) {
                let _ = writeln!(s, "#include <margen/{}.h>", if short(&p).is_empty() { "window" } else { short(&p) });
            }
        }
        s
    };
    for page in docs.reference.pages.values() {
        let mut items: Vec<(String, &Description)> = vec![("interface".into(), &page.intro)];
        items.extend(page.members.iter().map(|(n, d)| (n.clone(), d)));
        for (name, d) in items {
            let base = format!("{}-{}", page.interface, name);
            for lang in Lang::ALL {
                let Some(code) = pages::example_in(api, lang, &page.interface, d).map(|(c, _)| c) else { continue };
                let free: Vec<(String, Ty)> = d
                    .example
                    .as_ref()
                    .and_then(|e| Example::parse(e).ok())
                    .and_then(|e| e.resolve(api, &page.interface).ok())
                    .map(|r| {
                        r.vars
                            .iter()
                            .filter(|v| v.free)
                            // Named as Example::render names them in this language.
                            .map(|v| (crate::example::var_ident(lang, &v.name), v.ty.inner().clone()))
                            .collect()
                    })
                    .unwrap_or_default();
                let hand = d.examples.contains_key(&lang);
                out.push(wrap_example(api, lang, &format!("reference/{base}"), &code, &free, hand, &c_prelude));
            }
        }
    }
    out.sort();
    Ok(out)
}

fn ext(lang: Lang) -> &'static str {
    match lang {
        Lang::Rust => "rs",
        Lang::C => "c",
        Lang::Cpp => "cpp",
        Lang::Python => "py",
        Lang::Bun => "ts",
    }
}

/// Puts an example into a file that can be checked. Hand-written examples are complete programs or fragments: C and
/// C++ ones that have no `#include` get the prelude, fragments without a function get wrapped in one.
fn wrap_example(api: &Api, lang: Lang, base: &str, code: &str, free: &[(String, Ty)], hand: bool, c_prelude: &str) -> File {
    let path = format!("{}/{base}.{}", lang.slug(), ext(lang));
    let has_fn = match lang {
        // A file with its own includes is complete; so is one that defines a function at the top level.
        Lang::C | Lang::Cpp => code.contains("#include") || code.contains("int main") || code.lines().any(|l| l.starts_with("static ") || l.starts_with("int ") || l.starts_with("void ") || l.starts_with("margen_status ")),
        Lang::Rust => code.contains("fn "),
        _ => true,
    };
    let text = match lang {
        Lang::C => {
            let mut s = if code.contains("#include") { String::new() } else { c_prelude.to_string() };
            if has_fn {
                s.push_str(code);
            } else {
                let params: Vec<String> = free.iter().map(|(n, t)| format!("{} {n}", abi::c_in(t, false))).collect();
                let _ = write!(s, "void example({});\nvoid example({})\n{{\n{}\n}}", if params.is_empty() { "void".into() } else { params.join(", ") }, if params.is_empty() { "void".into() } else { params.join(", ") }, indent(code, "    "));
            }
            s.push('\n');
            s
        }
        Lang::Cpp => {
            let mut s = if code.contains("#include") { String::new() } else { "#include <cstdio>\n#include <iostream>\n#include <string>\n#include <margen/margen.hpp>\n".to_string() };
            if has_fn {
                s.push_str(code);
            } else {
                // A hand-written fragment uses objects named after their interface (`window`, `element`) without
                // declaring them: they become the wrapper's parameters.
                let mut free: Vec<(String, Ty)> = free.to_vec();
                if hand {
                    for i in api.interfaces.values().filter(|i| i.kind == IfaceKind::Interface) {
                        let var = crate::example::var_ident(Lang::Cpp, &i.name);
                        if !free.iter().any(|(n, _)| *n == var) && uses_undeclared(code, &var) {
                            free.push((var, Ty::Interface(i.name.clone())));
                        }
                    }
                }
                let params: Vec<String> = free
                    .iter()
                    .map(|(n, t)| match t {
                        Ty::Interface(i) => format!("margen::{}& {n}", lang::type_name(Lang::Cpp, i)),
                        Ty::Str { .. } => format!("std::string_view {n}"),
                        Ty::Enum(e) => format!("margen::{} {n}", lang::type_name(Lang::Cpp, e)),
                        t => format!("{} {n}", cpp_field(api, t, true, None).0),
                    })
                    .collect();
                let _ = write!(s, "void example({});\nvoid example({})\n{{\n{}\n}}", params.join(", "), params.join(", "), indent(code, "    "));
            }
            s.push('\n');
            s
        }
        Lang::Rust => {
            if has_fn {
                format!("{code}\n")
            } else {
                format!("fn example() -> Result<(), margen::DomException> {{\n{}\n    Ok(())\n}}\n", indent(code, "    "))
            }
        }
        Lang::Python => format!("{code}\n"),
        Lang::Bun => {
            if hand && code.contains("import ") {
                format!("{code}\n")
            } else {
                let mut s = String::new();
                for (n, t) in free {
                    match t {
                        Ty::Interface(i) => {
                            let _ = writeln!(s, "declare const {n}: import(\"{}\").{i};", ts_module(&api.interfaces.get(i).map(|x| x.package.clone()).unwrap_or_else(|| "margen".into())));
                        }
                        t => {
                            let _ = writeln!(s, "declare const {n}: {};", lang::ts_type(api, t));
                        }
                    }
                }
                s.push_str(code);
                s.push_str("\nexport {};\n");
                s
            }
        }
    };
    (path, text)
}

fn indent(code: &str, by: &str) -> String {
    code.lines().map(|l| if l.is_empty() { String::new() } else { format!("{by}{l}") }).collect::<Vec<_>>().join("\n")
}

/// Whether a fragment uses `var` as an object (`var.` or as an argument) without declaring it.
fn uses_undeclared(code: &str, var: &str) -> bool {
    let is_word = |c: Option<char>| c.is_some_and(|c| c.is_alphanumeric() || c == '_');
    let mut used = false;
    for (i, _) in code.match_indices(var) {
        let before = code[..i].chars().next_back();
        let after = code[i + var.len()..].chars().next();
        if is_word(before) || is_word(after) || before == Some('.') || before == Some(':') {
            continue;
        }
        let prefix = code[..i].trim_end();
        // A declaration: `auto var`, `Type var`, `Type& var` (but not `f(&var)`).
        let reference_decl = prefix.strip_suffix('&').is_some_and(|p| p.chars().next_back().is_some_and(|c| c.is_alphanumeric() || c == '>'));
        if prefix.ends_with("auto") || reference_decl || prefix.chars().next_back().is_some_and(|c| c.is_alphanumeric() || c == '>') && !prefix.ends_with("return") {
            return false;
        }
        used = true;
    }
    used
}
