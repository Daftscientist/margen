//! The signatures the documentation prints, in all five languages.
//!
//! Two kinds of test: exact signatures for members people use most, which pin down the naming rules of
//! docs/BINDINGS.md (snake_case in Rust, Python and C++, the web's own names in Bun, `margen_<interface>_<member>` in
//! C); and agreement with the code the bindings are made from, for every available member: each C signature is the
//! one margen-bindgen's headers declare, each Rust signature the one its wrappers define, and the C++, Python and
//! TypeScript signatures are the ones in the editor files the bindings consume.
//!
//! They read the fixture (tests/common/mod.rs): the real WebIDL and a small stand-in for docs/reference.

mod common;

use margen_docgen::api::Availability;
use margen_docgen::lang::{self, Lang};

fn sigs(iface: &str, member: &str, lang: Lang) -> Vec<String> {
    let docs = common::fixture();
    let (owner, m) = docs.api.find_member(iface, member).unwrap_or_else(|| panic!("{iface}.{member} exists"));
    lang::signatures(&docs.api, lang, owner, m)
}

#[test]
fn element_get_attribute_in_every_language() {
    assert_eq!(sigs("Element", "getAttribute", Lang::Rust), ["pub fn get_attribute(&self, qualified_name: &str) -> Result<Option<String>, DomException>"]);
    assert_eq!(sigs("Element", "getAttribute", Lang::C), ["margen_status margen_element_get_attribute(margen_element* self, margen_str qualified_name, margen_string* result);"]);
    assert_eq!(sigs("Element", "getAttribute", Lang::Cpp), ["std::optional<std::string> get_attribute(std::string_view qualified_name);"]);
    assert_eq!(sigs("Element", "getAttribute", Lang::Python), ["def get_attribute(self, qualified_name: str) -> str | None: ..."]);
    assert_eq!(sigs("Element", "getAttribute", Lang::Bun), ["getAttribute(qualifiedName: string): string | null;"]);
}

#[test]
fn variadic_arguments_in_every_language() {
    assert_eq!(sigs("DOMTokenList", "add", Lang::Rust), ["pub fn add(&self, tokens: &[&str]) -> Result<(), DomException>"]);
    assert_eq!(sigs("DOMTokenList", "add", Lang::C), ["margen_status margen_dom_token_list_add(margen_dom_token_list* self, margen_str_slice tokens);"]);
    assert_eq!(sigs("DOMTokenList", "add", Lang::Cpp), ["void add(std::initializer_list<std::string_view> tokens = {});"]);
    assert_eq!(sigs("DOMTokenList", "add", Lang::Python), ["def add(self, *tokens: str) -> None: ..."]);
    assert_eq!(sigs("DOMTokenList", "add", Lang::Bun), ["add(...tokens: string[]): void;"]);
}

#[test]
fn attributes_have_a_getter_and_a_setter() {
    assert_eq!(sigs("Node", "textContent", Lang::Rust), ["pub fn text_content(&self) -> Option<String>", "pub fn set_text_content(&self, value: Option<&str>) -> Result<(), DomException>"]);
    assert_eq!(sigs("Node", "textContent", Lang::C), ["margen_string margen_node_text_content(margen_node* self);", "margen_status margen_node_set_text_content(margen_node* self, margen_str value);"]);
    // A C++ getter is const, so it can be read through a const handle (an event given to a listener).
    assert_eq!(sigs("Node", "textContent", Lang::Cpp), ["std::optional<std::string> text_content() const;", "void set_text_content(std::optional<std::string_view> value);"]);
    assert_eq!(sigs("Node", "textContent", Lang::Python), ["@property\ndef text_content(self) -> str | None: ...", "@text_content.setter\ndef text_content(self, value: str | None) -> None: ..."]);
    assert_eq!(sigs("Node", "textContent", Lang::Bun), ["textContent: string | null;"]);
    assert_eq!(sigs("Element", "classList", Lang::Bun), ["readonly classList: DOMTokenList;"]);
    assert_eq!(sigs("Element", "classList", Lang::C), ["margen_dom_token_list* margen_element_class_list(margen_element* self);"]);
}

#[test]
fn the_window_by_the_rules() {
    assert_eq!(sigs("Window", "constructor", Lang::Rust), ["pub fn new(init: &WindowInit) -> Result<Window, DomException>"]);
    assert_eq!(sigs("Window", "constructor", Lang::C), ["margen_status margen_window_new(const margen_window_init* init, margen_window** result);"]);
    assert_eq!(sigs("Window", "constructor", Lang::Cpp), ["explicit Window(const WindowInit& init);"]);
    assert_eq!(sigs("Window", "constructor", Lang::Bun), ["constructor(init: WindowInit);"]);
    // Python takes the init as keyword arguments, with the defaults of the dictionary.
    let py = sigs("Window", "constructor", Lang::Python).join("\n");
    assert!(py.starts_with("def __init__(self, *, html: str | None = None, url: str | None = None, content_type: str = \"text/html\""), "{py}");
    assert!(py.contains("engines: Sequence[Engine] = ()"), "{py}");
    // The Load engine's hook is a plain function in every language.
    assert_eq!(sigs("Load", "constructor", Lang::Python), ["def __init__(self, hook: Callable[[LoadRequest], LoadResponse], *, cors: bool = True, csp: bool = True) -> None: ..."]);
    assert_eq!(sigs("Load", "constructor", Lang::Rust), ["pub fn new(hook: impl Fn(&LoadRequest) -> LoadResponse + Send + 'static, options: Option<&LoadOptions>) -> Result<Load, DomException>"]);
    assert_eq!(sigs("Load", "constructor", Lang::C), ["margen_status margen_load_new(margen_load_hook hook, const margen_load_options* options /* optional */, margen_load** result);"]);
}

#[test]
fn the_output_functions_by_the_rules() {
    // A namespace function takes a union: a window or one element.
    assert_eq!(sigs("paintlist", "record", Lang::Rust), ["pub fn record(target: &WindowOrElement) -> Result<DisplayList, DomException>"]);
    assert_eq!(sigs("paintlist", "record", Lang::C), ["margen_status margen_paintlist_record(margen_window_or_element target, margen_display_list** result);"]);
    assert_eq!(sigs("paintlist", "record", Lang::Cpp), ["DisplayList record(const std::variant<const Window*, const Element*>& target);"]);
    assert_eq!(sigs("paintlist", "record", Lang::Python), ["def record(target: Window | Element) -> DisplayList: ..."]);
    assert_eq!(sigs("paintlist", "record", Lang::Bun), ["function record(target: Window | Element): DisplayList;"]);
    assert_eq!(sigs("Window", "advance", Lang::C), ["margen_status margen_window_advance(margen_window* self, double milliseconds);"]);
}

#[test]
fn names_follow_each_language() {
    let docs = common::fixture();
    let (i, m) = docs.api.find_member("Element", "querySelectorAll").unwrap();
    assert_eq!(lang::member_name(Lang::Rust, i, m), "query_selector_all");
    assert_eq!(lang::member_name(Lang::Python, i, m), "query_selector_all");
    assert_eq!(lang::member_name(Lang::Cpp, i, m), "query_selector_all");
    assert_eq!(lang::member_name(Lang::Bun, i, m), "querySelectorAll");
    assert_eq!(lang::member_name(Lang::C, i, m), "margen_element_query_selector_all");
    assert_eq!(lang::type_name(Lang::C, "DOMTokenList"), "margen_dom_token_list");
    assert_eq!(lang::type_name(Lang::Bun, "DOMTokenList"), "DOMTokenList");
}

/// Every signature of every available member, in one language.
fn all_signatures(lang: Lang) -> Vec<(String, String)> {
    let docs = common::fixture();
    let mut out = Vec::new();
    for i in docs.api.interfaces.values() {
        for m in i.members.iter().filter(|m| m.availability == Availability::Generated) {
            for s in lang::signatures(&docs.api, lang, i, m) {
                out.push((format!("{}.{}", i.name, m.name), s));
            }
        }
    }
    assert!(out.len() > 1000, "only {} signatures", out.len());
    out
}

fn squash(s: &str) -> String {
    s.split_whitespace().collect::<Vec<_>>().join(" ")
}

/// Where margen-bindgen writes the groups: the `webapi/` directory of the crate that compiles each, or its own
/// `generated/` for the groups no crate compiles yet (its `groups::output_path`).
const BINDGEN_OUTPUT: [&str; 7] =
    ["crates/domtree/webapi", "crates/markdom/webapi", "crates/svgdom/webapi", "crates/cssstyle/webapi", "crates/boxlayout/webapi", "crates/animtimeline/webapi", "crates/internal/margen-bindgen/generated"];

/// The text of every file with extension `ext` in the subdirectory `sub` of each of margen-bindgen's output directories.
fn bindgen_output(sub: &str, ext: &str) -> String {
    BINDGEN_OUTPUT.iter().map(|dir| common::read_dir_text(&format!("{dir}/{sub}"), ext)).collect::<Vec<_>>().join("\n")
}

#[test]
fn c_signatures_are_the_generated_headers() {
    let headers = squash(&bindgen_output("margen", "h"));
    // Functions are declared `MARGEN_API ...;`; constants are `#define`s.
    let missing: Vec<_> = all_signatures(Lang::C)
        .into_iter()
        .filter(|(_, s)| if s.starts_with("#define") { !headers.contains(&squash(s)) } else { !headers.contains(&format!("MARGEN_API {}", squash(s))) })
        .collect();
    assert!(missing.is_empty(), "{} C signatures are not in margen-bindgen's headers, first: {:?}", missing.len(), missing.first());
}

#[test]
fn rust_signatures_are_the_generated_wrappers() {
    let wrappers = squash(&bindgen_output("rust", "rs"));
    let missing: Vec<_> = all_signatures(Lang::Rust)
        .into_iter()
        // Inherited members are documented on the interface that declares them, as a trait method there.
        .filter(|(_, s)| {
            let s = squash(s);
            !wrappers.contains(&s) && !wrappers.contains(s.trim_start_matches("pub "))
        })
        .collect();
    assert!(missing.is_empty(), "{} Rust signatures are not in margen-bindgen's wrappers, first: {:?}", missing.len(), missing.first());
}

#[test]
fn signatures_match_the_editor_files() {
    let docs = common::fixture();
    let files = margen_docgen::editor::files(docs);
    let text = |suffix: &str| squash(&files.iter().filter(|(p, _)| p.ends_with(suffix)).map(|(_, t)| t.as_str()).collect::<Vec<_>>().join("\n"));
    let cpp = text(".hpp");
    let ts = text(".d.ts");
    let py = text(".pyi");
    for (lang, haystack) in [(Lang::Cpp, &cpp), (Lang::Bun, &ts)] {
        let missing: Vec<_> = all_signatures(lang).into_iter().filter(|(_, s)| !haystack.contains(&squash(s))).collect();
        assert!(missing.is_empty(), "{} {} signatures are not in the editor files, first: {:?}", missing.len(), lang.title(), missing.first());
    }
    // A stub writes `def name(...):` and its docstring, where a page shows `def name(...): ...`.
    let missing: Vec<_> = all_signatures(Lang::Python)
        .into_iter()
        .filter(|(_, s)| s.lines().filter(|l| !l.starts_with('@')).any(|l| !py.contains(&squash(l.trim_end_matches(" ...")))))
        .collect();
    assert!(missing.is_empty(), "{} Python signatures are not in the .pyi stubs, first: {:?}", missing.len(), missing.first());
}

#[test]
fn every_member_links_its_specification() {
    common::assert_every_member_links_its_specification(common::fixture());
}
