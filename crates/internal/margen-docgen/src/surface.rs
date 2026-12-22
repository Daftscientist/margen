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

/// The members of every language, by interface and web name.
#[derive(Default)]
pub struct Surface {
    members: BTreeMap<(Lang, String), BTreeMap<String, Vec<Declaration>>>,
    /// The form of a member that can be awaited, by language, interface and web name: `append_child_async`.
    awaitable: BTreeMap<(Lang, String, String), String>,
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
                let Some(web) = d.iter().find_map(|l| l.split('`').nth(1)).and_then(|w| web_name(&format!("{class}.{w}"))) else { continue };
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
                    let params: Vec<String> = tag("@param")
                        .into_iter()
                        .map(|(ty, rest)| {
                            let raw = rest.split(' ').next().unwrap_or_default();
                            match (raw.strip_prefix('['), ty.strip_prefix("...")) {
                                (Some(optional), _) => format!("{}?: {ty}", optional.trim_end_matches(']').split('=').next().unwrap_or_default()),
                                (None, Some(item)) => format!("...{raw}: {}[]", item.trim_end_matches("[]")),
                                _ => format!("{raw}: {ty}"),
                            }
                        })
                        .collect();
                    let result = tag("@returns").first().map(|(t, _)| format!(": {t}")).unwrap_or_default();
                    let shown = if name == "constructor" { format!("new {class}") } else { name.clone() };
                    (if name == "constructor" { class.clone() } else { name }, format!("{shown}({}){result}", params.join(", ")))
                };
                let signature = if is_static { format!("static {signature}") } else { signature };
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
    s
}

fn js_type(t: &str) -> String {
    t.split('|').collect::<Vec<_>>().join(" | ")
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
    fn python_hints_read_as_modern_python() {
        assert_eq!(python_types("f(x: Optional[\"Node\"]) -> Optional[str]"), "f(x: Node | None) -> str | None");
    }
}
