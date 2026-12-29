//! What each language really has: every member declared in the committed bindings, with its name and signature.
//!
//! The site only shows a member in a language whose binding declares it. So this module reads the bindings themselves (the
//! Rust modules, the C headers, the C++ header, the Python stubs and the TypeScript declarations), not the WebIDL or the
//! C ABI: a member that exists in C but was never wrapped in Python must not appear in Python's reference. The bindings write the
//! WebIDL declaration of each member next to it, which is what ties a declaration to its web name.
//!
//! What only Margen has (`docs/reference/margen.idl`: the `Window`, the engines, the output functions) is written by hand in
//! every language, and part of it is only planned. Its members are looked for by name, so a planned member counts as built
//! from the day a binding declares it. [`EXCEPTIONS`] has the few that a language writes in another form.

use crate::api::{Api, IfaceKind, Interface, Member, MemberKind};
use crate::lang::{self, Lang};
use margen_bindgen::{abi, naming};
use margen_bindgen::types::Ty;
use std::collections::{BTreeMap, BTreeSet};
use std::path::Path;

/// One declaration of a member in one language. An attribute that can be set has two, and so may an overloaded method.
#[derive(Clone, Debug, PartialEq)]
pub struct Declaration {
    /// The member's name in the language: `get_attribute`, `getAttribute`, `margen_element_get_attribute`.
    pub name: String,
    /// The declaration as a reader would write it, without a body: `fn get_attribute(&self, ...) -> ...`.
    pub signature: String,
    /// The Rust extension trait that must be in scope, or the C or C++ header; empty where nothing is needed.
    pub home: String,
    pub setter: bool,
}

/// How a listener is made from a function. In these languages nothing in the binding ties it to a web name.
const LISTENERS: &[(Lang, &str, &str, &str)] = &[
    (Lang::Rust, "crates/domtree/webapi/rust/dom.rs", "EventListener::new", "pub fn new(f: impl Fn(&Event) + Send + 'static) -> EventListener"),
    (Lang::C, "crates/domtree/webapi/margen/dom.h", "margen_event_listener_new", "margen_event_listener* margen_event_listener_new(margen_event_listener_handle_event_fn handle_event, void* user_data, margen_free_fn free_user_data)"),
    (Lang::Cpp, "crates/margen/webapi/margen/web.hpp", "EventListener::create", "static EventListener create(Function function)"),
];

/// A member of the Margen-only API that a language has in another form than the one its naming rules give.
struct Exception {
    lang: Lang,
    interface: &'static str,
    member: &'static str,
    /// What the language calls it.
    name: &'static str,
    /// The declaration to show.
    signature: &'static str,
    /// Where it is declared, and the text that declares it.
    path: &'static str,
    text: &'static str,
}

const fn engine(lang: Lang, interface: &'static str, name: &'static str, path: &'static str, text: &'static str) -> Exception {
    Exception { lang, interface, member: "constructor", name, signature: name, path, text }
}

/// Reading the bindings fails when a line here is wrong: when the binding no longer has the text, and when it has the
/// member under its regular name too, so that the line is not needed any more.
const EXCEPTIONS: &[Exception] = &[
    // An engine without settings is a value in these languages, and a class with a constructor in Python and Bun.
    engine(Lang::Rust, "Style", "Engine::Style", "crates/margen/src/lib.rs", "Engine::Style => sys::MARGEN_ENGINE_STYLE"),
    engine(Lang::Rust, "Layout", "Engine::Layout", "crates/margen/src/lib.rs", "Engine::Layout => sys::MARGEN_ENGINE_LAYOUT"),
    engine(Lang::Rust, "Animations", "Engine::Animations", "crates/margen/src/lib.rs", "Engine::Animations => sys::MARGEN_ENGINE_ANIMATIONS"),
    engine(Lang::Cpp, "Style", "Engine::Style", "crates/margen/include/margen/margen.hpp", "static const Engine Style;"),
    engine(Lang::Cpp, "Layout", "Engine::Layout", "crates/margen/include/margen/margen.hpp", "static const Engine Layout;"),
    engine(Lang::Cpp, "Animations", "Engine::Animations", "crates/margen/include/margen/margen.hpp", "static const Engine Animations;"),
    engine(Lang::C, "Style", "MARGEN_ENGINE_STYLE", "crates/margen/include/margen/window.h", "#define MARGEN_ENGINE_STYLE "),
    engine(Lang::C, "Layout", "MARGEN_ENGINE_LAYOUT", "crates/margen/include/margen/window.h", "#define MARGEN_ENGINE_LAYOUT "),
    engine(Lang::C, "Animations", "MARGEN_ENGINE_ANIMATIONS", "crates/margen/include/margen/window.h", "#define MARGEN_ENGINE_ANIMATIONS "),
    // C runs many calls in one go with a function of the library itself, not of the window.
    Exception {
        lang: Lang::C,
        interface: "Window",
        member: "batch",
        name: "margen_run_on_document_thread",
        signature: "bool margen_run_on_document_thread(margen_job_fn job, void* context)",
        path: "crates/internal/margen-abi/include/margen/abi.h",
        text: "bool margen_run_on_document_thread(margen_job_fn job, void* context)",
    },
];

/// The members of `Window` that only the bindings have, and `margen.idl` does not.
const WINDOW_EXTRAS: &[&str] = &["hasEngine", "close", "closed", "pollLoaded", "eventTarget", "addEventListener", "removeEventListener", "dispatchEvent"];

/// The members of every language, by interface and web name.
#[derive(Default)]
pub struct Surface {
    members: BTreeMap<(Lang, String), BTreeMap<String, Vec<Declaration>>>,
    /// The form of a member that can be awaited, by language, interface and web name: `append_child_async`.
    awaitable: BTreeMap<(Lang, String, String), String>,
    /// The types a call names that have no page: the fields of a set of settings (`EventInit`: `bubbles`, ...), by language
    /// and by the type's name in it.
    fields: BTreeMap<(Lang, String), Vec<String>>,
    /// C only: the type of a function that a call takes (`margen_job_fn`), as the header declares it.
    callbacks: BTreeMap<String, String>,
    /// The engines that are made without settings, by language and interface. They have no page of their own: the guides
    /// show them, and the settings of `Window`.
    engines: BTreeMap<(Lang, String), Declaration>,
    /// The types of `margen.idl` that a language declares under their own names.
    types: BTreeSet<(Lang, String)>,
    /// The settings that `margen.idl` gives a dictionary and that a language's form of it does not have: an entry for every
    /// language that has the dictionary, empty when nothing is missing.
    missing_settings: BTreeMap<(Lang, String), Vec<String>>,
}

impl Surface {
    /// Reads the bindings of the checkout at `root`. `api` says which Margen-only members to look for.
    pub fn read(root: &Path, api: &Api) -> Result<Surface, String> {
        let read = |path: &str| std::fs::read_to_string(root.join(path)).map_err(|e| format!("cannot read {path}: {e}"));
        let mut s = Surface::default();
        for (crate_name, module) in [("domtree", "dom"), ("markdom", "html"), ("svgdom", "svg"), ("cssstyle", "cssom"), ("boxlayout", "cssom_view"), ("animtimeline", "web_animations")] {
            s.rust(&read(&format!("crates/{crate_name}/webapi/rust/{module}.rs"))?, module);
            s.c(&read(&format!("crates/{crate_name}/webapi/margen/{module}.h"))?);
        }
        s.cpp(&read("crates/margen/webapi/margen/web.hpp")?);
        s.python(&read("bindings/python/src/margen/web.pyi")?);
        s.typescript(&read("bindings/js/lib/web.d.ts")?);
        for (lang, path, name, signature) in LISTENERS {
            if !read(path)?.contains(signature) {
                return Err(format!("{path}: the EventListener's constructor is no longer {signature:?}"));
            }
            let signature = signature.trim_start_matches("explicit ").trim_start_matches("pub ").to_string();
            s.add(*lang, "EventListener", "constructor", Declaration { name: name.to_string(), signature, home: String::new(), setter: false });
        }
        let planned = api.interfaces.get("Window").into_iter().flat_map(|i| &i.members).filter(|m| m.kind != MemberKind::Constructor).map(|m| m.name.as_str());
        let window: Vec<&str> = planned.chain(WINDOW_EXTRAS.iter().copied()).collect();
        s.window(Lang::Rust, &read("crates/margen/src/lib.rs")?, &window);
        s.window(Lang::C, &read("crates/margen/include/margen/window.h")?, &window);
        s.window(Lang::Cpp, &read("crates/margen/include/margen/margen.hpp")?, &window);
        s.window(Lang::Python, &read("bindings/python/src/margen/window.py")?, &window);
        s.window(Lang::Bun, &read("bindings/js/lib/index.d.ts")?, &window);
        for (lang, interface, member, declaration) in crate::loading::declarations(root)? {
            s.add(lang, interface, member, declaration);
        }
        for lang in Lang::ALL {
            s.margen_only(lang, api, &handwritten(root, lang)?);
        }
        s.exceptions(EXCEPTIONS, api, read)?;
        s.type_declarations(Lang::Rust, &read("crates/domtree/webapi/rust/dom.rs")?);
        s.type_declarations(Lang::Rust, &read("crates/boxlayout/webapi/rust/cssom_view.rs")?);
        s.type_declarations(Lang::Rust, &read("crates/animtimeline/webapi/rust/web_animations.rs")?);
        s.type_declarations(Lang::Cpp, &read("crates/margen/webapi/margen/web.hpp")?);
        s.type_declarations(Lang::C, &read("crates/domtree/webapi/margen/dom.h")?);
        s.type_declarations(Lang::C, &read("crates/boxlayout/webapi/margen/cssom_view.h")?);
        s.type_declarations(Lang::C, &read("crates/animtimeline/webapi/margen/web_animations.h")?);
        s.type_declarations(Lang::C, &read("crates/internal/margen-abi/include/margen/abi.h")?);
        s.type_declarations(Lang::Python, &read("bindings/python/src/margen/web.pyi")?);
        s.type_declarations(Lang::Bun, &read("bindings/js/lib/web.d.ts")?);
        for lang in Lang::ALL {
            if !s.has(lang, "Window", "constructor") || !s.has(lang, "Element", "getAttribute") {
                return Err(format!("could not read the {} binding: its declarations are not where surface.rs looks", lang.title()));
            }
        }
        Ok(s)
    }

    /// The declaration of a member that a program can use today, also of an engine without a page.
    pub fn built(&self, lang: Lang, interface: &str, member: &str) -> Option<&Declaration> {
        let engine = || self.engines.get(&(lang, interface.to_string())).filter(|_| member == "constructor");
        self.declarations(lang, interface, member).and_then(|d| d.first()).or_else(engine)
    }

    /// Whether a language has an interface of `margen.idl`: its type, or a member of it.
    pub fn built_interface(&self, lang: Lang, interface: &str) -> bool {
        let key = (lang, interface.to_string());
        self.types.contains(&key) || self.engines.contains_key(&key) || self.members.contains_key(&key)
    }

    /// The settings of a dictionary of `margen.idl` that a language does not take yet, by their web names.
    pub fn missing_settings(&self, lang: Lang, dictionary: &str) -> &[String] {
        self.missing_settings.get(&(lang, dictionary.to_string())).map_or(&[], Vec::as_slice)
    }

    /// Whether a language takes a setting of a dictionary; `None` if it does not have the dictionary under that name.
    pub fn takes_setting(&self, lang: Lang, dictionary: &str, setting: &str) -> Option<bool> {
        self.missing_settings.get(&(lang, dictionary.to_string())).map(|missing| !missing.iter().any(|s| s == setting))
    }

    pub fn has(&self, lang: Lang, interface: &str, member: &str) -> bool {
        self.declarations(lang, interface, member).is_some()
    }

    pub fn declarations(&self, lang: Lang, interface: &str, member: &str) -> Option<&[Declaration]> {
        self.members.get(&(lang, interface.to_string()))?.get(member).map(Vec::as_slice)
    }

    /// The name of the member's form that can be awaited, where the language has one.
    pub fn awaitable(&self, lang: Lang, interface: &str, member: &str) -> Option<&str> {
        self.awaitable.get(&(lang, interface.to_string(), member.to_string())).map(String::as_str)
    }

    /// The fields of a set of settings, by the type's name in the language: `EventInit`, `margen_event_init`.
    pub fn fields(&self, lang: Lang, name: &str) -> &[String] {
        self.fields.get(&(lang, name.to_string())).map_or(&[], Vec::as_slice)
    }

    /// C only: the declarations of the function types a signature names.
    pub fn callbacks(&self, signature: &str) -> Vec<&str> {
        signature.split(|c: char| !c.is_ascii_alphanumeric() && c != '_').filter_map(|word| self.callbacks.get(word)).map(String::as_str).collect()
    }

    /// What a language calls a web name, wherever it has it.
    pub fn find(&self, lang: Lang, member: &str) -> Option<String> {
        self.members.iter().filter(|((l, _), _)| *l == lang).find_map(|(_, m)| m.get(member)).map(|d| d[0].name.clone())
    }

    /// The members of an interface in a language, by web name.
    pub fn members(&self, lang: Lang, interface: &str) -> Option<&BTreeMap<String, Vec<Declaration>>> {
        self.members.get(&(lang, interface.to_string()))
    }

    /// Every declaration of a language: whether it sets, how many arguments it takes, and its name.
    pub fn names_with_arguments(&self, lang: Lang) -> BTreeMap<(String, String), Vec<(bool, usize, String)>> {
        let mut out = BTreeMap::new();
        for ((_, interface), members) in self.members.iter().filter(|((l, _), _)| *l == lang) {
            for (member, declarations) in members {
                let all = declarations.iter().map(|d| (d.setter, crate::refpages::params(lang, &d.signature).len(), d.name.clone())).collect();
                out.insert((interface.clone(), member.clone()), all);
            }
        }
        out
    }

    /// The interfaces a language has members of.
    pub fn interfaces(&self, lang: Lang) -> Vec<&str> {
        self.members.keys().filter(|(l, _)| *l == lang).map(|(_, i)| i.as_str()).collect()
    }

    fn add(&mut self, lang: Lang, interface: &str, member: &str, declaration: Declaration) {
        let list = self.members.entry((lang, interface.to_string())).or_default().entry(member.to_string()).or_default();
        if !list.iter().any(|d| d.signature == declaration.signature) {
            list.push(declaration);
        }
    }

    /// Notes that `name` is the awaitable form of the member called the same without `suffix`. In every binding it
    /// stands after that member.
    fn awaitable_form(&mut self, lang: Lang, interface: &str, name: &str, suffix: &str) {
        let Some(plain) = name.strip_suffix(suffix) else { return };
        let member = self.members(lang, interface).and_then(|m| m.iter().find(|(_, d)| d[0].name == plain)).map(|(web, _)| web.clone());
        if let Some(member) = member {
            self.awaitable.insert((lang, interface.to_string(), member), name.to_string());
        }
    }

    // --- Rust: `/// \`Element.DOMString? getAttribute(...)\`` above a `pub fn`, `fn` (in a trait) or `pub const`.
    fn rust(&mut self, text: &str, module: &str) {
        let lines: Vec<&str> = text.lines().collect();
        let mut home = String::new();
        for (i, line) in lines.iter().enumerate() {
            if let Some(rest) = line.strip_prefix("pub trait ") {
                home = rest.trim_end_matches([' ', '{']).to_string();
            } else if line.starts_with("impl ") {
                // The methods of `impl DocumentHtml for Document` repeat the trait's.
                home = if line.contains(" for ") { "impl of a trait".into() } else { String::new() };
            }
            let Some((interface, member, setter)) = line.trim().strip_prefix("/// `").and_then(|t| t.strip_suffix('`')).and_then(web_name) else { continue };
            if home.contains(' ') {
                continue;
            }
            // A sentence on when it fails may stand between.
            let Some(next) = lines[i + 1..].iter().map(|l| l.trim()).find(|l| !l.starts_with("///")) else { continue };
            let Some(rest) = next.strip_prefix("pub ").or(Some(next)).filter(|r| r.starts_with("fn ") || r.starts_with("const ")) else { continue };
            let signature = rest.trim_end_matches([' ', '{', ';']).to_string();
            let name = signature.split([' ', '(', ':']).nth(1).unwrap_or_default().to_string();
            let home = if home.is_empty() { String::new() } else { format!("margen::{module}::{home}") };
            self.add(Lang::Rust, &interface, &member, Declaration { name, signature, home, setter });
        }
    }

    // --- C: `/* Element.DOMString? getAttribute(...); ... */` above a `MARGEN_API` prototype, and constants as macros.
    fn c(&mut self, text: &str) {
        let mut current = None;
        for line in text.lines() {
            if let Some(rest) = line.strip_prefix("#define ") {
                if let Some((definition, web)) = rest.split_once(" /* ").and_then(|(d, c)| Some((d, c.strip_suffix(" */")?))) {
                    if let Some((interface, member, _)) = web_name(web) {
                        let name = definition.split(' ').next().unwrap_or_default().to_string();
                        self.add(Lang::C, &interface, &member, Declaration { signature: name.clone(), name, home: String::new(), setter: false });
                    }
                }
            } else if let Some(rest) = line.strip_prefix("/* ") {
                current = web_name(rest);
            } else if let Some(rest) = line.strip_prefix("MARGEN_API ") {
                if let Some((interface, member, setter)) = current.take() {
                    let signature = rest.split(");").next().unwrap_or(rest).to_string() + ")";
                    let name = signature.split('(').next().unwrap_or_default().rsplit([' ', '*']).next().unwrap_or_default().to_string();
                    self.add(Lang::C, &interface, &member, Declaration { name, signature: without_comments(&signature), home: String::new(), setter });
                }
            }
        }
    }

    // --- C++: `// Element.DOMString? getAttribute(...)` above the declaration.
    fn cpp(&mut self, text: &str) {
        let lines: Vec<&str> = text.lines().map(str::trim).collect();
        for (i, line) in lines.iter().enumerate() {
            let Some((interface, member, setter)) = line.strip_prefix("// ").and_then(web_name) else { continue };
            let Some(next) = lines.get(i + 1).filter(|l| l.contains('(') || l.contains(" constexpr ")) else { continue };
            let signature = next.split(['{', ';']).next().unwrap_or(next).trim().to_string();
            let before = signature.split(['(', '=']).next().unwrap_or_default().trim_end();
            let name = before.rsplit(' ').next().unwrap_or_default().to_string();
            let signature = signature.trim_start_matches("static constexpr ").trim_end_matches(" const").replace(" & ", "& ");
            self.add(Lang::Cpp, &interface, &member, Declaration { name, signature, home: String::new(), setter });
        }
    }

    // --- Python: the stub file. The declaration is the docstring's first line, in a class named after the interface.
    fn python(&mut self, text: &str) {
        let lines: Vec<&str> = text.lines().collect();
        let mut class = String::new();
        for (i, line) in lines.iter().enumerate() {
            if let Some(rest) = line.strip_prefix("class ") {
                class = rest.split(['(', ':']).next().unwrap_or_default().to_string();
                continue;
            }
            let Some(line) = line.strip_prefix("    ").filter(|l| !l.starts_with(' ')) else { continue };
            // `ELEMENT_NODE: Final = 1`
            if let Some((name, value)) = line.split_once(": Final = ") {
                self.add(Lang::Python, &class, name, Declaration { name: name.into(), signature: format!("{class}.{name} = {value}"), home: String::new(), setter: false });
                continue;
            }
            // `append_child_async` is `append_child` for asyncio, and has no declaration.
            if let Some(name) = line.strip_prefix("async def ").and_then(|r| r.split('(').next()) {
                self.awaitable_form(Lang::Python, &class, name, "_async");
                continue;
            }
            let Some(head) = line.strip_prefix("def ") else { continue };
            let head = python_types(head.split("  # ").next().unwrap_or(head).trim_end_matches(" ...").trim_end_matches(':'), &class);
            let name = head.split('(').next().unwrap_or_default().to_string();
            let decorator = i.checked_sub(1).map(|n| lines[n].trim()).unwrap_or_default();
            if let Some(property) = decorator.strip_prefix('@').and_then(|d| d.strip_suffix(".setter")) {
                // A setter says nothing its getter does not.
                let web = self.members(Lang::Python, &class).and_then(|m| m.iter().find(|(_, d)| d[0].name == property)).map(|(web, _)| web.clone());
                if let Some(web) = web {
                    self.add(Lang::Python, &class, &web, Declaration { name, signature: String::new(), home: String::new(), setter: true });
                }
                continue;
            }
            let Some(declaration) = lines.get(i + 1).and_then(|l| l.trim().strip_prefix("\"\"\"`")).and_then(|t| t.split('`').next()).filter(|d| d.contains(['(', ' '])) else { continue };
            let Some((_, member, _)) = web_name(&format!("{class}.{declaration}")) else { continue };
            let without_self = |head: &str| head.replacen("(self, ", "(", 1).replacen("(self)", "()", 1);
            let (name, signature) = match decorator {
                "@property" => (name.clone(), format!("{name}: {}", head.rsplit(" -> ").next().unwrap_or_default())),
                "@staticmethod" => (name, format!("{class}.{head}")),
                _ if name == "__init__" => (class.clone(), without_self(&head).replacen("__init__", &class, 1).trim_end_matches(" -> None").to_string()),
                _ => (name, without_self(&head)),
            };
            self.add(Lang::Python, &class, &member, Declaration { name, signature, home: String::new(), setter: false });
        }
    }

    // --- The types that only signatures name: sets of settings with their fields, and in C the types of functions.
    fn type_declarations(&mut self, lang: Lang, text: &str) {
        let mut open: Option<String> = None;
        for line in text.lines() {
            if let Some((name, declaration)) = line.strip_prefix("typedef ").filter(|_| lang == Lang::C).and_then(|r| Some((r.split_once("(*")?.1.split_once(')')?.0, line))) {
                self.callbacks.insert(name.to_string(), declaration.trim_end_matches(';').to_string());
                continue;
            }
            let starts = match lang {
                Lang::Rust => line.strip_prefix("pub struct ").and_then(|r| r.strip_suffix(" {")),
                Lang::C | Lang::Cpp => line.strip_prefix("struct ").and_then(|r| r.strip_suffix(" {")),
                Lang::Python => line.strip_prefix("class ").and_then(|r| r.split_once("(TypedDict")).map(|(name, _)| name),
                Lang::Bun => line.strip_prefix("export interface ").and_then(|r| r.split([' ', '{']).next()),
            };
            if let Some(name) = starts {
                open = Some(name.to_string());
                continue;
            }
            let Some(name) = open.clone() else { continue };
            let t = line.trim();
            // What follows the fields: the end of the type, or its first method.
            if t.starts_with('}') || line.starts_with("class ") || t.contains('(') && matches!(lang, Lang::Rust | Lang::Cpp) && !t.starts_with("///") {
                open = None;
                continue;
            }
            let field = match lang {
                Lang::Rust => t.strip_prefix("pub ").and_then(|r| r.split_once(':')).map(|(n, _)| n),
                Lang::Python => t.split_once(": ").map(|(n, _)| n).filter(|n| line.starts_with("    ") && n.chars().all(|c| c.is_ascii_lowercase() || c == '_')),
                Lang::Bun => t.split_once(": ").map(|(n, _)| n.trim_end_matches('?')),
                Lang::C | Lang::Cpp => t.split([';', '=', '{']).next().filter(|_| t.contains(';')).map(str::trim_end).and_then(|t| t.rsplit([' ', '*']).next()),
            };
            // `struct_size` and `has_passive` belong to how C passes the others.
            if let Some(field) = field.filter(|f| *f != "struct_size" && !f.starts_with("has_")) {
                self.fields.entry((lang, name)).or_default().push(field.to_string());
            }
        }
    }

    // --- Bun: the TypeScript declarations. The comment above a member quotes its declaration.
    fn typescript(&mut self, text: &str) {
        let mut class = String::new();
        let mut declaration: Option<&str> = None;
        for line in text.lines() {
            if let Some(rest) = line.strip_prefix("export class ") {
                class = rest.split([' ', '{']).next().unwrap_or_default().to_string();
                declaration = None;
                continue;
            }
            let Some(line) = line.strip_prefix("  ").filter(|l| !l.starts_with(' ') && !class.is_empty()) else {
                if line == "}" {
                    class.clear();
                }
                continue;
            };
            if let Some(comment) = line.strip_prefix("/** ") {
                // "`object` as this interface" quotes no declaration.
                declaration = comment.strip_prefix('`').and_then(|t| t.split('`').next()).filter(|d| d.contains(['(', ' ']));
                continue;
            }
            let line = line.trim_end_matches(';');
            // `static readonly ELEMENT_NODE: 1`; a constant is there once more on the objects themselves.
            if let Some((name, value)) = line.strip_prefix("static readonly ").and_then(|r| r.split_once(": ")) {
                self.add(Lang::Bun, &class, name, Declaration { name: name.into(), signature: format!("{class}.{name} = {value}"), home: String::new(), setter: false });
                continue;
            }
            let (head, is_static) = line.strip_prefix("static ").map_or((line, false), |l| (l, true));
            let name = head.trim_start_matches("readonly ").trim_start_matches("get ").trim_start_matches("set ").split(['(', ':', '<', '?']).next().unwrap_or_default().to_string();
            if name.ends_with("Async") && head.contains('(') {
                self.awaitable_form(Lang::Bun, &class, &name, "Async");
                continue;
            }
            let Some(quoted) = declaration else { continue };
            let Some((_, member, _)) = web_name(&format!("{class}.{quoted}")) else { continue };
            let mut add = |name: String, signature: String, setter: bool| self.add(Lang::Bun, &class, &member, Declaration { name, signature, home: String::new(), setter });
            if head.starts_with("set ") {
                add(name, String::new(), true);
            } else if let Some(property) = head.strip_prefix("get ") {
                add(name, property.replacen("()", "", 1), false);
            } else if let Some(property) = head.strip_prefix("readonly ") {
                add(name, property.to_string(), false);
            } else if name == "constructor" {
                add(class.clone(), head.replacen("constructor", &format!("new {class}"), 1), false);
            } else if head[name.len()..].starts_with(':') {
                add(name.clone(), head.to_string(), false);
                add(name, String::new(), true);
            } else if head.contains('(') {
                add(name, if is_static { format!("{class}.{head}") } else { head.to_string() }, false);
            }
        }
    }

    // --- What only Margen has: written by hand, so it is looked for by name, in `text` (the sources without comments).
    fn margen_only(&mut self, lang: Lang, api: &Api, sources: &[(String, String)]) {
        for iface in api.interfaces.values().filter(|i| i.margen_only) {
            if sources.iter().any(|(_, text)| type_body(lang, text, &iface.name).is_some()) {
                self.types.insert((lang, iface.name.clone()));
            }
            for m in &iface.members {
                if self.has(lang, &iface.name, &m.name) {
                    continue;
                }
                let Some(declaration) = declared(lang, sources, iface, m) else { continue };
                if m.kind == MemberKind::Constructor && iface.parent.as_deref() == Some("Engine") {
                    self.engines.insert((lang, iface.name.clone()), declaration);
                } else {
                    self.add(lang, &iface.name, &m.name, declaration);
                }
            }
        }
        // Only what a member takes itself. The types that a hook sees are written in each language's own way.
        let takes = api.interfaces.values().filter(|i| i.margen_only).flat_map(|i| &i.members).flat_map(|m| &m.functions).flat_map(|f| &f.params);
        let dictionaries: BTreeSet<&str> = takes.filter_map(|p| if let Ty::Dictionary(name) = p.ty.inner() { Some(name.as_str()) } else { None }).collect();
        for dictionary in dictionaries {
            let fields = api.dictionary_fields(dictionary);
            let Some(body) = sources.iter().find_map(|(_, text)| settings_body(lang, api, text, dictionary)) else { continue };
            let missing: Vec<String> = fields.into_iter().map(|(name, ..)| name).filter(|name| !has_word(body, &setting_name(lang, name))).collect();
            self.missing_settings.insert((lang, dictionary.to_string()), missing);
        }
    }

    /// Adds the members that a language has in another form, and refuses a line of the list that is not true.
    fn exceptions(&mut self, list: &[Exception], api: &Api, read: impl Fn(&str) -> Result<String, String>) -> Result<(), String> {
        for e in list {
            let what = format!("EXCEPTIONS in surface.rs: {}.{} in {}", e.interface, e.member, e.lang.title());
            if !api.interfaces.get(e.interface).is_some_and(|i| i.margen_only && i.members.iter().any(|m| m.name == e.member)) {
                return Err(format!("{what}: docs/reference/margen.idl has no such member"));
            }
            if let Some(regular) = self.built(e.lang, e.interface, e.member) {
                return Err(format!("{what}: the binding declares it under its regular name now ({}), so this line must go", regular.name));
            }
            if !read(e.path)?.contains(e.text) {
                return Err(format!("{what}: {} no longer has {:?}. If the member is gone, remove this line; if it moved, correct it", e.path, e.text));
            }
            let declaration = Declaration { name: e.name.into(), signature: e.signature.into(), home: String::new(), setter: false };
            if api.interfaces[e.interface].parent.as_deref() == Some("Engine") {
                self.engines.insert((e.lang, e.interface.to_string()), declaration);
            } else {
                self.add(e.lang, e.interface, e.member, declaration);
            }
        }
        Ok(())
    }

    // --- Window: its members are looked for by name, with the signatures that the reference shows.
    fn window(&mut self, lang: Lang, text: &str, members: &[&str]) {
        let constructor = match lang {
            Lang::Rust => text.contains("pub fn new(init: WindowInit)").then_some(("Window::new", "fn new(init: WindowInit) -> Result<Window, DomException>")),
            Lang::C => text.contains("margen_window_new(").then_some(("margen_window_new", "margen_status margen_window_new(const margen_window_init* init, margen_window** result)")),
            Lang::Cpp => text.contains("explicit Window(const WindowInit& init").then_some(("Window", "Window(const WindowInit& init = {})")),
            Lang::Python => text.contains("engines: Iterable[Engine] = ()").then_some((
                "Window",
                "Window(html=None, content_type=None, base_url=None, width=1280, height=720, device_pixel_ratio=1.0, media_type=None, color_scheme=None, engines=())",
            )),
            Lang::Bun => text.contains("constructor(init?: WindowInit)").then_some(("Window", "new Window({ html, contentType, baseURL, width, height, devicePixelRatio, mediaType, colorScheme, engines })")),
        };
        if let Some((name, signature)) = constructor {
            self.add(lang, "Window", "constructor", Declaration { name: name.into(), signature: signature.into(), home: String::new(), setter: false });
        }
        // Only the window's own members: another type of the same source may have a `key`, too. C has them all in one header.
        let text = match lang {
            Lang::Rust => block(text, &["impl Window {".to_string()], "}"),
            Lang::C => Some(text),
            _ => type_body(lang, text, "Window"),
        }
        .unwrap_or_default();
        for web in members {
            let snake = naming::snake(web);
            let found = text.lines().map(str::trim).find_map(|line| {
                let (name, signature) = match lang {
                    Lang::Rust => (snake.to_string(), line.strip_prefix("pub ").filter(|l| l.starts_with(&format!("fn {snake}(")) || l.starts_with(&format!("fn {snake}<")))?.trim_end_matches([' ', '{']).to_string()),
                    Lang::C => {
                        let name = format!("margen_window_{snake}");
                        let line = line.strip_prefix("MARGEN_API ").filter(|l| l.contains(&format!("{name}(")))?;
                        // The declaration of a function with many parameters goes on to the next line.
                        let rest = &text[text.find(line)?..];
                        (name, rest[..rest.find(");")? + 1].split_whitespace().collect::<Vec<_>>().join(" ").replace("struct ", ""))
                    }
                    Lang::Cpp => {
                        let head = line.split(" const").next().filter(|_| line.contains(&format!(" {snake}(")) && line.contains(" const"))?;
                        let whole = line.contains("std::optional<std::string_view> pseudo_element") || line.contains(") const -> ");
                        (snake.to_string(), if whole { line.replace(") const", ")") } else { head.to_string() })
                    }
                    Lang::Python => match line.strip_prefix(&format!("def {snake}(self"))?.split_once(") -> ")? {
                        ("", "None:") => (snake.to_string(), format!("{snake}() -> None")),
                        ("", ty) => (snake.to_string(), format!("{snake}: {}", ty.trim_end_matches(':'))),
                        (arguments, ty) => (snake.to_string(), format!("{snake}({}) -> {}", arguments.trim_start_matches(", "), ty.trim_end_matches(':'))),
                    },
                    Lang::Bun => {
                        let line = line.trim_start_matches("readonly ").strip_suffix(';').filter(|l| l.starts_with(&format!("{web}(")) || l.starts_with(&format!("{web}: ")))?;
                        (web.to_string(), line.to_string())
                    }
                };
                Some((name, signature))
            });
            if let Some((name, signature)) = found {
                self.add(lang, "Window", web, Declaration { name, signature, home: String::new(), setter: false });
            }
        }
        for name in ["batch_async", "loaded_async"] {
            if lang == Lang::Python && text.contains(&format!("async def {name}(")) {
                self.awaitable_form(lang, "Window", name, "_async");
            }
        }
    }
}

/// The hand-written sources of a language's package, by path, without their comments.
fn handwritten(root: &Path, lang: Lang) -> Result<Vec<(String, String)>, String> {
    let (dirs, extension): (&[&str], &str) = match lang {
        Lang::Rust => (&["crates/margen/src", "crates/loader/src"], ".rs"),
        Lang::C => (&["crates/margen/include/margen", "crates/loader/include/margen", "crates/boxlayout/webapi/margen", "crates/internal/margen-abi/include/margen"], ".h"),
        Lang::Cpp => (&["crates/margen/include/margen", "crates/loader/include/margen"], ".hpp"),
        Lang::Python => (&["bindings/python/src/margen"], ".py"),
        Lang::Bun => (&["bindings/js/lib"], ".d.ts"),
    };
    let mut out = Vec::new();
    for dir in dirs {
        // The tests' fixture leaves some out.
        let Ok(entries) = std::fs::read_dir(root.join(dir)) else { continue };
        for path in entries.flatten().map(|e| e.path()) {
            let name = path.file_name().unwrap_or_default().to_string_lossy().into_owned();
            // margen-bindgen writes these, from the WebIDL of the web alone.
            if !name.ends_with(extension) || matches!(name.as_str(), "web.py" | "web.d.ts") {
                continue;
            }
            let text = std::fs::read_to_string(&path).map_err(|e| format!("cannot read {}: {e}", path.display()))?;
            out.push((name, uncommented(lang, &text)));
        }
    }
    out.sort();
    Ok(out)
}

/// A source without its comments (and Python's docstrings), so that only declarations are left to find. A `//` or `#`
/// inside a string ends the line too early, which hides no declaration.
fn uncommented(lang: Lang, text: &str) -> String {
    let (open, close, line) = if lang == Lang::Python { ("\"\"\"", "\"\"\"", "#") } else { ("/*", "*/", "//") };
    let mut out = String::new();
    let mut rest = text;
    while let Some(at) = rest.find(open).into_iter().chain(rest.find(line)).min() {
        out.push_str(&rest[..at]);
        rest = if rest[at..].starts_with(open) { rest[at + open.len()..].split_once(close).map_or("", |(_, after)| after) } else { &rest[at + rest[at..].find('\n').unwrap_or(rest.len() - at)..] };
    }
    out + rest
}

/// Whether `text` has `word` as a whole name.
fn has_word(text: &str, word: &str) -> bool {
    let in_name = |c: char| c.is_alphanumeric() || c == '_';
    text.match_indices(word).any(|(at, _)| !text[..at].ends_with(in_name) && !text[at + word.len()..].starts_with(in_name))
}

/// The text from the line that starts with one of `heads` to the first line that starts with `end`.
fn block<'a>(text: &'a str, heads: &[String], end: &str) -> Option<&'a str> {
    let start = heads.iter().find_map(|head| if text.starts_with(head.as_str()) { Some(0) } else { text.find(&format!("\n{head}")).map(|at| at + 1) })?;
    let first = text[start..].find('\n').map_or(text.len(), |at| start + at);
    // `export class Style extends Engine {}` ends where it begins.
    if text[start..first].trim_end().ends_with(['}', ';']) {
        return Some(&text[start..first]);
    }
    let last = text[first..].find(&format!("\n{end}")).map_or(text.len(), |at| first + at);
    Some(&text[start..last])
}

/// The declaration of the type that a language gives an interface of `margen.idl`, up to its private part.
fn type_body<'a>(lang: Lang, text: &'a str, name: &str) -> Option<&'a str> {
    let heads = |all: &[&str]| all.iter().map(|h| h.replace('@', name)).collect::<Vec<_>>();
    match lang {
        Lang::Rust => block(text, &heads(&["pub enum @ {", "pub struct @ {", "pub struct @(", "pub struct @;"]), "}"),
        Lang::C => text.lines().find(|l| l.starts_with("typedef ") && l.ends_with(&format!(" {};", abi::handle(name)))),
        Lang::Cpp => block(text, &heads(&["class @ {", "class @ :"]), "};").map(|body| body.split("\nprivate:").next().unwrap_or(body)),
        // A class ends where the next line begins without an indentation.
        Lang::Python => {
            let start = heads(&["class @:", "class @("]).iter().find_map(|head| text.match_indices(head.as_str()).map(|(at, _)| at).find(|at| *at == 0 || text[..*at].ends_with('\n')))?;
            let end = text[start..].match_indices('\n').map(|(at, _)| start + at).find(|at| text[at + 1..].starts_with(|c: char| !c.is_whitespace()));
            Some(&text[start..end.unwrap_or(text.len())])
        }
        Lang::Bun => block(text, &heads(&["export class @ ", "export abstract class @ "]), "}"),
    }
}

/// Where a language lists the settings of a dictionary of `margen.idl`: in a type of the same name, and in Python as
/// arguments of the constructor that takes it.
fn settings_body<'a>(lang: Lang, api: &Api, text: &'a str, dictionary: &str) -> Option<&'a str> {
    match lang {
        Lang::Rust => block(text, &[format!("pub struct {dictionary} {{")], "}"),
        Lang::C => block(text, &[format!("typedef struct {} {{", abi::dict(dictionary))], "}"),
        Lang::Cpp => block(text, &[format!("struct {dictionary} {{")], "};"),
        Lang::Bun => block(text, &[format!("export interface {dictionary} {{")], "}"),
        Lang::Python => {
            let takes = |m: &Member| m.kind == MemberKind::Constructor && m.functions.iter().flat_map(|f| &f.params).any(|p| matches!(p.ty.inner(), Ty::Dictionary(d) if d == dictionary));
            let class = api.interfaces.values().find(|i| i.margen_only && i.members.iter().any(takes))?;
            type_body(lang, text, &class.name)?.split_once("def __init__(").map(|(_, rest)| &rest[..rest.find(") ->").into_iter().chain(rest.find("):")).min().unwrap_or(rest.len())])
        }
    }
}

/// A setting's name in a language.
pub fn setting_name(lang: Lang, web: &str) -> String {
    if lang == Lang::Bun { web.to_string() } else { naming::snake(web) }
}

/// The declaration of a member of `margen.idl` under the name that a language's rules give it, if the language has it.
fn declared(lang: Lang, sources: &[(String, String)], iface: &Interface, m: &Member) -> Option<Declaration> {
    let name = lang::member_name(lang, iface, m);
    let declaration = |name: &str, line: &str| {
        let signature = line.trim().trim_start_matches("MARGEN_API ").trim_start_matches("pub ").trim_start_matches("export ").trim_end_matches([' ', '{', ';', ':']).to_string();
        Declaration { name: name.to_string(), signature, home: String::new(), setter: false }
    };
    let called = |line: &str, name: &str| line.match_indices(name).any(|(at, _)| line[at + name.len()..].starts_with(['(', '<']) && !line[..at].ends_with(|c: char| c.is_alphanumeric() || c == '_'));
    if lang == Lang::C {
        let name = &m.functions.first()?.c_name;
        return sources.iter().flat_map(|(_, text)| text.lines()).find(|l| l.starts_with("MARGEN_API ") && called(l, name)).map(|l| declaration(name, l));
    }
    if iface.kind == IfaceKind::Namespace {
        // A module of the package: a file of its own, or in C++ a namespace.
        let file = |extension: &str| sources.iter().find(|(path, _)| *path == format!("{}{extension}", iface.name)).map(|(_, text)| text.as_str());
        let exported = |line: &&str| ["from ", "export {", "  "].iter().any(|start| line.starts_with(start)) && has_word(line, &name);
        let line = match lang {
            Lang::Rust => {
                let own = file(".rs").and_then(|text| text.lines().find(|l| l.starts_with("pub fn ") && called(l, &name)));
                own.or_else(|| sources.iter().flat_map(|(_, text)| text.lines()).find(|l| l.starts_with(&format!("pub use {}::", iface.name)) && has_word(l, &name)))
            }
            Lang::Cpp => sources.iter().find_map(|(_, text)| block(text, &[format!("namespace {} {{", iface.name)], "}"))?.lines().find(|l| called(l, &name)),
            Lang::Python => file(".py")?.lines().find(|l| l.starts_with(&format!("def {name}(")) || exported(l)),
            Lang::Bun => file(".d.ts")?.lines().find(|l| l.starts_with(&format!("export function {name}(")) || exported(l)),
            Lang::C => unreachable!("C has no modules"),
        };
        return line.map(|l| declaration(&name, l));
    }
    if m.kind == MemberKind::Constructor {
        let class = |text| type_body(lang, text, &iface.name).filter(|body| !body.starts_with("export abstract "));
        let line = sources.iter().find_map(|(_, text)| match lang {
            Lang::Rust => block(text, &[format!("impl {} {{", iface.name)], "}")?.lines().find(|l| l.starts_with("    pub fn new(")),
            Lang::Cpp => class(text)?.lines().skip(1).find(|l| l.trim().trim_start_matches("explicit ").starts_with(&format!("{}(", iface.name))),
            _ => class(text)?.lines().next(),
        })?;
        return Some(match lang {
            Lang::Rust => declaration(&format!("{}::new", iface.name), line),
            Lang::Python => declaration(&iface.name, &format!("{}()", iface.name)),
            Lang::Bun => declaration(&iface.name, &format!("new {}()", iface.name)),
            _ => declaration(&iface.name, line),
        });
    }
    let line = sources.iter().find_map(|(_, text)| match lang {
        Lang::Rust => block(text, &[format!("impl {} {{", iface.name)], "}")?.lines().find(|l| l.starts_with("    pub fn ") && called(l, &name)),
        // A member stands at the first indentation; deeper ones are calls in its body.
        Lang::Cpp => type_body(lang, text, &iface.name)?.lines().find(|l| l.starts_with("    ") && !l.starts_with("     ") && called(l, &name)),
        Lang::Python => type_body(lang, text, &iface.name)?.lines().find(|l| l.starts_with(&format!("    def {name}("))),
        _ => type_body(lang, text, &iface.name)?.lines().find(|l| l.strip_prefix("  ").map(|l| l.trim_start_matches("readonly ").trim_start_matches("get ")).and_then(|l| l.strip_prefix(name.as_str())).is_some_and(|rest| rest.starts_with(['(', ':', '?']))),
    })?;
    Some(declaration(&name, line))
}

/// The interface and member a WebIDL declaration such as `Element.DOMString? getAttribute(DOMString qualifiedName)`
/// names, and whether it is an attribute's setter.
fn web_name(text: &str) -> Option<(String, String, bool)> {
    let text = text.trim();
    let (interface, declaration) = text.split_once('.')?;
    if interface.is_empty() || !interface.chars().all(|c| c.is_ascii_alphanumeric()) || !interface.starts_with(|c: char| c.is_ascii_uppercase()) {
        return None;
    }
    let setter = declaration.contains("(setter)");
    let mut declaration = declaration.trim();
    // Extended attributes: `[CEReactions, Reflect]`.
    if declaration.starts_with('[') {
        declaration = declaration.split_once("] ")?.1;
    }
    let ident = |s: &str| s.chars().rev().take_while(|c| c.is_ascii_alphanumeric() || *c == '_').collect::<Vec<_>>().into_iter().rev().collect::<String>();
    let member = if declaration.starts_with("attribute ") || declaration.contains(" attribute ") {
        ident(declaration.split(';').next()?.trim_end())
    } else if let Some(open) = declaration.char_indices().find(|(i, c)| *c == '(' && *i > 0 && !ident(&declaration[..*i]).is_empty()) {
        ident(&declaration[..open.0])
    } else {
        ident(declaration.trim_end_matches(['`', '.']))
    };
    (!member.is_empty()).then(|| (interface.to_string(), member, setter))
}

/// A C declaration without its `/* optional, default: ... */` notes.
fn without_comments(signature: &str) -> String {
    let mut out = String::new();
    let mut rest = signature;
    while let Some((before, after)) = rest.split_once(" /*") {
        out.push_str(before);
        rest = after.split_once("*/").map_or("", |(_, r)| r);
    }
    out + rest
}

/// The type hints of the stub file as a reader would write them in a program.
fn python_types(signature: &str, class: &str) -> String {
    signature.replace("builtins.", "").replace("Self", class)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_declaration_names_its_member() {
        let name = |t: &str| web_name(t).map(|(i, m, s)| format!("{i}.{m}{}", if s { "=" } else { "" }));
        assert_eq!(name("Element.DOMString? getAttribute(DOMString qualifiedName)").as_deref(), Some("Element.getAttribute"));
        assert_eq!(name("Element.attribute (TrustedHTML or DOMString) innerHTML; (setter)").as_deref(), Some("Element.innerHTML="));
        assert_eq!(name("Element.[CEReactions, Reflect] attribute DOMString id").as_deref(), Some("Element.id"));
        assert_eq!(name("Range.constructor()").as_deref(), Some("Range.constructor"));
        assert_eq!(name("Node.ELEMENT_NODE").as_deref(), Some("Node.ELEMENT_NODE"));
        assert_eq!(name("a sentence about it"), None);
    }

    fn signatures(s: &Surface, lang: Lang, interface: &str, member: &str) -> Vec<String> {
        s.declarations(lang, interface, member).unwrap_or_default().iter().map(|d| format!("{}{}", d.signature, if d.setter { "=" } else { "" })).collect()
    }

    #[test]
    fn a_python_stub_gives_every_kind_of_member() {
        let mut s = Surface::default();
        s.python(include_str!("../tests/fixture/checkout/bindings/python/src/margen/web.pyi"));
        s.python("class Node(EventTarget):\n    \"\"\"`Node`\"\"\"\n    ELEMENT_NODE: Final = 1\n");
        let of = |interface: &str, member: &str| signatures(&s, Lang::Python, interface, member);
        assert_eq!(of("Node", "ELEMENT_NODE"), ["Node.ELEMENT_NODE = 1"]);
        assert!(of("Element", "downcast").is_empty(), "the web has no such member, so the guides explain it");
        assert_eq!(of("Element", "id"), ["id: str", "="]);
        assert_eq!(of("DOMTokenList", "add"), ["add(*tokens: str) -> None"]);
        assert_eq!(s.awaitable(Lang::Python, "Element", "getAttribute"), Some("get_attribute_async"));
    }

    #[test]
    fn a_typescript_declaration_gives_every_kind_of_member() {
        let mut s = Surface::default();
        s.typescript("export class A extends B {\n  static readonly ONE: 1;\n  readonly ONE: 1;\n  /** `object` as this interface, or null if it is not one. */\n  static downcast(object: B): A | null;\n  /** `constructor(DOMString type)` */\n  constructor(type: string);\n  /** `attribute DOMString id; (getter)` */\n  id: string;\n  /** `attribute T list; (getter)` */\n  get list(): T;\n  set list(value: string);\n  /** `static A any(sequence<A> all)` */\n  static any(all: Iterable<A>): A;\n  anyAsync(all: Iterable<A>): Promise<A>;\n  /** Whether `other` is the same. */\n  equals(other: unknown): boolean;\n}\n");
        let of = |member: &str| signatures(&s, Lang::Bun, "A", member);
        assert_eq!(of("ONE"), ["A.ONE = 1"]);
        assert!(of("downcast").is_empty(), "the web has no such member, so the guides explain it");
        assert_eq!(of("constructor"), ["new A(type: string)"]);
        assert_eq!(of("id"), ["id: string", "="]);
        assert_eq!(of("list"), ["list: T", "="]);
        assert_eq!(of("any"), ["A.any(all: Iterable<A>): A"]);
        assert_eq!(s.awaitable(Lang::Bun, "A", "any"), Some("anyAsync"));
        assert!(of("equals").is_empty() && of("other").is_empty());
    }

    /// The bindings and the API of `tests/fixture`.
    fn fixture() -> crate::Docs {
        let dir = Path::new(env!("CARGO_MANIFEST_DIR"));
        let fixture = dir.join("tests/fixture");
        crate::read(&crate::Inputs {
            webcore: vec![dir.join("../margen-bindgen/tests/webidl")],
            features: dir.join("../margen-wtf/native/config/cmakeconfig.h"),
            reference: fixture.join("reference"),
            site: fixture.join("site"),
            brand: fixture.join("brand"),
            root: fixture.join("checkout"),
        })
        .expect("the fixture is read")
    }

    #[test]
    fn what_a_binding_declares_is_built_and_the_rest_is_planned() {
        let s = fixture().surface;
        let name = |lang, interface: &str, member: &str| s.built(lang, interface, member).map(|d| d.name.clone());
        for lang in Lang::ALL {
            assert!(name(lang, "Window", "document").is_some(), "{lang:?}");
            // The C header and the Rust source name these in a comment only.
            assert_eq!(name(lang, "Window", "advance"), None, "{lang:?}");
            assert!(!s.built_interface(lang, "paintlist"), "{lang:?}");
        }
        assert!(name(Lang::Python, "Window", "batch").is_some() && name(Lang::Bun, "Window", "batch").is_none());
        assert_eq!(name(Lang::C, "Style", "constructor").as_deref(), Some("MARGEN_ENGINE_STYLE"));
        assert_eq!(name(Lang::Python, "Style", "constructor").as_deref(), Some("Style"));
        assert_eq!(name(Lang::Bun, "Layout", "constructor"), None);
        assert_eq!(s.missing_settings(Lang::Rust, "WindowInit"), ["url"]);
        assert_eq!(s.takes_setting(Lang::Python, "WindowInit", "engines"), Some(true));
        assert_eq!(s.takes_setting(Lang::Python, "WindowInit", "url"), Some(false));
        assert_eq!(s.takes_setting(Lang::Bun, "WindowInit", "url"), None, "the fixture's Bun does not declare the type");
    }

    #[test]
    fn a_member_is_found_in_each_language_as_soon_as_it_is_declared() {
        let api = fixture().api;
        let built = |lang: Lang, file: &str, text: &str, interface: &str, member: &str| {
            let mut s = Surface::default();
            s.margen_only(lang, &api, &[(file.to_string(), uncommented(lang, text))]);
            s.built(lang, interface, member).is_some()
        };
        for (lang, file, name, record) in [
            (Lang::Rust, "paintlist.rs", "impl Engine {\n    pub fn name(&self) -> String {\n    }\n}\n", "pub fn record(target: &Window) -> DisplayList {\n}\n"),
            (Lang::C, "window.h", "MARGEN_API margen_string margen_engine_name(margen_engine* self);\n", "MARGEN_API margen_status margen_paintlist_record(margen_window* target);\n"),
            (Lang::Cpp, "margen.hpp", "class Engine {\npublic:\n    std::string name() const;\n};\n", "namespace paintlist {\ninline DisplayList record(const Window& target)\n{\n}\n}\n"),
            (Lang::Python, "paintlist.py", "class Engine:\n    x = 1\n\n    @property\n    def name(self) -> str:\n        pass\n", "def record(target):\n    pass\n"),
            (Lang::Bun, "paintlist.d.ts", "export abstract class Engine {\n  readonly name: string;\n}\n", "export function record(target: Window): DisplayList;\n"),
        ] {
            assert!(built(lang, file, name, "Engine", "name"), "{lang:?}");
            assert!(!built(lang, file, record, "Engine", "name"), "{lang:?}");
            assert!(built(lang, file, record, "paintlist", "record"), "{lang:?}");
            assert!(!built(lang, file, name, "paintlist", "record"), "{lang:?}");
        }
        assert!(!built(Lang::Cpp, "margen.hpp", "class Engine {\npublic:\nprivate:\n    std::string name() const;\n};\n", "Engine", "name"), "a private member is not for programs");
    }

    #[test]
    fn a_member_of_another_type_is_not_the_windows() {
        for (lang, text) in [
            (Lang::Rust, "impl Other {\n    pub fn key(&self) -> bool {\n    }\n}\nimpl Window {\n    pub fn close(&self) {\n    }\n}\n"),
            (Lang::Cpp, "class Other {\npublic:\n    bool key() const;\n};\nclass Window {\npublic:\n    void close() const;\n};\n"),
            (Lang::Python, "class Other:\n    def key(self) -> bool:\n        pass\nclass Window:\n    def close(self) -> None:\n        pass\n"),
            (Lang::Bun, "export class Other {\n  key(): boolean;\n}\nexport class Window {\n  close(): void;\n}\n"),
        ] {
            let mut s = Surface::default();
            s.window(lang, text, &["key", "close"]);
            assert!(!s.has(lang, "Window", "key"), "{}", lang.title());
            assert!(s.has(lang, "Window", "close"), "{}", lang.title());
        }
    }

    #[test]
    fn a_wrong_exception_is_an_error() {
        let api = fixture().api;
        let line = |member: &'static str, text: &'static str| Exception { lang: Lang::C, interface: "Window", member, name: "margen_other", signature: "void margen_other(void)", path: "a.h", text };
        let run = |built: &str, e: Exception| {
            let mut s = Surface::default();
            s.margen_only(Lang::C, &api, &[("window.h".to_string(), built.to_string())]);
            s.exceptions(&[e], &api, |_| Ok("void margen_other(void);".to_string())).map(|()| s.built(Lang::C, "Window", "batch").map(|d| d.name.clone()))
        };
        assert_eq!(run("", line("batch", "margen_other(void)")), Ok(Some("margen_other".into())));
        assert!(run("", line("batch", "margen_gone(void)")).unwrap_err().contains("no longer has"));
        assert!(run("", line("bundle", "margen_other(void)")).unwrap_err().contains("has no such member"));
        // The planned form exists now too.
        let regular = "MARGEN_API margen_status margen_window_batch(margen_window* self, margen_batch_callback callback);";
        assert!(run(regular, line("batch", "margen_other(void)")).unwrap_err().contains("this line must go"));
    }
}
