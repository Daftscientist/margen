// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The reference's examples as programs that run.
//!
//! Each member's example is written once ([`crate::example`]): in the member's description, in `examples.txt`, or, for an
//! attribute and a call without arguments, here. [`program`] puts all examples of a language into one program, which
//! `docs/site/programs/run.sh` runs on the real engine: every example gets a fresh copy of `pages/reference.html`, the
//! objects it needs (`objects.tsv`), and prints its results. One that needs layout gets `pages/boxes.html`, in a window with
//! the layout engine too, and one that needs animations gets `pages/animated.html` with that engine. [`crate::results`] reads the program and what it printed,
//! and a page shows an example only if it ran to its end.

use crate::api::{Api, Member};
use crate::example::{self, Example, Line, Resolved};
use crate::lang::{self, Lang};
use crate::pages;
use crate::programs;
use crate::reference::Engine;
use crate::words::rows;
use crate::Docs;
use margen_bindgen::abi;
use margen_bindgen::naming;
use margen_bindgen::types::Ty;
use std::collections::BTreeMap;
use std::fmt::Write;
use std::path::Path;

/// Where the program of a language is, below `docs/site/programs`.
pub fn path(lang: Lang) -> &'static str {
    match lang {
        Lang::Rust => "rust/src/bin/reference.rs",
        Lang::Cpp => "cpp/reference.cpp",
        Lang::C => "c/reference.c",
        Lang::Python => "python/reference.py",
        Lang::Bun => "bun/reference.js",
    }
}

#[derive(Default)]
pub struct Sources {
    /// `objects.tsv`: "Interface" or "Interface variable" → the interface of its loose names, and the code.
    pub(crate) objects: BTreeMap<String, (String, String)>,
    /// `examples.txt`: "Interface.member" → the example.
    examples: BTreeMap<String, String>,
    /// `values.tsv`: "attribute" or "Interface.attribute" → a value to set.
    values: BTreeMap<String, String>,
}

impl Sources {
    pub fn load(dir: &Path) -> Result<Sources, String> {
        let mut s = Sources::default();
        for [object, from, code] in rows::<3>(&dir.join("objects.tsv"))? {
            s.objects.insert(object, (from, code));
        }
        for [attribute, value] in rows::<2>(&dir.join("values.tsv"))? {
            s.values.insert(attribute, value);
        }
        let text = std::fs::read_to_string(dir.join("examples.txt")).unwrap_or_default();
        let mut member = String::new();
        for line in text.lines().filter(|l| !l.is_empty() && !l.starts_with('#')) {
            match line.strip_prefix("  ") {
                Some(code) => writeln!(s.examples.entry(member.clone()).or_default(), "{code}").unwrap(),
                None => member = line.to_string(),
            }
        }
        Ok(s)
    }
}

/// The example of a member in the web's notation, wherever it is written; an error says why there is none.
fn source(docs: &Docs, interface: &str, member: &Member) -> Result<String, String> {
    let described = docs.reference.pages.get(interface).and_then(|p| p.member(&member.name));
    if let Some(text) = described.and_then(|d| d.example.clone()).or_else(|| docs.trials.examples.get(&format!("{interface}.{}", member.name)).cloned()) {
        return Ok(text);
    }
    let object = noun(interface);
    let name = &member.name;
    let result = if *name == object || docs.api.interfaces.keys().any(|i| i.eq_ignore_ascii_case(name)) { "value" } else { name };
    if let Some(getter) = member.getter() {
        if !getter.params.is_empty() {
            return Err("an attribute with arguments".into());
        }
        let read = format!("{result} = {object}.{name}");
        let value = docs.trials.values.get(&format!("{interface}.{name}")).or_else(|| docs.trials.values.get(name));
        return Ok(match (member.setter(), value) {
            (Some(setter), Some(value)) => match setter.params[0].ty.inner() {
                Ty::Str { .. } => format!("{object}.{name} = \"{value}\"\n{read}"),
                Ty::Union(u) if crate::example::number_or_text(u) && value.parse::<f64>().is_ok() => format!("{object}.{name} = {value}\n{read}"),
                t if t.is_plain() && (value.parse::<f64>().is_ok() || value == "true" || value == "false") => format!("{object}.{name} = {value}\n{read}"),
                _ => read,
            },
            _ => read,
        });
    }
    match member.functions.iter().find(|f| f.params.iter().all(|p| p.optional || p.variadic)) {
        Some(f) if f.ret == Ty::Undefined => Ok(format!("{object}.{name}()")),
        Some(_) => Ok(format!("{result} = {object}.{name}()", result = if result == name { "result" } else { result })),
        None => Err("its arguments need an example".into()),
    }
}

/// What to call an object of an interface in an example: `anchor`, `rule`, `event`.
fn noun(interface: &str) -> String {
    match interface {
        "CSSStyleDeclaration" => return "style".into(),
        "CSSKeyframesRule" => return "frames".into(),
        "CSSNestedDeclarations" => return "declarations".into(),
        "HTMLFieldSetElement" => return "fieldset".into(),
        "HTMLTextAreaElement" => return "textarea".into(),
        "HTMLTableSectionElement" => return "body".into(),
        "HTMLTableRowElement" => return "row".into(),
        "HTMLTableCellElement" => return "cell".into(),
        "HTMLTableColElement" => return "column".into(),
        "HTMLTableCaptionElement" => return "caption".into(),
        "HTMLHeadingElement" => return "heading".into(),
        "HTMLParagraphElement" => return "paragraph".into(),
        "HTMLLIElement" => return "item".into(),
        "HTMLUListElement" | "HTMLOListElement" | "HTMLDListElement" | "HTMLDirectoryElement" => return "list".into(),
        "HTMLBRElement" => return "br".into(),
        "HTMLHRElement" => return "line".into(),
        "HTMLElement" => return "element".into(),
        "HTMLImageElement" => return "picture".into(),
        "HTMLCollection" => return "collection".into(),
        "HTMLDataElement" => return "data".into(),
        "HTMLMenuElement" => return "menu".into(),
        "HTMLOptGroupElement" => return "group".into(),
        "HTMLModElement" => return "change".into(),
        "HTMLFormControlsCollection" => return "controls".into(),
        "HTMLOptionsCollection" => return "options".into(),
        "DOMTokenList" => return "list".into(),
        "DOMStringMap" | "FormData" => return "data".into(),
        "DOMImplementation" => return "implementation".into(),
        "NamedNodeMap" => return "attributes".into(),
        "DocumentType" => return "doctype".into(),
        "CharacterData" => return "text".into(),
        "ShadowRoot" => return "root".into(),
        "StaticRange" => return "staticRange".into(),
        "StyleSheetList" => return "sheets".into(),
        "CSSRuleList" => return "rules".into(),
        "MediaList" => return "media".into(),
        "AbortController" => return "controller".into(),
        "AbortSignal" => return "signal".into(),
        "TreeWalker" => return "walker".into(),
        "NodeIterator" => return "iterator".into(),
        "ValidityState" => return "validity".into(),
        "ProcessingInstruction" => return "instruction".into(),
        "DOMRect" | "DOMRectReadOnly" => return "rect".into(),
        "DOMRectList" => return "rects".into(),
        "DOMPoint" | "DOMPointReadOnly" => return "point".into(),
        "DOMQuad" => return "quad".into(),
        "DOMMatrix" | "DOMMatrixReadOnly" => return "matrix".into(),
        "SVGSVGElement" => return "drawing".into(),
        "SVGElement" | "SVGGraphicsElement" => return "shape".into(),
        "SVGGeometryElement" => return "shape".into(),
        "SVGAElement" => return "link".into(),
        "SVGImageElement" => return "picture".into(),
        "SVGTextContentElement" | "SVGTextPositioningElement" => return "text".into(),
        "SVGLengthList" => return "lengths".into(),
        "SVGNumberList" => return "numbers".into(),
        "SVGPointList" => return "points".into(),
        "SVGStringList" => return "words".into(),
        "SVGTransformList" => return "transforms".into(),
        "SVGPreserveAspectRatio" => return "fit".into(),
        _ => {}
    }
    if interface.starts_with("CSS") && interface.ends_with("Rule") {
        return "rule".into();
    }
    if interface.ends_with("StyleSheet") {
        return "sheet".into();
    }
    if interface.starts_with("SVGAnimated") {
        return "attribute".into();
    }
    if interface.starts_with("SVGFE") {
        return "effect".into();
    }
    let word = interface.strip_prefix("HTML").or_else(|| interface.strip_prefix("SVG")).unwrap_or(interface);
    let word = word.strip_suffix("Element").filter(|w| !w.is_empty()).unwrap_or(word);
    let snake = naming::snake(word);
    let mut parts = snake.split('_');
    parts.next().unwrap_or_default().to_string() + &parts.map(|p| p[..1].to_uppercase() + &p[1..]).collect::<String>()
}

/// The start of a generated program: how a page is opened and a result printed.
fn start(lang: Lang) -> &'static str {
    match lang {
        Lang::C => include_str!("trials/start.c"),
        Lang::Rust => include_str!("trials/start.rs"),
        Lang::Cpp => include_str!("trials/start.cpp"),
        Lang::Python => include_str!("trials/start.py"),
        Lang::Bun => include_str!("trials/start.js"),
    }
}

/// The examples written by hand, because each language writes them in its own way. The function `interface_member` runs
/// the example `Interface.member`.
fn more(lang: Lang) -> &'static str {
    match lang {
        Lang::C => include_str!("trials/more.c"),
        Lang::Rust => include_str!("trials/more.rs"),
        Lang::Cpp => include_str!("trials/more.cpp"),
        Lang::Python => include_str!("trials/more.py"),
        Lang::Bun => include_str!("trials/more.js"),
    }
}

/// The names of the examples written by hand: "Interface.member".
fn by_hand(lang: Lang) -> impl Iterator<Item = &'static str> {
    more(lang).lines().filter_map(|l| programs::mark(l, "example")).filter(|name| *name != "end")
}

/// One example, ready to be written in a language.
struct Trial {
    interface: String,
    member: String,
    /// The engine it needs, which also chooses its page.
    engine: Engine,
    example: Resolved,
}

/// Every example of a language, and the members that have none, with the reason.
fn trials(docs: &Docs, lang: Lang) -> (Vec<Trial>, Vec<String>) {
    let (mut out, mut without) = (Vec::new(), Vec::new());
    for interface in docs.surface.interfaces(lang) {
        for name in docs.surface.members(lang, interface).into_iter().flat_map(|m| m.keys()) {
            if by_hand(lang).any(|n| n.split_once('.') == Some((interface, name.as_str()))) {
                continue;
            }
            let member = docs.api.interfaces.get(interface).and_then(|i| i.members.iter().find(|m| m.name == *name));
            if member.is_some_and(|m| m.constant.is_some()) {
                continue; // a constant's declaration already shows its value
            }
            let example = member.ok_or("not in the API model".to_string()).and_then(|m| source(docs, interface, m)).and_then(|text| resolve(docs, lang, interface, &text)).and_then(|e| {
                // Every object the example starts with can be made.
                Makers { docs, lang, functions: Vec::new() }.arguments(&e).map(|_| e)
            });
            match example {
                Ok(example) => out.push(Trial { interface: interface.to_string(), member: name.clone(), engine: engine_of(docs, interface, name), example }),
                Err(why) => without.push(format!("{interface}.{name}: {why}")),
            }
        }
    }
    (out, without)
}

/// The engine that the example of a member runs with. The Layout engine does not lay out drawings yet, so the page of its
/// examples has none, and an example about a drawing runs without it.
fn engine_of(docs: &Docs, interface: &str, name: &str) -> Engine {
    if interface.starts_with("SVG") {
        return Engine::None;
    }
    let Some(i) = docs.api.interfaces.get(interface) else { return Engine::None };
    let Some(m) = i.members.iter().find(|m| m.name == name) else { return Engine::None };
    let page = docs.reference.pages.get(interface);
    pages::member_engine(i, m, page, page.and_then(|p| p.member(name)))
}

/// What the names of `run` and `begin` in `trials/start.*` end in, for an example that needs this engine.
fn window_of(engine: Engine) -> &'static str {
    match engine {
        Engine::Layout => "_boxes",
        Engine::Animations => "_animated",
        Engine::None | Engine::Style | Engine::LayoutLater => "",
    }
}

fn resolve(docs: &Docs, lang: Lang, interface: &str, text: &str) -> Result<Resolved, String> {
    let resolved = Example::parse(text)?.resolve(&docs.api, interface)?;
    for line in &resolved.lines {
        let (Line::Let { call, .. } | Line::Do { call }) = line else { continue };
        if !docs.surface.has(lang, &call.iface, &call.member) {
            return Err(format!("uses {}.{}, which this language does not have", call.iface, call.member));
        }
    }
    Ok(resolved)
}

/// The members of a language that have no example at all, for `margen-docgen check` to report.
pub fn without(docs: &Docs, lang: Lang) -> Vec<String> {
    trials(docs, lang).1
}

/// The functions that make the objects of the examples, by key of `objects.tsv`.
struct Makers<'a> {
    docs: &'a Docs,
    lang: Lang,
    /// Name of the function, and its text, in the order they must be written.
    functions: Vec<(String, String)>,
}

impl Makers<'_> {
    /// The name of the function that gives an object for a variable, which is written first if need be.
    fn of(&mut self, variable: &str, interface: &str) -> Result<String, String> {
        let own = format!("{interface} {variable}");
        let key = if self.docs.trials.objects.contains_key(&own) { own } else { interface.to_string() };
        let function = format!("make_{}", key.split(' ').map(naming::snake).collect::<Vec<_>>().join("_named_"));
        if self.functions.iter().any(|(f, _)| *f == function) {
            return Ok(function);
        }
        let (from, code) = self.docs.trials.objects.get(&key).ok_or_else(|| format!("docs/reference/objects.tsv: no line for {key}"))?.clone();
        if code == "by hand" {
            return Ok(function); // in trials/start.*
        }
        let mut lines: Vec<String> = code.split("; ").map(String::from).collect();
        let last = lines.pop().unwrap_or_default();
        lines.push(format!("made = {last}"));
        let context = if from.is_empty() { interface } else { &from };
        let steps = resolve(self.docs, self.lang, context, &lines.join("\n")).map_err(|e| format!("docs/reference/objects.tsv: {key}: {e}"))?;
        let arguments = self.arguments(&steps)?;
        let text = self.write(&function, interface, &steps, &arguments);
        self.functions.push((function.clone(), text));
        Ok(function)
    }

    /// The variables an example starts with, each with the expression that makes it.
    fn arguments(&mut self, example: &Resolved) -> Result<Vec<(String, String, String)>, String> {
        let mut out = Vec::new();
        for v in example.vars.iter().filter(|v| v.free && v.name != "window") {
            let Ty::Interface(interface) = v.ty.inner() else { return Err(format!("the variable {} has no value", v.name)) };
            let name = example::var_ident(self.lang, &v.name);
            let made = match (interface.as_str(), self.lang) {
                ("Document", Lang::C) => "margen_window_document(window)".to_string(),
                ("Document", Lang::Python | Lang::Bun) => "window.document".to_string(),
                ("Document", _) => "window.document()".to_string(),
                _ => {
                    let f = local(self.lang, &self.of(&v.name, interface)?);
                    if self.lang == Lang::Rust { format!("{f}(window)?") } else { format!("{f}(window)") }
                }
            };
            out.push((name, interface.clone(), made));
        }
        Ok(out)
    }

    fn write(&self, function: &str, interface: &str, steps: &Resolved, arguments: &[(String, String, String)]) -> String {
        let api = &self.docs.api;
        let made = steps.var("made").expect("the last line assigns it").ty.clone();
        let Ty::Interface(have) = made.inner() else { panic!("{function} makes a {made}") };
        let down = have != interface && api.ancestors(interface).contains(have);
        let up = have != interface && !down;
        let title = |i: &str| lang::type_name(self.lang, i);
        let mut out = String::new();
        match self.lang {
            Lang::C => {
                let steps_function = example::render_c_function(steps, api, &format!("{function}_steps"), Some("made"));
                let (want, have_type) = (abi::handle(interface), abi::handle(have));
                writeln!(out, "{steps_function}\n\nstatic {want}* {function}(margen_window* window)\n{{\n    {have_type}* made = NULL;").unwrap();
                let list = c_arguments(steps, arguments);
                let list = if list.is_empty() { out.push_str("    (void)window;\n"); list } else { list + ", " };
                writeln!(out, "    check({function}_steps({list}&made));").unwrap();
                writeln!(out, "    if (!made)\n        stop(\"no object for {function}\");").unwrap();
                let root = api.ancestors(interface).last().cloned().unwrap_or_default();
                let result = if down {
                    let as_root = if *have == root { "made".to_string() } else { format!("{have_type}_as_{}(made)", naming::snake(&root)) };
                    format!("{want}_downcast({as_root})")
                } else if up {
                    format!("{have_type}_as_{}(made)", naming::snake(interface))
                } else {
                    "made".into()
                };
                writeln!(out, "    return {result};\n}}").unwrap();
            }
            Lang::Rust => {
                writeln!(out, "fn {function}(window: &Window) -> Result<{}, DomException> {{", title(interface)).unwrap();
                for (name, _, value) in arguments {
                    writeln!(out, "    let {name} = {value};").unwrap();
                }
                out.push_str(&indent(&steps.render(api, self.lang).replace("return Ok(())", "panic!(\"no such object\")")));
                if made.is_nullable() {
                    out.push_str("    let made = made.expect(\"an object\");\n");
                }
                let result = if down { format!("{}::downcast(&made).expect(\"this kind of object\")", title(interface)) } else if up { format!("{}::clone(&made)", title(interface)) } else { "made".into() };
                writeln!(out, "    Ok({result})\n}}").unwrap();
            }
            // Every object already has the class of its own interface.
            Lang::Python => {
                writeln!(out, "def {function}(window):").unwrap();
                for (name, _, value) in arguments {
                    writeln!(out, "    {name} = {value}").unwrap();
                }
                writeln!(out, "{}    return made\n", indent(&steps.render(api, self.lang))).unwrap();
            }
            Lang::Bun => {
                writeln!(out, "function {}(window) {{", local(self.lang, function)).unwrap();
                for (name, _, value) in arguments {
                    writeln!(out, "  const {name} = {value};").unwrap();
                }
                writeln!(out, "{}  return made;\n}}", javascript(&steps.render(api, self.lang))).unwrap();
            }
            Lang::Cpp => {
                writeln!(out, "static margen::{} {function}(margen::Window& window)\n{{", title(interface)).unwrap();
                for (name, _, value) in arguments {
                    writeln!(out, "    auto {name} = {value};").unwrap();
                }
                if arguments.is_empty() {
                    out.push_str("    (void)window;\n");
                }
                out.push_str(&indent(&steps.render(api, self.lang)));
                let made = if made.is_nullable() { "made.value()" } else { "made" };
                let result = if down { format!("margen::{}::downcast({made}).value()", title(interface)) } else { made.to_string() };
                writeln!(out, "    return {result};\n}}").unwrap();
            }
        }
        out
    }
}

/// The arguments of an example's C function, in the order the function declares them.
fn c_arguments(example: &Resolved, made: &[(String, String, String)]) -> String {
    let mut made = made.iter();
    let all: Vec<&str> = example.vars.iter().filter(|v| v.free).map(|v| if v.name == "window" { "window" } else { made.next().map_or("", |(_, _, m)| m) }).collect();
    all.join(", ")
}

fn indent(text: &str) -> String {
    text.lines().map(|l| if l.is_empty() { "\n".to_string() } else { format!("    {l}\n") }).collect()
}

/// A function's name as the language writes it.
fn local(lang: Lang, function: &str) -> String {
    if lang != Lang::Bun {
        return function.to_string();
    }
    let mut parts = function.split('_');
    parts.next().unwrap_or_default().to_string() + &parts.filter(|p| !p.is_empty()).map(|p| p[..1].to_uppercase() + &p[1..]).collect::<String>()
}

/// An example's lines in a function of the JavaScript program, without the `!` that only TypeScript knows.
fn javascript(text: &str) -> String {
    text.lines().map(|l| if let Some(call) = l.strip_suffix("!;") { format!("  {call};\n") } else { format!("  {l}\n") }).collect()
}

/// The program that runs every example of a language.
pub fn program(docs: &Docs, lang: Lang) -> Result<String, String> {
    let api: &Api = &docs.api;
    let (trials, _) = trials(docs, lang);
    let mut makers = Makers { docs, lang, functions: Vec::new() };
    let mut functions = String::new();
    let mut calls = String::new();
    for t in &trials {
        let name = format!("{}.{}", t.interface, t.member);
        let arguments = makers.arguments(&t.example).map_err(|e| format!("{name}: {e}"))?;
        let shown = t.example.with_shows();
        let function = format!("{}_{}", naming::snake(&t.interface), naming::snake(&t.member));
        let page = window_of(t.engine);
        match lang {
            Lang::C => {
                let list = c_arguments(&t.example, &arguments);
                let code = example::render_c_function(&shown, api, &function, None);
                writeln!(functions, "/* [example {name}] */\n{code}\n/* [example end] */\n").unwrap();
                writeln!(calls, "    begin{page}(\"{name}\", &window);\n    end({function}({list}));").unwrap();
            }
            Lang::Rust => {
                writeln!(functions, "fn {function}(window: &Window) -> Result<(), DomException> {{").unwrap();
                for (n, _, value) in &arguments {
                    writeln!(functions, "    let {n} = {value};").unwrap();
                }
                write!(functions, "    // [example {name}]\n{}    // [example end]\n", indent(&shown.render(api, lang))).unwrap();
                functions.push_str("    Ok(())\n}\n\n");
                writeln!(calls, "    run{page}(\"{name}\", {function});").unwrap();
            }
            Lang::Python => {
                writeln!(functions, "def {function}(window):").unwrap();
                for (n, _, value) in &arguments {
                    writeln!(functions, "    {n} = {value}").unwrap();
                }
                write!(functions, "    # [example {name}]\n{}    # [example end]\n\n\n", indent(&shown.render(api, lang))).unwrap();
                writeln!(calls, "run{page}(\"{name}\", {function})").unwrap();
            }
            Lang::Bun => {
                let function = local(lang, &function);
                writeln!(functions, "function {function}(window) {{").unwrap();
                for (n, _, value) in &arguments {
                    writeln!(functions, "  const {n} = {value};").unwrap();
                }
                write!(functions, "  // [example {name}]\n{}  // [example end]\n}}\n\n", javascript(&shown.render(api, lang))).unwrap();
                writeln!(calls, "{}(\"{name}\", {function});", local(lang, &format!("run{page}"))).unwrap();
            }
            Lang::Cpp => {
                writeln!(functions, "static void {function}([[maybe_unused]] margen::Window& window)\n{{").unwrap();
                for (n, _, value) in &arguments {
                    writeln!(functions, "    auto {n} = {value};").unwrap();
                }
                write!(functions, "    // [example {name}]\n{}    // [example end]\n}}\n\n", indent(&shown.render(api, lang))).unwrap();
                writeln!(calls, "    run{page}(\"{name}\", {function});").unwrap();
            }
        }
    }
    // The examples written by hand use some of the same objects, and one that no other example needs.
    makers.of("button", "EventTarget")?;
    for name in by_hand(lang) {
        let (interface, member) = name.split_once('.').ok_or_else(|| format!("trials/more.*: {name} is not Interface.member"))?;
        let function = format!("{}_{}", naming::snake(interface), naming::snake(member));
        let page = window_of(engine_of(docs, interface, member));
        match lang {
            Lang::C => writeln!(calls, "    begin{page}(\"{name}\", &window);\n    end({function}(window));").unwrap(),
            Lang::Python => writeln!(calls, "run{page}(\"{name}\", {function})").unwrap(),
            // Some of these are asynchronous, and the next example waits for them.
            Lang::Bun => writeln!(calls, "await {}(\"{name}\", {});", local(lang, &format!("run{page}")), local(lang, &function)).unwrap(),
            _ => writeln!(calls, "    run{page}(\"{name}\", {function});").unwrap(),
        }
    }
    let makers: String = makers.functions.iter().map(|(_, text)| format!("{text}\n")).collect();
    // Python's functions stand two lines apart.
    let functions = if lang == Lang::Python { format!("\n{functions}") } else { functions };
    let main = match lang {
        Lang::C => format!("int main(void)\n{{\n    margen_window* window = NULL;\n{calls}    return 0;\n}}\n"),
        Lang::Rust => format!("fn main() {{\n{calls}}}\n"),
        Lang::Cpp => format!("int main()\n{{\n{calls}}}\n"),
        Lang::Python | Lang::Bun => calls,
    };
    let body = format!("{makers}{}\n{functions}{main}", more(lang));
    let start = match lang {
        // `Event` and its like are names of JavaScript's own too, so the program says which ones it means.
        Lang::Bun => {
            let named = |i: &str| body.contains(&format!("new {i}(")) || body.contains(&format!(" {i}."));
            // What loads a page has a module of its own, `margen/loader`, which the start of the program imports from.
            let names: Vec<&str> = docs.surface.interfaces(lang).into_iter().filter(|i| !crate::loading::declares(i)).filter(|i| matches!(*i, "Element" | "Window") || named(i)).collect();
            start(lang).replace("NAMES", &names.join(", "))
        }
        _ => start(lang).to_string(),
    };
    Ok(format!("{start}\n{body}"))
}
