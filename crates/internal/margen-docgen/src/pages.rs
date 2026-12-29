//! Facts about a member that both the site ([`crate::refpages`]) and the editor files ([`crate::editor`]) need: where
//! it is specified, which engine it needs, how its errors are named in a language, and who owns what in C.

use crate::api::{Api, IfaceKind, Interface, Member, MemberKind};
use crate::example::Example;
use crate::lang::Lang;
use crate::reference::{Description, Engine, Page};
use crate::Docs;
use margen_bindgen::abi;
use margen_bindgen::groups;
use margen_bindgen::plan::{FnKind, Function};
use margen_bindgen::types::Ty;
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

/// The engine a member needs: the writer's, else geometry needs Layout and animations need Animations, else the page's.
pub fn member_engine(iface: &Interface, m: &Member, page: Option<&Page>, d: Option<&Description>) -> Engine {
    if let Some(e) = d.and_then(|d| d.engine) {
        return e;
    }
    // Rectangles, points and matrices are in this group too, but you make those yourself: they are only numbers.
    let geometry = |m: &Member| m.functions.first().is_some_and(|f| groups::info(f.group).name == "cssom_view");
    // So are those of SVG, whose members that need layout say so in their descriptions.
    if !iface.margen_only && geometry(m) && !iface.name.starts_with("SVG") && !iface.members.iter().any(|m| m.name == "constructor" && geometry(m)) {
        return Engine::Layout;
    }
    // An event about an animation can be made and read in any window.
    let animated = m.functions.first().is_some_and(|f| groups::info(f.group).name == "web_animations");
    if !iface.margen_only && animated && !iface.name.ends_with("Event") {
        return Engine::Animations;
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

/// The errors a sentence names: `InvalidCharacterError`, or `MARGEN_INVALID_CHARACTER_ERR` in C.
pub fn errors_in(lang: Lang, text: &str) -> Vec<String> {
    let words = text.split('`').skip(1).step_by(2).map(|c| c.rsplit('.').next().unwrap_or(c));
    let is_error = |w: &&str| if lang == Lang::C { w.starts_with("MARGEN_") } else { w.ends_with("Error") && !w.contains(':') };
    words.filter(is_error).map(String::from).collect()
}

/// The number of an error, by its name in a language. The errors that Python and JavaScript have themselves have none.
pub fn error_code(docs: &Docs, lang: Lang, name: &str) -> Option<String> {
    let web = name.trim_start_matches("DOM");
    if matches!(lang, Lang::Python | Lang::Bun) && matches!(web, "TypeError" | "ValueError" | "RangeError") {
        return None;
    }
    let c = ERROR_NAMES.iter().find(|(n, _)| *n == web)?.1;
    docs.library.codes.iter().find(|(code, _)| code == c).map(|(_, number)| number.clone())
}

/// The writer's error text, with each DOMException named as the language reports it.
pub fn errors_text(lang: Lang, text: &str) -> String {
    let mut out = String::new();
    for (n, part) in text.split('`').enumerate() {
        match error_in(lang, part).filter(|_| n % 2 == 1) {
            Some(e) => out.push_str(&e),
            None if n % 2 == 1 => {
                let _ = write!(out, "`{part}`");
            }
            None => out.push_str(part),
        }
    }
    out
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
// Examples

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
