//! The reference pages, as Markdown: one page per interface per language, the same structure in every language.
//!
//! Every page has, in this order: the title and a one-line summary of where the interface comes from; the description;
//! a facts table (inheritance, package, engine, specification, availability); a table of every member; then one section
//! per member kind (Constructor, Properties, Methods, Static members, Constants) with each member's signature in the
//! language, description, returns, errors, engine, notes, example, links and availability; then the dictionaries and
//! enumerations the page's signatures use, and the members that are not available, with the reason. People and agents
//! can predict where anything is: `/<language>/reference/<Interface>.md#<member>` for every member in every language.

use crate::api::{Api, Availability, IfaceKind, Interface, Member, MemberKind};
use crate::example::Example;
use crate::lang::{self, Lang};
use crate::reference::{Description, Engine, Page};
use crate::Docs;
use margen_bindgen::abi;
use margen_bindgen::emit_c;
use margen_bindgen::groups;
use margen_bindgen::plan::{FnKind, Function};
use margen_bindgen::types::Ty;
use std::collections::BTreeSet;
use std::fmt::Write;

/// The repository, for links to the design documents.
pub const REPO: &str = "https://github.com/Daftscientist/margen";

/// Where the Margen-only API is designed.
pub fn design_url() -> String {
    format!("{REPO}/blob/main/docs/BINDINGS.md#the-public-api-decided-2026-12-21")
}

// ---------------------------------------------------------------------------------------------------------------------
// Specification and MDN links

/// The specification an IDL file's members are defined in: (base URL ending in `#`, title).
fn spec_of(iface: &str, file: &str) -> (&'static str, &'static str) {
    let f = file;
    if iface.starts_with("DOMRect") || iface.starts_with("DOMPoint") || iface.starts_with("DOMQuad") || iface.starts_with("DOMMatrix") {
        return ("https://drafts.fxtf.org/geometry/#", "Geometry Interfaces");
    }
    if iface == "DOMTokenList" || iface == "HTMLCollection" {
        return ("https://dom.spec.whatwg.org/#", "DOM Standard");
    }
    if f.contains("CSSOMView") || f.contains("CaretPositionFromPoint") {
        return ("https://drafts.csswg.org/cssom-view/#", "CSSOM View");
    }
    if f.starts_with("accessibility/") {
        return ("https://w3c.github.io/aria/#", "WAI-ARIA");
    }
    if f.starts_with("animation/") {
        return ("https://drafts.csswg.org/web-animations-1/#", "Web Animations");
    }
    if f.starts_with("dom/cssom/") || f.starts_with("css/") || f.contains("+CSSOM") {
        return ("https://drafts.csswg.org/cssom/#", "CSSOM");
    }
    if f.contains("Selection") {
        return ("https://w3c.github.io/selection-api/#", "Selection API");
    }
    if f.contains("ResizeObserver") {
        return ("https://drafts.csswg.org/resize-observer/#", "Resize Observer");
    }
    if f.contains("IntersectionObserver") {
        return ("https://w3c.github.io/IntersectionObserver/#", "Intersection Observer");
    }
    if f.contains("PointerEvent") {
        return ("https://w3c.github.io/pointerevents/#", "Pointer Events");
    }
    if f.starts_with("dom/") && ["MouseEvent", "KeyboardEvent", "UIEvent", "FocusEvent", "WheelEvent", "InputEvent", "CompositionEvent"].iter().any(|e| f.contains(e)) {
        return ("https://w3c.github.io/uievents/#", "UI Events");
    }
    if f.starts_with("dom/") && (f.contains("+HTML") || f.contains("DOMParsing") || f.contains("InnerHTML") || f.contains("ContentEditable")) {
        return ("https://html.spec.whatwg.org/#", "HTML Standard");
    }
    if f.starts_with("html/") || f.starts_with("page/") {
        return ("https://html.spec.whatwg.org/#", "HTML Standard");
    }
    ("https://dom.spec.whatwg.org/#", "DOM Standard")
}

/// The name a specification uses for a mixin in its anchors.
fn spec_mixin(mixin: &str) -> String {
    match mixin {
        "AriaAttributes" | "AccessibilityRole" => "ariamixin".into(),
        "Slotable" => "slottable".into(),
        // WebKit's own grouping of members the HTML Standard defines on Element.
        "InnerHTML" => "element".into(),
        other => other.to_ascii_lowercase(),
    }
}

/// The specification link of a member: the writer's, or the specification's anchor for it.
pub fn member_spec(iface: &Interface, m: &Member, d: Option<&Description>) -> String {
    if let Some(s) = d.and_then(|d| d.spec.clone()) {
        return s;
    }
    if iface.margen_only {
        return design_url();
    }
    let (base, _) = spec_of(&iface.name, &m.file);
    let owner = m.mixin.as_deref().map(spec_mixin).unwrap_or_else(|| iface.name.to_ascii_lowercase());
    // The HTML Standard anchors the members of HTMLElement and its mixins without the interface (`#dom-hidden`).
    let html_global = base.starts_with("https://html.spec")
        && ((iface.name == "HTMLElement" && m.file == "html/HTMLElement.idl") || matches!(m.mixin.as_deref(), Some("HTMLOrSVGOrMathMLElement" | "ElementContentEditable")));
    match m.kind {
        MemberKind::Constructor => format!("{base}dom-{owner}-{owner}"),
        _ if html_global => format!("{base}dom-{}", m.name.to_ascii_lowercase()),
        _ => format!("{base}dom-{owner}-{}", m.name.to_ascii_lowercase()),
    }
}

/// The specification link and title of an interface.
pub fn interface_spec(iface: &Interface, page: Option<&Page>) -> (String, String) {
    if iface.margen_only {
        return (page.and_then(|p| p.spec.clone()).unwrap_or_else(design_url), "Margen's public API design".into());
    }
    let (base, title) = spec_of(&iface.name, &iface.file);
    let url = page.and_then(|p| p.spec.clone()).unwrap_or_else(|| {
        if iface.kind == IfaceKind::Namespace {
            format!("{base}namespacedef-{}", iface.name.to_ascii_lowercase())
        } else {
            format!("{base}interface-{}", iface.name.to_ascii_lowercase())
        }
    });
    (url, title.into())
}

/// The MDN link of a member, if we have one: only for described web members, unless the writer said `MDN: none`.
pub fn member_mdn(iface: &Interface, m: &Member, d: Option<&Description>) -> Option<String> {
    let d = d?;
    match &d.mdn {
        Some(s) if s.is_empty() => None,
        Some(s) => Some(s.clone()),
        None if iface.margen_only => None,
        None => Some(match m.kind {
            MemberKind::Constructor => format!("https://developer.mozilla.org/en-US/docs/Web/API/{0}/{0}", iface.name),
            MemberKind::Constant => format!("https://developer.mozilla.org/en-US/docs/Web/API/{}", iface.name),
            _ => format!("https://developer.mozilla.org/en-US/docs/Web/API/{}/{}", iface.name, m.name),
        }),
    }
}

pub fn interface_mdn(iface: &Interface, page: Option<&Page>) -> Option<String> {
    match page.and_then(|p| p.mdn.clone()) {
        Some(s) if s.eq_ignore_ascii_case("none") => None,
        Some(s) => Some(s),
        None if iface.margen_only => None,
        None => Some(format!("https://developer.mozilla.org/en-US/docs/Web/API/{}", iface.name)),
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Engines, errors and availability

/// The engine a member needs: the writer's, else geometry needs Layout, else the page's.
pub fn member_engine(iface: &Interface, m: &Member, page: Option<&Page>, d: Option<&Description>) -> Engine {
    if let Some(e) = d.and_then(|d| d.engine) {
        return e;
    }
    if !iface.margen_only && m.functions.first().map(|f| groups::info(f.group).name) == Some("cssom_view") {
        return Engine::Layout;
    }
    page.map(|p| p.engine).unwrap_or(Engine::None)
}

/// The DOMException names and their C status macros (docs/BINDINGS.md, section 9).
pub const ERROR_NAMES: &[(&str, &str)] = &[
    ("IndexSizeError", "MARGEN_INDEX_SIZE_ERR"),
    ("HierarchyRequestError", "MARGEN_HIERARCHY_REQUEST_ERR"),
    ("WrongDocumentError", "MARGEN_WRONG_DOCUMENT_ERR"),
    ("InvalidCharacterError", "MARGEN_INVALID_CHARACTER_ERR"),
    ("NoModificationAllowedError", "MARGEN_NO_MODIFICATION_ALLOWED_ERR"),
    ("NotFoundError", "MARGEN_NOT_FOUND_ERR"),
    ("NotSupportedError", "MARGEN_NOT_SUPPORTED_ERR"),
    ("InUseAttributeError", "MARGEN_INUSE_ATTRIBUTE_ERR"),
    ("InvalidStateError", "MARGEN_INVALID_STATE_ERR"),
    ("SyntaxError", "MARGEN_SYNTAX_ERR"),
    ("InvalidModificationError", "MARGEN_INVALID_MODIFICATION_ERR"),
    ("NamespaceError", "MARGEN_NAMESPACE_ERR"),
    ("InvalidAccessError", "MARGEN_INVALID_ACCESS_ERR"),
    ("TypeMismatchError", "MARGEN_TYPE_MISMATCH_ERR"),
    ("SecurityError", "MARGEN_SECURITY_ERR"),
    ("NetworkError", "MARGEN_NETWORK_ERR"),
    ("AbortError", "MARGEN_ABORT_ERR"),
    ("URLMismatchError", "MARGEN_URL_MISMATCH_ERR"),
    ("QuotaExceededError", "MARGEN_QUOTA_EXCEEDED_ERR"),
    ("TimeoutError", "MARGEN_TIMEOUT_ERR"),
    ("InvalidNodeTypeError", "MARGEN_INVALID_NODE_TYPE_ERR"),
    ("DataCloneError", "MARGEN_DATA_CLONE_ERR"),
    ("EncodingError", "MARGEN_ENCODING_ERROR"),
    ("NotReadableError", "MARGEN_NOT_READABLE_ERROR"),
    ("UnknownError", "MARGEN_UNKNOWN_ERROR"),
    ("ConstraintError", "MARGEN_CONSTRAINT_ERROR"),
    ("DataError", "MARGEN_DATA_ERROR"),
    ("OperationError", "MARGEN_OPERATION_ERROR"),
    ("NotAllowedError", "MARGEN_NOT_ALLOWED_ERROR"),
    ("TypeError", "MARGEN_TYPE_ERROR"),
    ("RangeError", "MARGEN_RANGE_ERROR"),
];

/// How an error named in a description is caught in a language.
pub fn error_in(lang: Lang, name: &str) -> Option<String> {
    let c = ERROR_NAMES.iter().find(|(n, _)| *n == name)?.1;
    Some(match lang {
        Lang::C => format!("`{c}`"),
        Lang::Rust => format!("`DomException` named `{name}`"),
        Lang::Cpp => format!("`margen::DomException` named `{name}`"),
        Lang::Python => match name {
            "SyntaxError" => "`margen.DOMSyntaxError`".into(),
            "TimeoutError" => "`margen.DOMTimeoutError`".into(),
            "TypeError" => "`TypeError`".into(),
            "RangeError" => "`ValueError`".into(),
            n => format!("`margen.{n}`"),
        },
        Lang::Bun => match name {
            "TypeError" | "RangeError" => format!("`{name}`"),
            n => format!("`DOMException` named `{n}`"),
        },
    })
}

/// The writer's error text with each DOMException name followed by how the language reports it.
pub fn errors_text(lang: Lang, text: &str) -> String {
    let mut out = String::new();
    let mut rest = text;
    while let Some(start) = rest.find('`') {
        let Some(len) = rest[start + 1..].find('`') else { break };
        let name = &rest[start + 1..start + 1 + len];
        out.push_str(&rest[..start + 2 + len]);
        if let Some(e) = error_in(lang, name) {
            if e != format!("`{name}`") {
                let _ = write!(out, " ({e})");
            }
        }
        rest = &rest[start + 2 + len..];
    }
    out.push_str(rest);
    out
}

/// The one-line availability of a member in a language.
pub fn availability_text(lang: Lang, iface: &Interface, m: &Member) -> String {
    match &m.availability {
        Availability::Generated => {
            let g = m.functions.first().map(|f| f.group).or(iface.group).unwrap_or(groups::RUNTIME);
            let info = groups::info(g);
            match lang {
                Lang::C => format!("**Available:** declared in `margen/{}.h`, exported by the `{}` crate.", info.name, info.crate_name),
                _ => format!("**Available:** generated in the C ABI (`margen/{}.h`, crate `{}`), which every language wraps.", info.name, info.crate_name),
            }
        }
        Availability::Designed => "**Designed, not implemented yet:** part of the public API decided in docs/BINDINGS.md; no binding provides it so far.".to_string(),
        Availability::Skipped { reason, detail } => format!("**Not available:** {reason} ({detail})."),
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// C ownership

fn c_result_note(t: &Ty, via: &str) -> Option<String> {
    let nullable = t.is_nullable();
    Some(match t.inner() {
        Ty::Str { .. } => format!(
            "{via} a `margen_string` you own: free it with `margen_string_free` exactly once.{}",
            if nullable { " It is null (`data == NULL`) when the value is null; freeing a null string does nothing." } else { "" }
        ),
        Ty::Interface(n) => format!(
            "{via} a new reference you own: release it with `{}_release` (or the release function of any interface it inherits from) exactly once.{}",
            abi::handle(n),
            if nullable { " It is `NULL` when the value is null; releasing `NULL` does nothing." } else { "" }
        ),
        Ty::Sequence(e) => format!("{via} a `{0}` you own: `{0}_free` frees the array and everything in it.", abi::array(e)),
        Ty::Dictionary(d) => format!("{via} a `{0}` whose strings and handles you own: release them with `{0}_clear`.", abi::dict_result(d)),
        Ty::Union(u) => format!("{via} a `{0}` whose string or handle, if it holds one, you own: release it with `{0}_clear`.", abi::union_result(u)),
        _ => return None,
    })
}

/// The ownership rules of one C function, spelled out.
pub fn c_ownership(f: &Function) -> Vec<String> {
    let mut out = Vec::new();
    let has_self = !f.is_static && f.kind != FnKind::Constructor;
    if has_self {
        if f.status {
            out.push("`self` is borrowed: the call does not take your reference. `NULL` gives `MARGEN_TYPE_ERROR`.".into());
        } else {
            out.push("`self` is borrowed and must be a live handle: this function does not check it, and `NULL` is undefined behaviour.".into());
        }
    }
    if f.explicit_document {
        out.push("`document` is borrowed: the document the new object belongs to.".into());
    }
    let borrowed: Vec<String> = f.params.iter().filter(|p| !matches!(p.ty.inner(), Ty::Callback(_)) && !p.ty.inner().is_plain()).map(|p| format!("`{}`", p.c_name)).collect();
    if !borrowed.is_empty() {
        out.push(format!("{} {} borrowed for the duration of the call; nothing you pass is kept or freed.", borrowed.join(", "), if borrowed.len() == 1 { "is" } else { "are" }));
    }
    for p in &f.params {
        if let Ty::Callback(c) = p.ty.inner() {
            out.push(format!(
                "`{}` (a `{}`): the engine owns its `user_data` from the call on and calls `free_user_data` exactly once, also when the call fails.",
                p.c_name,
                abi::callback(c)
            ));
        }
    }
    if f.status {
        if f.ret != Ty::Undefined {
            if let Some(n) = c_result_note(&f.ret, "On success `*result` is") {
                out.push(n);
            }
        }
        if f.ret != Ty::Undefined {
            out.push("Returns `MARGEN_OK`, or an error status: then `*result` is left untouched, nothing needs freeing, and `margen_last_error_message()` says what went wrong.".into());
        } else {
            out.push("Returns `MARGEN_OK`, or an error status: then nothing changed, and `margen_last_error_message()` says what went wrong.".into());
        }
    } else if let Some(n) = c_result_note(&f.ret, "Returns") {
        out.push(n);
        out.push("Never fails.".into());
    } else if f.kind == FnKind::Getter {
        out.push("Returns a plain value: nothing to free. Never fails.".into());
    }
    out
}

// ---------------------------------------------------------------------------------------------------------------------
// The page

fn kind_label(m: &Member) -> &'static str {
    match m.kind {
        MemberKind::Constructor => "constructor",
        MemberKind::Attribute { readonly: true, .. } => "property, read-only",
        MemberKind::Attribute { readonly: false, .. } => "property",
        MemberKind::Operation { .. } => "method",
        MemberKind::Constant => "constant",
    }
}

fn availability_short(m: &Member) -> &'static str {
    match m.availability {
        Availability::Generated => "yes",
        Availability::Designed => "designed",
        Availability::Skipped { .. } => "no",
    }
}

/// The member sections of a page, in order.
const SECTIONS: &[&str] = &["Constructor", "Properties", "Methods", "Static members", "Constants"];

/// Links to other reference pages are written `[Node](Node.md)`; the site rewrites them to `.html`.
pub fn iface_link(api: &Api, name: &str) -> String {
    if api.interfaces.contains_key(name) {
        format!("[`{name}`]({name}.md)")
    } else {
        format!("`{name}`")
    }
}

/// Every interface a type mentions, for "see also" links.
fn mentioned(t: &Ty, out: &mut BTreeSet<String>) {
    match t {
        Ty::Interface(n) => {
            out.insert(n.clone());
        }
        Ty::Nullable(x) | Ty::Sequence(x) => mentioned(x, out),
        Ty::Union(u) => u.members.iter().for_each(|m| mentioned(m, out)),
        _ => {}
    }
}

/// Dictionaries (`true`) and enumerations (`false`) a type mentions.
fn types_used(t: &Ty, out: &mut BTreeSet<(bool, String)>) {
    match t {
        Ty::Dictionary(d) => {
            out.insert((true, d.clone()));
        }
        Ty::Enum(e) => {
            out.insert((false, e.clone()));
        }
        Ty::Nullable(x) | Ty::Sequence(x) => types_used(x, out),
        Ty::Union(u) => u.members.iter().for_each(|m| types_used(m, out)),
        _ => {}
    }
}

/// The example of a member (or interface) in a language: the hand-written one, else the one generated from the web
/// notation, with whether it was generated. `None` if there is neither.
pub fn example_in(api: &Api, lang: Lang, iface: &str, d: &Description) -> Option<(String, bool)> {
    if let Some(e) = d.examples.get(&lang) {
        return Some((e.clone(), false));
    }
    let src = d.example.as_ref()?;
    let r = Example::parse(src).ok()?.resolve(api, iface).ok()?;
    Some((r.render(api, lang), true))
}

pub fn engine_text(e: Engine) -> String {
    match e {
        Engine::None => "none; works on a DOM-only window.".into(),
        Engine::Style => "`Style` (from `margen-cssstyle`) must be in the window's engines, or this fails with `NotSupportedError`.".into(),
        Engine::Layout => "`Layout` (from `margen-boxlayout`, which also needs `Style`) must be in the window's engines, or this fails with `NotSupportedError`.".into(),
    }
}

/// One member's section.
fn member_section(docs: &Docs, lang: Lang, iface: &Interface, page: Option<&Page>, m: &Member) -> String {
    let api = &docs.api;
    let d = page.and_then(|p| p.member(&m.name));
    let mut o = String::new();
    let _ = writeln!(o, "### `{}` {{#{}}}\n", lang::member_name(lang, iface, m), m.name);
    let sigs = lang::signatures(api, lang, iface, m);
    if !sigs.is_empty() {
        let _ = writeln!(o, "```{}\n{}\n```\n", lang.code(), sigs.join("\n\n"));
    }
    if lang == Lang::Rust {
        if let Some(tr) = m.functions.first().and_then(|f| lang::rust_trait(api, f)) {
            let _ = writeln!(o, "A method of the extension trait `{tr}`: bring it into scope with `{}`.\n", lang::import_hint(lang, iface, m.functions.first(), api));
        }
    }
    let engine = member_engine(iface, m, page, d);
    match d {
        Some(d) => {
            if !d.text.is_empty() {
                let _ = writeln!(o, "{}\n", d.text);
            }
            if let Some(r) = &d.returns {
                let _ = writeln!(o, "- **Returns:** {r}");
            }
            match &d.errors {
                Some(e) => {
                    let _ = writeln!(o, "- **Errors:** {}", errors_text(lang, e));
                }
                None if m.functions.iter().any(|f| f.status) => {
                    let _ = writeln!(o, "- **Errors:** only the general ones: a wrong argument gives `TypeError`{}.", error_in(lang, "TypeError").filter(|e| e != "`TypeError`").map(|e| format!(" ({e})")).unwrap_or_default());
                }
                None => {}
            }
            let _ = writeln!(o, "- **Engine:** {}", engine_text(engine));
            for n in &d.notes {
                let _ = writeln!(o, "- **Note:** {n}");
            }
            let _ = writeln!(o);
        }
        None => {
            let _ = writeln!(o, "Not described here yet: the specification linked below says what it does.\n\n- **Engine:** {}\n", engine_text(engine));
        }
    }
    if lang == Lang::C && !m.functions.is_empty() {
        let _ = writeln!(o, "**Ownership and errors:**\n");
        for f in &m.functions {
            if m.functions.len() > 1 {
                let _ = writeln!(o, "- `{}`:", f.c_name);
                for line in c_ownership(f) {
                    let _ = writeln!(o, "  - {line}");
                }
            } else {
                for line in c_ownership(f) {
                    let _ = writeln!(o, "- {line}");
                }
            }
        }
        let _ = writeln!(o);
    }
    if let Some((code, generated)) = d.and_then(|d| example_in(api, lang, &iface.name, d)) {
        let _ = writeln!(o, "**Example**{}:\n\n```{}\n{code}\n```\n", if generated { "" } else { " (written for this language)" }, lang.code());
    }
    let mut links = vec![format!("[Specification]({})", member_spec(iface, m, d))];
    if let Some(mdn) = member_mdn(iface, m, d) {
        links.push(format!("[MDN]({mdn})"));
    }
    let _ = writeln!(o, "{} · {}\n", links.join(" · "), availability_text(lang, iface, m));
    o
}

/// The line under the title: what the page is, in the language.
fn lang_line(lang: Lang, iface: &Interface, api: &Api) -> String {
    let what = match iface.kind {
        IfaceKind::Namespace if iface.margen_only => "Output functions",
        IfaceKind::Namespace => "Namespace",
        IfaceKind::CallbackInterface => "Callback interface",
        IfaceKind::Interface => "Interface",
    };
    let import = lang::import_hint(lang, iface, iface.members.iter().find_map(|m| m.functions.first()), api);
    format!("{what} · {} · package `{}` · `{import}`", lang.title(), iface.package)
}

/// What can be called today, said plainly.
pub fn status_note(iface: &Interface) -> String {
    if iface.margen_only {
        "**Status.** Designed, not implemented: the signatures below follow the public API decided in docs/BINDINGS.md, and no binding provides them yet.".to_string()
    } else {
        "**Status.** Members marked *available* are generated in the C ABI and wrapped by every language. The bindings are tested against a test double, not yet against the real engine: examples are checked against the generated declarations, and will run in CI once the bindings run on the engine.".to_string()
    }
}

fn types_note(lang: Lang) -> &'static str {
    match lang {
        Lang::Rust => "In Rust a dictionary is a struct with `Default` (`..Default::default()` fills in the rest) and an enumeration is an enum.",
        Lang::C => "In C a dictionary is a struct passed by pointer (`NULL` means all defaults) and an enumeration is a C enum whose values are `MARGEN_<ENUM>_<VALUE>`.",
        Lang::Cpp => "In C++ a dictionary is a struct with default member values and an enumeration is an `enum class`.",
        Lang::Python => "In Python a dictionary is a `dict` whose keys are these names in snake_case (keyword arguments, for `Window`) and an enumeration is one of its strings.",
        Lang::Bun => "In JavaScript a dictionary is a plain object with these keys and an enumeration is one of its strings, as in a browser.",
    }
}

fn type_idl(api: &Api, is_dict: bool, name: &str) -> String {
    if let Some(d) = api.margen_defs.iter().find(|d| d.name == name) {
        if let Some(s) = crate::api::margen_type_decl(d) {
            return s;
        }
    }
    if is_dict {
        let mut s = format!("dictionary {name} {{\n");
        for (n, t, d, required) in api.dictionary_fields(name) {
            let _ = writeln!(s, "    {}{t} {n}{};", if required { "required " } else { "" }, d.map(|d| format!(" = {d}")).unwrap_or_default());
        }
        s.push_str("};");
        s
    } else {
        format!("enum {name} {{ {} }};", api.enum_values(name).iter().map(|v| format!("\"{v}\"")).collect::<Vec<_>>().join(", "))
    }
}

/// The reference page of one interface in one language.
pub fn interface_page(docs: &Docs, lang: Lang, iface: &Interface) -> String {
    let api = &docs.api;
    let page = docs.reference.pages.get(&iface.name);
    let mut o = String::new();
    let tname = lang::type_name(lang, &iface.name);
    let title = if tname == iface.name || iface.kind == IfaceKind::Namespace { iface.name.clone() } else { format!("{} ({tname})", iface.name) };
    let _ = writeln!(o, "# {title}\n\n{}\n", lang_line(lang, iface, api));
    match page {
        Some(p) if !p.intro.text.is_empty() => {
            let _ = writeln!(o, "{}\n", p.intro.text);
        }
        _ => {
            let _ = writeln!(o, "Not described here yet: the specification linked below says what it is. Its members, their signatures in {} and whether each is available are listed below.\n", lang.title());
        }
    }
    if let Some((code, _)) = page.and_then(|p| example_in(api, lang, &iface.name, &p.intro)) {
        let _ = writeln!(o, "```{}\n{code}\n```\n", lang.code());
    }
    let _ = writeln!(o, "| | |\n|---|---|");
    let ancestors = api.ancestors(&iface.name);
    if !ancestors.is_empty() {
        let _ = writeln!(o, "| Inherits from | {} |", ancestors.iter().map(|a| iface_link(api, a)).collect::<Vec<_>>().join(" → "));
    }
    let children = api.children(&iface.name);
    if !children.is_empty() {
        let shown: Vec<String> = children.iter().take(12).map(|c| iface_link(api, c)).collect();
        let more = if children.len() > 12 { format!(" and {} more", children.len() - 12) } else { String::new() };
        let _ = writeln!(o, "| Inherited by | {}{more} |", shown.join(", "));
    }
    let _ = writeln!(o, "| Package | `{}` |", iface.package);
    if let Some(g) = iface.group {
        let info = groups::info(g);
        let _ = writeln!(o, "| C ABI | group `{}`, header `margen/{}.h`, crate `{}` |", info.name, info.name, info.crate_name);
    }
    let _ = writeln!(o, "| Engine | {} |", page.map(|p| p.engine).unwrap_or(Engine::None).label());
    let (spec, spec_title) = interface_spec(iface, page);
    let _ = writeln!(o, "| Specification | [{spec_title}]({spec}) |");
    if let Some(mdn) = interface_mdn(iface, page) {
        let _ = writeln!(o, "| MDN | [{}]({mdn}) |", iface.name);
    }
    let (available, total, described) = counts(docs, iface);
    if iface.margen_only {
        let _ = writeln!(o, "| Status | designed, not implemented yet |");
    } else {
        let _ = writeln!(o, "| Available | {available} of {total} members |");
    }
    let _ = writeln!(o, "| Described | {described} of {total} members |\n\n{}\n", status_note(iface));

    let mut ordered: Vec<&Member> = Vec::new();
    for s in SECTIONS {
        ordered.extend(iface.members.iter().filter(|m| m.kind.section() == *s && !matches!(m.availability, Availability::Skipped { .. })));
    }
    if !ordered.is_empty() {
        let _ = writeln!(o, "## Members\n\n| Member | Kind | Engine | Available | Summary |\n|---|---|---|---|---|");
        for m in &ordered {
            let d = page.and_then(|p| p.member(&m.name));
            let summary = d.map(|d| d.summary()).unwrap_or_default().replace('|', "\\|");
            let _ = writeln!(o, "| [`{}`](#{}) | {} | {} | {} | {summary} |", lang::member_name(lang, iface, m), m.name, kind_label(m), member_engine(iface, m, page, d).label(), availability_short(m));
        }
        let _ = writeln!(o);
    }
    for s in SECTIONS {
        let ms: Vec<&&Member> = ordered.iter().filter(|m| m.kind.section() == *s).collect();
        if ms.is_empty() {
            continue;
        }
        let _ = writeln!(o, "## {s}\n");
        for m in ms {
            o.push_str(&member_section(docs, lang, iface, page, m));
        }
    }
    let mut used: BTreeSet<(bool, String)> = BTreeSet::new();
    let mut see_also: BTreeSet<String> = BTreeSet::new();
    for m in &ordered {
        for f in &m.functions {
            types_used(&f.ret, &mut used);
            mentioned(&f.ret, &mut see_also);
            for p in &f.params {
                types_used(&p.ty, &mut used);
                mentioned(&p.ty, &mut see_also);
            }
        }
    }
    if !used.is_empty() {
        let _ = writeln!(o, "## Dictionaries and enumerations {{#types}}\n\nThe option bags and string enumerations the members above take or return. {}\n", types_note(lang));
        for (is_dict, name) in &used {
            let _ = writeln!(o, "### `{name}` {{#type-{name}}}\n\n```webidl\n{}\n```\n", type_idl(api, *is_dict, name));
            if lang == Lang::C && *is_dict && api.model().dictionaries.contains_key(name) {
                let c = abi::dict(name);
                let mut s = format!("typedef struct {c} {{\n    size_t struct_size;\n");
                for (t, n, note, _) in emit_c::dict_fields(api.model(), name) {
                    let note = if note.is_empty() { String::new() } else { format!(" /* {note} */") };
                    let _ = writeln!(s, "    {t} {n};{note}");
                }
                let _ = write!(s, "}} {c};\n\nvoid {c}_default({c}* out);");
                let _ = writeln!(o, "```c\n{s}\n```\n\nFill it with `{c}_default(&value)` first: that sets `struct_size` and every default; then set the members you need.\n");
            }
        }
    }
    see_also.remove(&iface.name);
    let see: Vec<String> = see_also.iter().filter(|n| api.interfaces.contains_key(*n)).map(|n| iface_link(api, n)).collect();
    if !see.is_empty() {
        let _ = writeln!(o, "## See also {{#see-also}}\n\n{}\n", see.join(", "));
    }
    let skipped: Vec<&Member> = iface.members.iter().filter(|m| matches!(m.availability, Availability::Skipped { .. })).collect();
    if !skipped.is_empty() {
        let _ = writeln!(
            o,
            "## Not available {{#not-available}}\n\nThe web platform defines these members of `{}`, but Margen does not expose them. The reasons are margen-bindgen's, from its coverage report.\n\n| Member | Why |\n|---|---|",
            iface.name
        );
        for m in skipped {
            if let Availability::Skipped { reason, detail } = &m.availability {
                let _ = writeln!(o, "| `{}` | {reason}: {} |", m.name, detail.replace('|', "\\|"));
            }
        }
        let _ = writeln!(o);
    }
    o
}

/// (available, total, described) members of an interface.
pub fn counts(docs: &Docs, i: &Interface) -> (usize, usize, usize) {
    let page = docs.reference.pages.get(&i.name);
    let avail = i.members.iter().filter(|m| m.availability.is_generated()).count();
    let described = i.members.iter().filter(|m| page.and_then(|p| p.member(&m.name)).is_some()).count();
    (avail, i.members.len(), described)
}

pub fn summary_of(docs: &Docs, i: &Interface) -> String {
    docs.reference.pages.get(&i.name).map(|p| p.intro.summary()).filter(|s| !s.is_empty()).unwrap_or_else(|| "Not described yet.".into()).replace('|', "\\|")
}

/// The reference index of one language: every interface by package, with availability and description coverage.
pub fn reference_index(docs: &Docs, lang: Lang) -> String {
    let api = &docs.api;
    let mut o = String::new();
    let _ = writeln!(
        o,
        "# Reference\n\nEvery interface Margen exposes, in {}. Each page lists every member with its signature, what it does, the errors it raises, the engine it needs and whether it is available today. The descriptions are written once for all five languages; [coverage](coverage.md) says how far they reach so far.\n",
        lang.title()
    );
    let _ = writeln!(o, "## Margen's own API {{#margen}}\n\nThe parts of the public API the web does not define: the window you create, the engines it runs and the output functions. Designed, not implemented yet.\n\n| Interface | Package | Summary |\n|---|---|---|");
    for i in api.interfaces.values().filter(|i| i.margen_only) {
        let _ = writeln!(o, "| {} | `{}` | {} |", iface_link(api, &i.name), i.package, summary_of(docs, i));
    }
    let _ = writeln!(o);
    for g in groups::all().skip(1) {
        let info = groups::info(g);
        let list: Vec<&Interface> = api.interfaces.values().filter(|i| i.group == Some(g)).collect();
        if list.is_empty() {
            continue;
        }
        let _ = writeln!(
            o,
            "## {} {{#group-{}}}\n\nPackage `{}` (crate `{}`, C header `margen/{}.h`).\n\n| Interface | Available | Described | Summary |\n|---|---|---|---|",
            info.title,
            info.name,
            crate::api::package_of_group(g),
            info.crate_name,
            info.name
        );
        for i in list {
            let (avail, total, described) = counts(docs, i);
            let _ = writeln!(o, "| {} | {avail} of {total} | {described} | {} |", iface_link(api, &i.name), summary_of(docs, i));
        }
        let _ = writeln!(o);
    }
    o
}

/// The members a reader can call: available ones, and the designed Margen-only ones.
fn callable(i: &Interface) -> Vec<&Member> {
    i.members.iter().filter(|m| !matches!(m.availability, Availability::Skipped { .. })).collect()
}

/// (described, callable) members over the whole API.
pub fn coverage_totals(docs: &Docs) -> (usize, usize) {
    let mut desc = 0;
    let mut all = 0;
    for i in docs.api.interfaces.values() {
        let page = docs.reference.pages.get(&i.name);
        let c = callable(i);
        all += c.len();
        desc += c.iter().filter(|m| page.and_then(|p| p.member(&m.name)).is_some()).count();
    }
    (desc, all)
}

/// The coverage page: how much of the API the descriptions cover.
pub fn coverage_page(docs: &Docs) -> String {
    let api = &docs.api;
    let mut full = Vec::new();
    let mut partial = Vec::new();
    let mut none = Vec::new();
    for i in api.interfaces.values() {
        let page = docs.reference.pages.get(&i.name);
        let c = callable(i);
        let desc = c.iter().filter(|m| page.and_then(|p| p.member(&m.name)).is_some()).count();
        let row = (i.name.clone(), desc, c.len());
        if page.is_some() && desc == c.len() {
            full.push(row);
        } else if page.is_some() || desc > 0 {
            partial.push(row);
        } else {
            none.push(row);
        }
    }
    let (all_desc, all) = coverage_totals(docs);
    let mut o = String::new();
    let _ = writeln!(
        o,
        "# Coverage\n\nHow much of the API the descriptions in `docs/reference` cover. Every interface has a page in every language with every member's signature, availability and specification link; this page counts the members that also have a description of our own. {all_desc} of the {all} members you can call are described ({:.0}%), across {} fully described interfaces.\n",
        if all == 0 { 0.0 } else { all_desc as f64 * 100.0 / all as f64 },
        full.len()
    );
    let table = |o: &mut String, title: &str, id: &str, rows: &[(String, usize, usize)], intro: &str| {
        let _ = writeln!(o, "## {title} {{#{id}}}\n\n{intro}\n\n| Interface | Described |\n|---|---|");
        for (n, d, t) in rows {
            let _ = writeln!(o, "| [`{n}`]({n}.md) | {d} of {t} |");
        }
        let _ = writeln!(o);
    };
    table(&mut o, "Fully described", "full", &full, "Every member you can call has a description, its engine, its errors and, nearly always, an example.");
    table(&mut o, "Partly described", "partial", &partial, "The interface has a page of descriptions; some of its members do not yet.");
    table(&mut o, "Signatures only", "signatures-only", &none, "Signatures, availability and specification links, for now.");
    o
}
