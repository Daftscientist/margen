//! What each language really has: every member declared in the committed bindings, with its name and signature.
//!
//! The site only shows a member in a language whose binding declares it. So this module reads the bindings themselves (the
//! Rust modules, the C headers, the C++ header, the Python and the JavaScript package), not the WebIDL or the C ABI: a
//! member that exists in C but was never wrapped in Python must not appear in Python's reference. The bindings write the
//! WebIDL declaration of each member next to it, which is what ties a declaration to its web name.
//!
//! The `Window` is written by hand in every language, so its few members are found by name.

use crate::lang::Lang;
use std::collections::BTreeMap;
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

/// What the scripting bindings add to a class that the web does not have. Their descriptions quote no declaration.
const OWN: &[&str] = &["downcast"];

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
}

impl Surface {
    /// Reads the bindings of the checkout at `root`.
    pub fn read(root: &Path) -> Result<Surface, String> {
        let read = |path: &str| std::fs::read_to_string(root.join(path)).map_err(|e| format!("cannot read {path}: {e}"));
        let mut s = Surface::default();
        for (crate_name, module) in [("domtree", "dom"), ("markdom", "html"), ("cssstyle", "cssom")] {
            s.rust(&read(&format!("crates/{crate_name}/webapi/rust/{module}.rs"))?, module);
            s.c(&read(&format!("crates/{crate_name}/webapi/margen/{module}.h"))?);
        }
        s.cpp(&read("crates/margen/webapi/margen/web.hpp")?);
        s.python(&read("bindings/python/src/margen/dom.py")?);
        s.javascript(&read("bindings/js/lib/dom.js")?);
        for (lang, path, name, signature) in LISTENERS {
            if !read(path)?.contains(signature) {
                return Err(format!("{path}: the EventListener's constructor is no longer {signature:?}"));
            }
            let signature = signature.trim_start_matches("explicit ").trim_start_matches("pub ").to_string();
            s.add(*lang, "EventListener", "constructor", Declaration { name: name.to_string(), signature, home: String::new(), setter: false });
        }
        s.window(Lang::Rust, &read("crates/margen/src/lib.rs")?);
        s.window(Lang::C, &read("crates/margen/include/margen/window.h")?);
        s.window(Lang::Cpp, &read("crates/margen/include/margen/margen.hpp")?);
        s.window(Lang::Python, &read("bindings/python/src/margen/window.py")?);
        s.window(Lang::Bun, &read("bindings/js/lib/window.js")?);
        // C runs many calls in one go with a function of the library itself, not of the window.
        let run = "margen_run_on_document_thread";
        let signature = format!("bool {run}(margen_job_fn job, void* context)");
        if read("crates/internal/margen-abi/include/margen/abi.h")?.contains(&signature) {
            s.add(Lang::C, "Window", "batch", Declaration { name: run.into(), signature, home: String::new(), setter: false });
        }
        s.type_declarations(Lang::Rust, &read("crates/domtree/webapi/rust/dom.rs")?);
        s.type_declarations(Lang::Cpp, &read("crates/margen/webapi/margen/web.hpp")?);
        s.type_declarations(Lang::C, &read("crates/domtree/webapi/margen/dom.h")?);
        s.type_declarations(Lang::C, &read("crates/internal/margen-abi/include/margen/abi.h")?);
        s.type_declarations(Lang::Python, &read("bindings/python/src/margen/dom.py")?);
        s.type_declarations(Lang::Bun, &read("bindings/js/lib/dom.js")?);
        for lang in Lang::ALL {
            if !s.has(lang, "Window", "constructor") || !s.has(lang, "Element", "getAttribute") {
                return Err(format!("could not read the {} binding: its declarations are not where surface.rs looks", lang.title()));
            }
        }
        Ok(s)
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
        // The scripting bindings document how an `EventListener` is made by the function it holds, and note next to a
        // wrapper class which interface it is; neither is a member of that name.
        let member = if interface == "EventListener" && member == "handleEvent" && matches!(lang, Lang::Python | Lang::Bun) { "constructor" } else { member };
        if member == interface {
            return;
        }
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
            let Some(next) = lines.get(i + 1).map(|l| l.trim()) else { continue };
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

    // --- Python: the declaration is the docstring's first line, in a class named after the interface.
    fn python(&mut self, text: &str) {
        let lines: Vec<&str> = text.lines().collect();
        let mut class = String::new();
        for (i, line) in lines.iter().enumerate() {
            if let Some(rest) = line.strip_prefix("class ") {
                class = rest.split(['(', ':']).next().unwrap_or_default().to_string();
            }
            // `append_child_async` is `append_child` for asyncio; its docstring does not repeat the declaration.
            if let Some(name) = line.strip_prefix("    async def ").and_then(|r| r.split('(').next()) {
                self.awaitable_form(Lang::Python, &class, name, "_async");
                continue;
            }
            if let Some(rest) = line.strip_prefix("    def ").filter(|r| OWN.contains(&r.split('(').next().unwrap_or_default())) {
                let head = python_types(rest.trim_end_matches(':')).replacen("(cls, ", "(", 1);
                let name = head.split('(').next().unwrap_or_default().to_string();
                self.add(Lang::Python, &class, &name, Declaration { signature: format!("{class}.{head}"), name: name.clone(), home: String::new(), setter: false });
                continue;
            }
            let Some(declaration) = line.trim().strip_prefix("\"\"\"`").and_then(|t| t.split('`').next()) else { continue };
            if !line.starts_with("        ") {
                continue;
            }
            let Some((_, member, _)) = web_name(&format!("{class}.{declaration}")) else { continue };
            let Some(def) = lines[..i].iter().rposition(|l| l.trim_start().starts_with("def ") || l.trim_start().starts_with("async def ")) else { continue };
            if lines[def].trim_start().starts_with("async ") {
                continue;
            }
            let head: String = lines[def..i].iter().map(|l| l.trim()).collect::<Vec<_>>().join(" ");
            let head = python_types(head.trim_start_matches("def ").trim_end_matches(':'));
            let name = head.split('(').next().unwrap_or_default().to_string();
            let decorator = def.checked_sub(1).map(|n| lines[n].trim()).unwrap_or_default();
            let setter = decorator.ends_with(".setter");
            let signature = if decorator == "@property" {
                format!("{name}: {}", head.rsplit(" -> ").next().unwrap_or_default())
            } else if name == "__init__" {
                format!("{class}({}", head.trim_start_matches("__init__(self").trim_start_matches(", ").trim_end_matches(" -> None"))
            } else {
                head.replacen("(self, ", "(", 1).replacen("(self)", "()", 1)
            };
            let name = if name == "__init__" { class.clone() } else { name };
            // A setter says nothing its getter does not.
            let signature = if setter { String::new() } else { signature };
            self.add(Lang::Python, &class, &member, Declaration { name, signature, home: String::new(), setter });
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
                Lang::Python => line.strip_prefix("class ").and_then(|r| r.strip_suffix(':')),
                Lang::Bun => line.trim().strip_prefix("* @typedef {object} "),
            };
            if let Some(name) = starts {
                open = Some(name.to_string());
                continue;
            }
            let Some(name) = open.clone() else { continue };
            let t = line.trim();
            // What follows the fields: the end of the type, or its first method.
            if t.starts_with('}') || t.starts_with("*/") || t.starts_with("def ") || t.starts_with('@') || t.contains('(') && matches!(lang, Lang::Rust | Lang::Cpp) && !t.starts_with("///") {
                open = None;
                continue;
            }
            let field = match lang {
                Lang::Rust => t.strip_prefix("pub ").and_then(|r| r.split_once(':')).map(|(n, _)| n),
                Lang::Python => t.split_once(": ").map(|(n, _)| n).filter(|n| line.starts_with("    ") && n.chars().all(|c| c.is_ascii_lowercase() || c == '_')),
                Lang::Bun => t.strip_prefix("* @property {").and_then(|r| r.split_once("} ")).map(|(_, n)| n.split(' ').next().unwrap_or_default().trim_matches(['[', ']'])),
                Lang::C | Lang::Cpp => t.split([';', '=', '{']).next().filter(|_| t.contains(';')).map(str::trim_end).and_then(|t| t.rsplit([' ', '*']).next()),
            };
            // `struct_size` and `has_passive` belong to how C passes the others.
            if let Some(field) = field.filter(|f| *f != "struct_size" && !f.starts_with("has_")) {
                self.fields.entry((lang, name)).or_default().push(field.to_string());
            }
        }
    }

    // --- JavaScript: the declaration is the JSDoc's first line; the types are its tags.
    fn javascript(&mut self, text: &str) {
        let mut class = String::new();
        let mut doc: Option<Vec<&str>> = None;
        for line in text.lines() {
            let t = line.trim();
            if let Some(rest) = line.strip_prefix("class ") {
                class = rest.split([' ', '{']).next().unwrap_or_default().to_string();
            } else if t.starts_with("/**") {
                doc = Some(vec![t]);
            } else if let Some(d) = doc.as_mut().filter(|_| t.starts_with('*')) {
                d.push(t);
            } else if let Some(d) = doc.take() {
                let declaration = d.iter().find_map(|l| l.split('`').nth(1)).unwrap_or_default();
                // `downcast` has no declaration on the web, so its description quotes none.
                let own = t.strip_prefix("static ").and_then(|r| r.split('(').next()).filter(|n| OWN.contains(n));
                let Some(web) = own.map(|n| (class.clone(), n.to_string(), false)).or_else(|| web_name(&format!("{class}.{declaration}"))) else { continue };
                let tag = |name: &str| d.iter().filter_map(|l| l.strip_prefix("* ")?.strip_prefix(name)?.trim().strip_prefix('{')?.split_once('}')).map(|(t, rest)| (js_type(t), rest.trim())).collect::<Vec<_>>();
                let is_static = t.starts_with("static ");
                let head = t.trim_start_matches("static ").trim_end_matches([' ', '{']);
                if let Some(name) = head.split('(').next().filter(|n| n.ends_with("Async")) {
                    self.awaitable_form(Lang::Bun, &class, name, "Async");
                    continue;
                }
                let (name, signature) = if let Some(property) = head.strip_prefix("get ") {
                    let name = property.trim_end_matches("()").to_string();
                    let ty = tag("@type").first().map(|(t, _)| t.clone()).unwrap_or_default();
                    (name.clone(), format!("{name}: {ty}"))
                } else {
                    let name = head.split('(').next().unwrap_or_default().to_string();
                    let mut params: Vec<String> = tag("@param")
                        .into_iter()
                        .map(|(ty, rest)| {
                            // `type_` is only `type`, which the code itself may not say.
                            let raw = rest.split(' ').next().unwrap_or_default().trim_end_matches('_');
                            match (raw.strip_prefix('['), ty.strip_prefix("...")) {
                                (Some(optional), _) => format!("{}?: {ty}", optional.trim_end_matches(']').split('=').next().unwrap_or_default().trim_end_matches('_')),
                                (None, Some(item)) => format!("...{raw}: {}[]", item.trim_end_matches("[]")),
                                _ => format!("{raw}: {ty}"),
                            }
                        })
                        .collect();
                    // A constructor has no tags: its names are in the code, and their types in the declaration.
                    let taken: Vec<&str> = head.split_once('(').and_then(|(_, r)| r.split(')').next()).unwrap_or_default().split(", ").filter(|p| !p.is_empty()).collect();
                    if params.is_empty() {
                        params = taken.iter().enumerate().map(|(n, name)| constructor_param(&class, declaration, n, name.trim_end_matches('_'))).collect();
                    }
                    let result = match tag("@returns").first() {
                        Some((t, _)) => format!(": {t}"),
                        None if name == "constructor" => String::new(),
                        None => ": void".into(),
                    };
                    let shown = if name == "constructor" { format!("new {class}") } else { name.clone() };
                    (if name == "constructor" { class.clone() } else { name }, format!("{shown}({}){result}", params.join(", ")))
                };
                let signature = if own.is_some() { format!("{class}.{signature}") } else if is_static { format!("static {signature}") } else { signature };
                self.add(Lang::Bun, &class, &web.1, Declaration { name, signature, home: String::new(), setter: web.2 });
            }
        }
        // `set id(value)` follows its getter without a comment.
        let mut class = String::new();
        for line in text.lines() {
            if let Some(rest) = line.strip_prefix("class ") {
                class = rest.split([' ', '{']).next().unwrap_or_default().to_string();
            } else if let Some(name) = line.strip_prefix("  set ").and_then(|r| r.split('(').next()) {
                self.add(Lang::Bun, &class, name, Declaration { name: name.to_string(), signature: String::new(), home: String::new(), setter: true });
            }
        }
    }

    // --- Window: written by hand in every binding, so its members are looked for by name.
    fn window(&mut self, lang: Lang, text: &str) {
        const MEMBERS: &[(&str, &str)] = &[
            ("document", "document"),
            ("innerWidth", "inner_width"),
            ("innerHeight", "inner_height"),
            ("devicePixelRatio", "device_pixel_ratio"),
            ("hasEngine", "has_engine"),
            ("getComputedStyle", "get_computed_style"),
            ("batch", "batch"),
            ("pointer", "pointer"),
        ];
        let constructor = match lang {
            Lang::Rust => text.contains("pub fn new(init: WindowInit)").then_some(("Window::new", "fn new(init: WindowInit) -> Result<Window, DomException>")),
            Lang::C => text.contains("margen_window_new(").then_some(("margen_window_new", "margen_status margen_window_new(const margen_window_init* init, margen_window** result)")),
            Lang::Cpp => text.contains("explicit Window(const WindowInit& init").then_some(("Window", "Window(const WindowInit& init = {})")),
            Lang::Python => text.contains("engines: Iterable[Engine] = ()").then_some((
                "Window",
                "Window(html=None, content_type=None, base_url=None, width=1280, height=720,\n       device_pixel_ratio=1.0, media_type=None, color_scheme=None, engines=())",
            )),
            Lang::Bun => text.contains("class Window").then_some(("Window", "new Window({ html, contentType, baseURL, width, height,\n             devicePixelRatio, mediaType, colorScheme, engines })")),
        };
        if let Some((name, signature)) = constructor {
            self.add(lang, "Window", "constructor", Declaration { name: name.into(), signature: signature.into(), home: String::new(), setter: false });
        }
        for (web, snake) in MEMBERS {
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
                        ("", ty) => (snake.to_string(), format!("{snake}: {}", ty.trim_end_matches(':'))),
                        (arguments, ty) => (snake.to_string(), format!("{snake}({}) -> {}", arguments.trim_start_matches(", "), ty.trim_end_matches(':'))),
                    },
                    Lang::Bun => {
                        line.strip_prefix(&format!("get {web}()"))?;
                        (web.to_string(), format!("{web}: {}", if *web == "document" { "Document" } else { "number" }))
                    }
                };
                Some((name, signature))
            });
            if let Some((name, signature)) = found {
                self.add(lang, "Window", web, Declaration { name, signature, home: String::new(), setter: false });
            }
        }
        if lang == Lang::Python && text.contains("async def batch_async(") {
            self.awaitable_form(lang, "Window", "batch_async", "_async");
        }
    }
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

/// The `n`th argument of a JavaScript constructor, from the WebIDL declaration above it: `eventInitDict?: EventInit`. The
/// declaration leaves out the document that a browser would take from the page, so that argument has its class as type.
fn constructor_param(class: &str, declaration: &str, n: usize, name: &str) -> String {
    let arguments = declaration.split_once('(').and_then(|(_, r)| r.rsplit_once(')')).map(|(a, _)| a).unwrap_or_default();
    let Some(argument) = arguments.split(", ").nth(n).filter(|a| !a.is_empty()) else { return format!("{name}: {class}") };
    let (argument, mark) = argument.strip_prefix("optional ").map_or((argument, ""), |a| (a, "?"));
    let ty = argument.split(" = ").next().unwrap_or(argument).rsplit_once(' ').map_or("", |(t, _)| t);
    format!("{name}{mark}: {}", match ty {
        "DOMString" | "USVString" => "string",
        "double" | "unsigned long" | "long" => "number",
        other => other,
    })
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

/// The type hints as a reader of Python 3.10 or later writes them: `str | None`, and no quotes around class names.
fn python_types(signature: &str) -> String {
    let mut s = signature.replace('"', "");
    while let Some(start) = s.find("Optional[") {
        let open = start + "Optional[".len();
        let mut depth = 1;
        let Some(end) = s[open..].char_indices().find_map(|(i, c)| {
            depth += i32::from(c == '[') - i32::from(c == ']');
            (depth == 0).then_some(open + i)
        }) else { break };
        s = format!("{}{} | None{}", &s[..start], &s[open..end], &s[end + 1..]);
    }
    let words: Vec<String> = s.split_inclusive(|c: char| !c.is_ascii_alphanumeric()).map(|w| {
        let end = w.trim_end_matches(|c: char| !c.is_ascii_alphanumeric()).len();
        either(&w[..end], &[("Bool", "bool"), ("String", "str")]).map_or(w.to_string(), |t| t + &w[end..])
    }).collect();
    words.concat()
}

/// A type as TypeScript writes it: `(event: Event) => void` for `function(Event): void`.
fn js_type(t: &str) -> String {
    let one = |t: &str| match t.strip_prefix("function(").and_then(|r| r.split_once("): ")) {
        Some((argument, result)) => format!("({}: {argument}) => {result}", argument.to_ascii_lowercase()),
        None => either(t, &[("Bool", "boolean"), ("String", "string")]).unwrap_or(t.to_string()),
    };
    t.split('|').map(one).collect::<Vec<_>>().join(" | ")
}

/// `AddEventListenerOptionsOrBool`, a name the bindings give to "one of these", as the types it stands for.
fn either(name: &str, plain: &[(&str, &str)]) -> Option<String> {
    let at = name.match_indices("Or").map(|(at, _)| at).find(|at| *at > 0 && name[..*at].ends_with(|c: char| c.is_ascii_lowercase()) && name[at + 2..].starts_with(|c: char| c.is_ascii_uppercase()))?;
    let say = |t: &str| plain.iter().find(|(n, _)| *n == t).map_or(t.to_string(), |(_, said)| said.to_string());
    Some(format!("{} | {}", say(&name[..at]), say(&name[at + 2..])))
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

    #[test]
    fn a_constructor_says_what_it_takes() {
        let event = "constructor(DOMString type, optional EventInit eventInitDict = {})";
        assert_eq!(constructor_param("Event", event, 0, "type"), "type: string");
        assert_eq!(constructor_param("Event", event, 1, "eventInitDict"), "eventInitDict?: EventInit");
        assert_eq!(constructor_param("Document", "[CallWith=CurrentDocument] constructor()", 0, "document"), "document: Document");
    }

    #[test]
    fn a_javascript_type_reads_as_typescript() {
        assert_eq!(js_type("function(Event): void"), "(event: Event) => void");
        assert_eq!(js_type("AddEventListenerOptionsOrBool"), "AddEventListenerOptions | boolean");
        assert_eq!(js_type("Node|null"), "Node | null");
    }

    #[test]
    fn python_hints_read_as_modern_python() {
        assert_eq!(python_types("f(x: Optional[\"Node\"]) -> Optional[str]"), "f(x: Node | None) -> str | None");
        assert_eq!(python_types("f(o: Optional[AddEventListenerOptionsOrBool] = None)"), "f(o: AddEventListenerOptions | bool | None = None)");
    }
}
