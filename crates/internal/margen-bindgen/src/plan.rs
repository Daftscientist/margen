//! The binding plan: for every interface of the bound set, which C functions exist, in which group, and how each calls
//! WebCore; and for every member that is not generated, why.

use crate::groups::{self, Group, RUNTIME};
use crate::idl::{Argument, ExtAttrs, MemberKind, Special, Type, Value};
use crate::model::{self, IMember, InterfaceKind, Model};
use crate::naming;
use crate::types::{self, resolve, Skip, SkipKind, Ty};
use std::collections::{BTreeMap, BTreeSet};

#[derive(Clone, Debug)]
pub struct Param {
    pub idl_name: String,
    pub c_name: String,
    pub ty: Ty,
    pub optional: bool,
    pub default: Option<Value>,
    pub variadic: bool,
    /// The C type leaves out members of a WebIDL union that are outside the bound API set (`(double or CSSNumericValue)`
    /// is a double), so the glue converts the value to the full type WebCore takes (`widen` in MargenGlue.h).
    pub narrowed: bool,
}

impl Param {
    /// An optional argument whose absence the C caller expresses with a null value (see docs/BINDINGS.md, section 3).
    pub fn omittable(&self) -> bool {
        self.optional && !(self.ty.is_plain() && self.default.is_some())
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum FnKind {
    Getter,
    Setter,
    Operation,
    Constructor,
}

/// A context argument the C++ implementation takes first (`[CallWith=...]`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Ctx {
    ScriptExecutionContext,
    Document,
    /// `[CallWith=EntryDocument]`: WebCore takes a `Document*`.
    EntryDocument,
}

/// How the glue calls WebCore.
#[derive(Clone, Debug)]
pub enum Call {
    /// `impl.name(leading..., ctx..., args...)`, or `WebCore::By::name(impl, ...)` with `[ImplementedBy]`.
    Method { name: String, implemented_by: Option<String>, leading: Vec<String> },
    /// `WebCore::Class::name(ctx..., args...)`.
    Static { class: String, name: String },
    /// `WebCore::Class::create(ctx..., args...)`.
    Create { class: String },
    /// A hand-written function in `MargenGlue.h`: `margen::glue::name(impl, args...)`.
    Glue { name: String },
}

/// What a member needs besides the DOM and styles. Either way the call can fail for a document of a window, so the function
/// returns a status.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Geometry {
    /// The document's layout, which the Layout engine keeps up to date.
    Layout,
    /// Something the Layout engine does not do yet; the text says what. The function fails instead of giving the answer of a
    /// document that is not displayed.
    RenderTree(&'static str),
    /// What is at a point (the parameters `x` and `y`), which the Layout engine does not find yet either. Outside the
    /// viewport the answer is known without looking: nothing.
    HitTest,
}

/// Members that only mean something where the document's animations run, by interface: they fail for a document whose window
/// does not have the Animations engine. An object that can only come from one of them (an `Animation`, a timeline) needs no
/// check of its own, and the events can be made anywhere, as on the web.
const ANIMATIONS: &[(&str, &[&str])] = &[
    ("Element", &["animate", "getAnimations"]),
    ("Document", &["timeline", "getAnimations"]),
    ("ShadowRoot", &["getAnimations"]),
    ("Animation", &["constructor"]),
    ("KeyframeEffect", &["constructor"]),
    ("DocumentTimeline", &["constructor"]),
    ("ScrollTimeline", &["constructor"]),
    ("ViewTimeline", &["constructor"]),
];

/// Attributes of type `CSSNumberish?`, a number of milliseconds or a CSS Typed OM object. The C API gives the number. The
/// object, a percentage of a scroll-driven timeline, has no form in C: the getter fails with `NotSupportedError` for it.
const NUMBERS: &[(&str, &[&str])] = &[
    ("Animation", &["startTime", "currentTime"]),
    ("AnimationTimeline", &["currentTime", "duration"]),
    ("AnimationPlaybackEvent", &["currentTime", "timelineTime"]),
];

/// The calling convention of x86-64 returns `margen_optional_f64` in two kinds of register, of which foreign function
/// interfaces like `bun:ffi` read one. Written through a pointer it can be read by all.
fn is_optional_double(t: &Ty) -> bool {
    matches!(t, Ty::Nullable(x) if matches!(**x, Ty::Float { .. }))
}

fn listed(table: &[(&str, &[&str])], iface: &str, member: &str) -> bool {
    table.iter().any(|(i, members)| *i == iface && members.contains(&member))
}

#[derive(Clone, Debug)]
pub struct Function {
    pub c_name: String,
    pub iface: String,
    /// The IDL member name (`constructor` for constructors, `toString` for stringifiers).
    pub idl_name: String,
    pub group: Group,
    pub kind: FnKind,
    pub is_static: bool,
    /// The IDL text, for the header comment.
    pub idl: String,
    pub ctx: Vec<Ctx>,
    /// The function takes a leading `margen_document* document` (context needed and no node to take it from).
    pub explicit_document: bool,
    pub params: Vec<Param>,
    pub ret: Ty,
    /// Returns `margen_status`, with the result in a final out parameter.
    pub status: bool,
    pub call: Call,
    pub result_field: Option<String>,
    pub return_value_arg: Option<usize>,
    /// `[EnabledBySetting]`: the `settingsValues()` fields that must all be true (`A&B`), or any (`A|B`).
    pub setting: Option<(Vec<String>, bool)>,
    /// The member reads or changes what only layout or a render tree knows.
    pub geometry: Option<Geometry>,
    /// `[Conditional]` features that are on (the glue checks them at compile time).
    pub conditional: Vec<String>,
    /// The C function was renamed to avoid a collision; the header says so.
    pub renamed_from: Option<String>,
}

impl Function {
    /// The value is a moment (`Date?` in the IDL): a number in C, C++ and Rust, a date in JavaScript and Python.
    pub fn is_date(&self) -> bool {
        self.iface == "HTMLInputElement" && self.idl_name == "valueAsDate"
    }

    /// The member needs the document's animations to run (see `ANIMATIONS`).
    pub fn needs_animations(&self) -> bool {
        // A copy of an effect is made without a document: whatever the effect came from had the engine.
        let is_copy = self.kind == FnKind::Constructor && !self.explicit_document;
        listed(ANIMATIONS, &self.iface, &self.idl_name) && !is_copy
    }

    /// The result is a `CSSNumberish` of which the C API gives the number (see `NUMBERS`).
    pub fn is_number(&self) -> bool {
        self.kind == FnKind::Getter && listed(NUMBERS, &self.iface, &self.idl_name)
    }
}

#[derive(Clone, Debug)]
pub struct SkippedMember {
    pub member: String,
    pub skip: Skip,
}

#[derive(Clone, Debug, Default)]
pub struct InterfaceReport {
    pub name: String,
    pub file: String,
    pub group: Option<Group>,
    /// Generated functions per group (members that moved up are counted in their new group).
    pub functions: Vec<(String, Group)>,
    pub constants: usize,
    pub skipped: Vec<SkippedMember>,
    /// The whole interface is not generated.
    pub interface_skip: Option<Skip>,
}

/// The whole plan.
pub struct Plan {
    pub functions: Vec<Function>,
    pub reports: Vec<InterfaceReport>,
    /// Interfaces with a handle type, by group.
    pub handle_types: BTreeMap<Group, Vec<String>>,
    /// Constants: (interface, IDL name, C macro, C type, value).
    pub constants: Vec<(String, String, String, Ty, Value, Group)>,
    /// Every type used in a C signature, with the directions it is used in (`true` = output).
    pub used: BTreeMap<Ty, BTreeSet<bool>>,
    /// Dictionary members that could not be bound: (dictionary, member, reason).
    pub dictionary_skips: Vec<(String, String, Skip)>,
}

/// Members that WebKit's JavaScript bindings implement with hand-written C++ (or whose `ForBindings` C++ went with
/// JavaScript), implemented instead by hand-written functions in `MargenGlue.h`.
const GLUE_OVERRIDES: &[(&str, &str, &str)] = &[
    ("Document", "URL", "documentURL"),
    ("Document", "documentURI", "documentURL"),
    ("EventTarget", "addEventListener", "addEventListener"),
    ("EventTarget", "removeEventListener", "removeEventListener"),
    ("EventTarget", "dispatchEvent", "dispatchEvent"),
    ("Element", "shadowRoot", "openShadowRoot"),
    ("Event", "composedPath", "composedPath"),
    ("FormData", "get", "formDataValue"),
    ("FormData", "getAll", "formDataValues"),
    ("FormData", "keys", "formDataNames"),
    ("FormData", "values", "allFormDataValues"),
    ("HTMLDocument", "namedItem", "documentNamedItem"),
    ("HTMLInputElement", "valueAsDate", "inputValueAsDate"),
];

/// Results that are narrower in this API than in the IDL, because the rest cannot come up: a document without frames has no
/// window to name, and a program cannot choose a file (the entry of a file input has the file's name for its value, as in
/// the forms that WebKit sends as text).
const NARROWER_RESULTS: &[(&str, &str, &str)] = &[
    ("FormData", "get", "USVString?"),
    ("FormData", "getAll", "sequence<USVString>"),
    ("HTMLDocument", "namedItem", "(Element or HTMLCollection)?"),
];

fn narrower_result(iface: &str, member: &str) -> Option<Type> {
    let text = NARROWER_RESULTS.iter().find(|(i, m, _)| *i == iface && *m == member)?.2;
    Some(type_from(text))
}

/// The IDL type that `text` spells.
fn type_from(text: &str) -> Type {
    let definitions = crate::idl::parse(&format!("typedef {text} X;"), "plan.rs", &Default::default()).expect("a type of WebIDL");
    match definitions.into_iter().next().map(|d| d.kind) {
        Some(crate::idl::DefKind::Typedef { ty }) => ty,
        _ => unreachable!("a typedef was written"),
    }
}

/// The interfaces with `iterable<name, value>`, whose names and values have functions: `keys()` and `values()`, in the same
/// order.
const PAIRS: &[&str] = &["FormData"];

pub fn has_pairs(iface: &str) -> bool {
    PAIRS.contains(&iface)
}

/// Settings that are on in every document: WebCore's own default is on, and no window turns them off. An interface behind
/// one needs no check, which matters for one that has no document to ask.
const ALWAYS_ON: &[&str] = &["CommandAttributesEnabled"];

const NO_SCROLLING: Geometry = Geometry::RenderTree("the Layout engine does not scroll");

/// The members that need the document laid out (CSSOM View), by interface.
const GEOMETRY: &[(&str, &[&str], Geometry)] = &[
    (
        "Element",
        &[
            "getClientRects",
            "getBoundingClientRect",
            "clientTop",
            "clientLeft",
            "clientWidth",
            "clientHeight",
            "scrollWidth",
            "scrollHeight",
        ],
        Geometry::Layout,
    ),
    ("HTMLElement", &["offsetParent", "offsetTop", "offsetLeft", "offsetWidth", "offsetHeight"], Geometry::Layout),
    ("Element", &["scroll", "scrollTo", "scrollBy", "scrollIntoView", "scrollIntoViewIfNeeded"], NO_SCROLLING),
    ("Element", &["checkVisibility"], Geometry::RenderTree("the Layout engine does not answer visibility checks")),
    ("Element", &["currentCSSZoom"], Geometry::RenderTree("the Layout engine does not answer the zoom of an element")),
    ("HTMLImageElement", &["x", "y"], Geometry::RenderTree("the Layout engine does not answer the position of an image; use getBoundingClientRect()")),
    ("Range", &["getClientRects", "getBoundingClientRect"], Geometry::RenderTree("the Layout engine does not answer the rectangles of a range")),
    ("Document", &["elementFromPoint", "elementsFromPoint", "caretPositionFromPoint"], Geometry::HitTest),
    ("ShadowRoot", &["elementFromPoint", "elementsFromPoint"], Geometry::HitTest),
    // SVG. The length of a shape and a point on it come from its attributes and its style (SVGGeometryElement), without
    // layout.
    ("SVGGraphicsElement", &["getBBox", "getCTM", "getScreenCTM"], Geometry::Layout),
    (
        "SVGTextContentElement",
        &[
            "getNumberOfChars",
            "getComputedTextLength",
            "getSubStringLength",
            "getStartPositionOfChar",
            "getEndPositionOfChar",
            "getExtentOfChar",
            "getRotationOfChar",
            "getCharNumAtPosition",
        ],
        Geometry::Layout,
    ),
    ("SVGSVGElement", &["getIntersectionList", "getEnclosureList", "checkIntersection", "checkEnclosure"], Geometry::Layout),
    ("SVGGeometryElement", &["isPointInFill", "isPointInStroke"], Geometry::RenderTree("what is inside a shape is known to the painting code only")),
];

/// `scrollTop` and `scrollLeft` can be read (0: nothing is scrolled) but not set.
const SCROLL_POSITION: &[&str] = &["scrollTop", "scrollLeft"];

fn geometry(iface: &str, member: &str, kind: FnKind) -> Option<Geometry> {
    if iface == "Element" && SCROLL_POSITION.contains(&member) {
        return Some(if kind == FnKind::Setter { NO_SCROLLING } else { Geometry::Layout });
    }
    GEOMETRY.iter().find(|(i, members, _)| *i == iface && members.contains(&member)).map(|(_, _, g)| *g)
}

/// Members the IDL declares but Margen's engine does not implement: their C++ went with the parts of WebKit Margen removed
/// (timers, the HTML fragment parser entry points). Checked against WebCore's headers by the glue syntax check; each is
/// reported in COVERAGE.md.
const NOT_IN_ENGINE: &[(&str, &str, &str)] = &[
    ("AbortSignal", "timeout", "AbortSignal::timeout is gone (it needs the timer machinery)"),
    ("Document", "parseHTMLUnsafe", "Document::parseHTMLUnsafe is gone"),
    ("Document", "open", "document.open went with script-driven parsing (Document::openForBindings is gone)"),
    ("HTMLScriptElement", "async", "scripts do not run, so HTMLScriptElement keeps no loading state"),
    ("HTMLScriptElement", "src", "scripts do not run, so HTMLScriptElement keeps no loading state"),
    ("HTMLScriptElement", "crossOrigin", "scripts do not run, so HTMLScriptElement keeps no loading state"),
    ("HTMLScriptElement", "referrerPolicy", "scripts do not run, so HTMLScriptElement keeps no loading state"),
    ("HTMLScriptElement", "fetchPriority", "scripts do not run, so HTMLScriptElement keeps no loading state"),
    ("HTMLScriptElement", "blocking", "scripts do not run, so HTMLScriptElement keeps no loading state"),
    ("HTMLScriptElement", "supports", "scripts do not run, so HTMLScriptElement keeps no loading state"),
    // Document members whose C++ is in WebKit's page runtime (page/DocumentPageRuntime.cpp), which no crate compiles: they
    // need a page, its editor, its focus controller or the network's cookie store.
    ("Document", "cookie", "document.cookie needs the network's cookie store (DocumentPageRuntime.cpp, not in the engine)"),
    ("Document", "referrer", "document.referrer comes from the page's navigation (Document::referrerForBindings, in DocumentPageRuntime.cpp, not in the engine)"),
    ("Document", "lastModified", "document.lastModified comes from the page's response (DocumentPageRuntime.cpp, not in the engine)"),
    ("Document", "hasFocus", "document.hasFocus() needs a page's focus controller (DocumentPageRuntime.cpp, not in the engine)"),
    ("Document", "execCommand", "editing commands need a page's editor (DocumentPageRuntime.cpp, not in the engine)"),
    ("Document", "queryCommandEnabled", "editing commands need a page's editor (DocumentPageRuntime.cpp, not in the engine)"),
    ("Document", "queryCommandIndeterm", "editing commands need a page's editor (DocumentPageRuntime.cpp, not in the engine)"),
    ("Document", "queryCommandState", "editing commands need a page's editor (DocumentPageRuntime.cpp, not in the engine)"),
    ("Document", "queryCommandSupported", "editing commands need a page's editor (DocumentPageRuntime.cpp, not in the engine)"),
    ("Document", "queryCommandValue", "editing commands need a page's editor (DocumentPageRuntime.cpp, not in the engine)"),
    // The clock of SVG's own animations (SMIL), which do not run (docs/STUBS.md, "SVG drawing").
    ("SVGSVGElement", "pauseAnimations", NO_SMIL),
    ("SVGSVGElement", "unpauseAnimations", NO_SMIL),
    ("SVGSVGElement", "animationsPaused", NO_SMIL),
    ("SVGSVGElement", "getCurrentTime", NO_SMIL),
    ("SVGSVGElement", "setCurrentTime", NO_SMIL),
    ("SVGAnimationElement", "getStartTime", NO_SMIL),
    ("SVGAnimationElement", "getCurrentTime", NO_SMIL),
    ("SVGAnimationElement", "getSimpleDuration", NO_SMIL),
    ("SVGScriptElement", "async", "scripts do not run, so nothing says when one would; the content attribute can be read"),
    ("SVGAnimationElement", "beginElement", NO_SMIL),
    ("SVGAnimationElement", "beginElementAt", NO_SMIL),
    ("SVGAnimationElement", "endElement", NO_SMIL),
    ("SVGAnimationElement", "endElementAt", NO_SMIL),
    // Members of SVG 1.1 that SVG 2 took out. They go with interfaces that this API does not have either: SVGPathSeg,
    // SVGViewSpec, SVGFontElement and SVGTRefElement (docs/DECISIONS.md, "The SVG DOM is complete").
    ("SVGPathElement", "getPathSegAtLength", GONE_IN_SVG_2),
    ("SVGSVGElement", "currentView", GONE_IN_SVG_2),
    ("SVGSVGElement", "useCurrentView", GONE_IN_SVG_2),
];

const GONE_IN_SVG_2: &str = "SVG 2 removed it, and browsers do not have it";

const NO_SMIL: &str = "SVG's own animations (SMIL) do not run in Margen, so they have no clock";

/// Attributes whose getter the engine implements but whose setter it does not, for the same reason as NOT_IN_ENGINE:
/// only the getter is generated.
const SETTER_NOT_IN_ENGINE: &[(&str, &str, &str)] = &[(
    "Document",
    "domain",
    "setting document.domain needs a page's security origin (Document::setDomain, in DocumentPageRuntime.cpp, not in the engine)",
)];

/// Members marked `[Custom...]` only because of JavaScript-engine optimisations (DOMJIT); the C++ method exists and is
/// called like any other.
const CUSTOM_IGNORED: &[(&str, &str)] = &[("Node", "nodeType")];

fn custom_ignored(iface: &str, member: &str) -> bool {
    CUSTOM_IGNORED.iter().any(|(i, m)| *i == iface && *m == member)
}

fn glue_override(iface: &str, member: &str) -> Option<&'static str> {
    GLUE_OVERRIDES.iter().find(|(i, m, _)| *i == iface && *m == member).map(|(_, _, g)| *g)
}

pub fn prefix(iface: &str) -> String {
    format!("margen_{}", naming::snake(iface))
}

/// Builds the plan for every interface of the bound set.
pub fn build(m: &Model) -> Plan {
    let mut plan = Plan {
        functions: Vec::new(),
        reports: Vec::new(),
        handle_types: BTreeMap::new(),
        constants: Vec::new(),
        used: BTreeMap::new(),
        dictionary_skips: Vec::new(),
    };
    for name in model::bound_interfaces(m) {
        let report = plan_interface(m, &name, &mut plan);
        plan.reports.push(report);
    }
    resolve_collisions(m, &mut plan);
    collect_used(m, &mut plan);
    plan
}

fn is_node(m: &Model, iface: &str) -> bool {
    iface == "Node" || m.is_ancestor("Node", iface)
}

fn plan_interface(m: &Model, name: &str, plan: &mut Plan) -> InterfaceReport {
    let iface = &m.interfaces[name];
    let file = iface.file.clone().unwrap_or_default();
    let group = groups::group_of_file(&file);
    let mut report = InterfaceReport { name: name.to_string(), file: file.clone(), group, ..Default::default() };
    let Some(home) = group else { return report };

    if let Some(c) = iface.ext.get("Conditional") {
        if let Some(f) = m.conditional_unmet(c) {
            report.interface_skip = Some(Skip::new(SkipKind::FeatureOff, format!("interface needs ENABLE({f})")));
            return report;
        }
    }
    // The parent chain must be bound and in this group or a lower one.
    for a in m.ancestors(name) {
        match m.group_of_name(&a) {
            Some(g) if g <= home => {}
            Some(g) => {
                report.interface_skip = Some(Skip::new(SkipKind::OutsideSet, format!("ancestor {a} is in the higher group {}", groups::info(g).name)));
                return report;
            }
            None => {
                report.interface_skip = Some(Skip::new(SkipKind::OutsideSet, format!("ancestor {a} ({})", m.file_of(&a).unwrap_or("?"))));
                return report;
            }
        }
    }
    if iface.kind != InterfaceKind::Namespace {
        plan.handle_types.entry(home).or_default().push(name.to_string());
    }
    if iface.kind == InterfaceKind::CallbackInterface || name == "EventListener" {
        // Its operations are implemented by the caller; `margen_<name>_new` is emitted with the handle type. Its constants
        // (NodeFilter.SHOW_ELEMENT, ...) are generated like any interface's.
        for im in &iface.members {
            if let MemberKind::Const { ty, name: cname, value } = &im.member.kind {
                match resolve(m, ty, &im.member.ext, false) {
                    Ok(t) => {
                        report.constants += 1;
                        let g = home.max(groups::group_of_file(&im.file).unwrap_or(home));
                        plan.constants.push((name.to_string(), cname.clone(), format!("MARGEN_{}_{}", naming::upper_snake(name), cname), t, value.clone(), g));
                    }
                    Err(s) => report.skipped.push(SkippedMember { member: describe(&im.member.kind), skip: s }),
                }
            }
        }
        return report;
    }
    if iface.ext.has("LegacyFactoryFunction") {
        report.skipped.push(SkippedMember {
            member: format!("new {}(...)", iface.ext.get("LegacyFactoryFunction").unwrap_or("").split('(').next().unwrap_or("")),
            skip: Skip::new(SkipKind::NotExposed, "legacy factory function; create the element with document.createElement"),
        });
    }
    let iface_setting = iface.ext.get("EnabledBySetting").filter(|s| is_node(m, name) || !ALWAYS_ON.contains(s)).map(str::to_string);

    // Overloads: operations (and constructors) sharing a name, in declaration order.
    let mut overload_index: BTreeMap<(String, bool), usize> = BTreeMap::new();
    let mut overload_count: BTreeMap<(String, bool), usize> = BTreeMap::new();
    for im in &iface.members {
        match &im.member.kind {
            MemberKind::Operation { name, is_static, .. } if !name.is_empty() => *overload_count.entry((name.clone(), *is_static)).or_default() += 1,
            MemberKind::Constructor { .. } => *overload_count.entry(("constructor".into(), true)).or_default() += 1,
            _ => {}
        }
    }

    for im in &iface.members {
        let mname = model::member_name(&im.member.kind).to_string();
        let desc = describe(&im.member.kind);
        let skip = |report: &mut InterfaceReport, s: Skip| report.skipped.push(SkippedMember { member: describe(&im.member.kind), skip: s });
        let Some(fgroup) = groups::group_of_file(&im.file) else {
            skip(&mut report, Skip::new(SkipKind::FileOutsideSet, im.file.clone()));
            continue;
        };
        let mut ext = im.member.ext.clone();
        if let Some(s) = &iface_setting {
            if !ext.has("EnabledBySetting") {
                ext.0.push(("EnabledBySetting".into(), Some(s.clone())));
            }
        }
        if let Some(c) = ext.get("Conditional") {
            if let Some(f) = m.conditional_unmet(c) {
                skip(&mut report, Skip::new(SkipKind::FeatureOff, format!("needs ENABLE({f})")));
                continue;
            }
        }
        if let Some((_, _, why)) = NOT_IN_ENGINE.iter().find(|(i, n, _)| *i == name && *n == mname) {
            skip(&mut report, Skip::new(SkipKind::NotInEngine, *why));
            continue;
        }
        match &im.member.kind {
            MemberKind::Const { ty, name: cname, value } => match resolve(m, ty, &ext, false) {
                Ok(t) => {
                    report.constants += 1;
                    let g = home.max(fgroup);
                    plan.constants.push((name.to_string(), cname.clone(), format!("MARGEN_{}_{}", naming::upper_snake(name), cname), t, value.clone(), g));
                }
                Err(s) => skip(&mut report, s),
            },
            MemberKind::Declaration { keyword, types, .. } if keyword == "iterable" && types.len() == 2 && has_pairs(name) => {
                for which in ["keys", "values"] {
                    let list = type_from("sequence<USVString>");
                    push(make_function(m, name, im, &ext, fgroup, FnKind::Operation, false, which, &[], &list, None), &mut report, plan, &desc);
                }
            }
            MemberKind::Declaration { keyword, types, .. } => {
                let what = format!("{keyword}<{}>", types.iter().map(|t| t.to_string()).collect::<Vec<_>>().join(", "));
                let detail = format!("{what}: JavaScript iteration protocol; use the interface's own accessors");
                skip(&mut report, Skip::new(SkipKind::NotExposed, detail));
            }
            MemberKind::Stringifier => {
                let f = make_function(m, name, im, &ext, fgroup, FnKind::Operation, false, "toString", &[], &Type::named("DOMString"), None);
                push(f, &mut report, plan, &desc);
            }
            MemberKind::Attribute { ty, name: aname, readonly, is_static, .. } => {
                if is_css_property_shortcut(m, name, ty) {
                    skip(&mut report, Skip::new(SkipKind::CssPropertyShortcut, aname.to_string()));
                    continue;
                }
                let is_element_list = matches!(resolve(m, ty, &ext, false), Ok(t) if ext.has("Reflect") && is_sequence_of_elements(t.inner()));
                if ext.has("CustomGetter") && !is_element_list && glue_override(name, aname).is_none() && !custom_ignored(name, aname) {
                    skip(&mut report, Skip::new(SkipKind::Custom, "[CustomGetter]"));
                    continue;
                }
                if let Ok(t) = resolve(m, ty, &ext, false) {
                    if let Ty::Sequence(_) = t.inner() {
                        if ext.has("Reflect") && !is_element_list {
                            skip(&mut report, Skip::new(SkipKind::Custom, "reflected sequence attribute"));
                            continue;
                        }
                    }
                }
                let getter = make_function(m, name, im, &ext, fgroup, FnKind::Getter, *is_static, aname, &[], ty, None);
                push(getter, &mut report, plan, &desc);
                if !readonly {
                    if let Some((_, _, why)) = SETTER_NOT_IN_ENGINE.iter().find(|(i, n, _)| *i == name && *n == aname.as_str()) {
                        skip(&mut report, Skip::new(SkipKind::NotInEngine, format!("setter of {aname}: {why}")));
                    } else if ext.has("CustomSetter") && glue_override(name, aname).is_none() {
                        skip(&mut report, Skip::new(SkipKind::Custom, format!("setter of {aname}: [CustomSetter]")));
                    } else {
                        let arg = Argument { name: "value".into(), ty: ty.clone(), optional: false, variadic: false, default: None, ext: ExtAttrs::default() };
                        let setter = make_function(m, name, im, &ext, fgroup, FnKind::Setter, *is_static, aname, &[arg], &Type::named("undefined"), None);
                        push(setter.map_err(|s| Skip::new(s.kind, format!("setter: {}", s.detail))), &mut report, plan, &desc);
                    }
                }
            }
            MemberKind::Operation { ret, name: oname, args, is_static, specials, .. } => {
                let narrower = narrower_result(name, if oname.is_empty() { "namedItem" } else { oname });
                let ret = narrower.as_ref().unwrap_or(ret);
                if oname.is_empty() {
                    // Unnamed indexed and named property accessors (`dataset["x"]`, `form[0]`) get the names WebKit's C++
                    // uses for them, unless a named operation of the interface already has that name.
                    let named_key = args.first().map(|a| !matches!(resolve(m, &a.ty, &a.ext, true), Ok(Ty::Int(_)))).unwrap_or(true);
                    let synthetic = if specials.contains(&Special::LegacyCaller) {
                        None
                    } else if specials.contains(&Special::Getter) {
                        Some(if named_key { "namedItem" } else { "item" })
                    } else if specials.contains(&Special::Setter) {
                        Some(if named_key { "setNamedItem" } else { "setItem" })
                    } else if specials.contains(&Special::Deleter) {
                        Some("deleteNamedProperty")
                    } else {
                        None
                    };
                    let Some(synthetic) = synthetic else {
                        skip(&mut report, Skip::new(SkipKind::NotExposed, "legacy caller"));
                        continue;
                    };
                    let exists = iface.members.iter().any(|o| matches!(&o.member.kind, MemberKind::Operation { name, .. } if name == synthetic));
                    if exists {
                        skip(&mut report, Skip::new(SkipKind::NotExposed, format!("unnamed property accessor; same as the operation {synthetic}()")));
                        continue;
                    }
                    let mut f = make_function(m, name, im, &ext, fgroup, FnKind::Operation, false, synthetic, args, ret, None);
                    // WebKit hands named property accessors the property name as an AtomString.
                    if let (Ok(f), true) = (&mut f, named_key) {
                        if let Some(p) = f.params.first_mut() {
                            p.ty = as_atom(&p.ty);
                        }
                    }
                    push(f, &mut report, plan, &desc);
                    continue;
                }
                if (ext.has("Custom") || ext.has("ReturnsOwnPromise")) && glue_override(name, oname).is_none() && !custom_ignored(name, oname) {
                    skip(&mut report, Skip::new(SkipKind::Custom, "[Custom]"));
                    continue;
                }
                let key = (oname.clone(), *is_static);
                let idx = *overload_index.entry(key.clone()).and_modify(|i| *i += 1).or_insert(0);
                let overloaded = overload_count.get(&key).copied().unwrap_or(1) > 1;
                let suffix = if overloaded && idx > 0 { Some(args.iter().map(|a| naming::snake(&a.name)).collect::<Vec<_>>().join("_")) } else { None };
                let f = make_function(m, name, im, &ext, fgroup, FnKind::Operation, *is_static, oname, args, ret, suffix);
                push(f, &mut report, plan, &desc);
            }
            MemberKind::Constructor { args } => {
                if ext.has("HTMLConstructor") || iface.ext.has("HTMLConstructor") {
                    skip(&mut report, Skip::new(SkipKind::NotExposed, "custom element constructor; create elements with document.createElement"));
                    continue;
                }
                if ext.has("Custom") {
                    skip(&mut report, Skip::new(SkipKind::Custom, "[Custom] constructor"));
                    continue;
                }
                let key = ("constructor".to_string(), true);
                let idx = *overload_index.entry(key.clone()).and_modify(|i| *i += 1).or_insert(0);
                let overloaded = overload_count.get(&key).copied().unwrap_or(1) > 1;
                let suffix = if overloaded && idx > 0 { Some(args.iter().map(|a| naming::snake(&a.name)).collect::<Vec<_>>().join("_")) } else { None };
                let f = make_function(m, name, im, &ext, fgroup, FnKind::Constructor, true, &mname, args, &Type::named(name), suffix);
                push(f, &mut report, plan, &desc);
            }
        }
    }
    report
}

fn is_sequence_of_elements(t: &Ty) -> bool {
    matches!(t, Ty::Sequence(e) if matches!(&**e, Ty::Interface(n) if n == "Element"))
}

/// Adds a generated function, or records why the member was not generated.
/// An attribute of a CSS declaration interface named after a CSS property (`fontFamily`, `font-family`, `cssFloat`).
fn is_css_property_shortcut(m: &Model, iface: &str, ty: &Type) -> bool {
    (iface == "CSSStyleProperties" || m.is_ancestor("CSSStyleDeclaration", iface))
        && iface != "CSSStyleDeclaration"
        && matches!(ty.name.as_str(), "CSSOMString" | "DOMString")
}

fn push(f: Result<Function, Skip>, report: &mut InterfaceReport, plan: &mut Plan, member: &str) {
    match f {
        Ok(f) => {
            report.functions.push((f.c_name.clone(), f.group));
            plan.functions.push(f);
        }
        Err(skip) => report.skipped.push(SkippedMember { member: member.to_string(), skip }),
    }
}

fn describe(k: &MemberKind) -> String {
    match k {
        MemberKind::Const { name, .. } => format!("const {name}"),
        MemberKind::Attribute { name, readonly, is_static, .. } => {
            format!("{}{}attribute {name}", if *is_static { "static " } else { "" }, if *readonly { "readonly " } else { "" })
        }
        MemberKind::Operation { name, args, is_static, .. } => format!(
            "{}{}({})",
            if *is_static { "static " } else { "" },
            if name.is_empty() { "(unnamed)" } else { name },
            args.iter().map(|a| a.name.clone()).collect::<Vec<_>>().join(", ")
        ),
        MemberKind::Constructor { args } => format!("constructor({})", args.iter().map(|a| a.name.clone()).collect::<Vec<_>>().join(", ")),
        MemberKind::Stringifier => "stringifier".into(),
        MemberKind::Declaration { keyword, .. } => keyword.clone(),
    }
}

fn idl_text(kind: FnKind, is_static: bool, name: &str, args: &[Argument], ret: &Type) -> String {
    let st = if is_static { "static " } else { "" };
    let args_text = || {
        args.iter()
            .map(|a| {
                format!(
                    "{}{}{} {}{}",
                    if a.optional { "optional " } else { "" },
                    a.ty,
                    if a.variadic { "..." } else { "" },
                    a.name,
                    a.default.as_ref().map(|d| format!(" = {d}")).unwrap_or_default()
                )
            })
            .collect::<Vec<_>>()
            .join(", ")
    };
    match kind {
        FnKind::Getter => format!("{st}attribute {ret} {name}; (getter)"),
        FnKind::Setter => format!("{st}attribute {} {name}; (setter)", args.first().map(|a| a.ty.to_string()).unwrap_or_default()),
        FnKind::Operation => format!("{st}{ret} {name}({});", args_text()),
        FnKind::Constructor => format!("constructor({});", args_text()),
    }
}

fn contexts(spec: Option<&str>) -> Result<Vec<Ctx>, Skip> {
    let mut out = Vec::new();
    let Some(spec) = spec else { return Ok(out) };
    for part in spec.split(['&', '|']).map(str::trim).filter(|p| !p.is_empty()) {
        match part {
            "CurrentScriptExecutionContext" | "RelevantScriptExecutionContext" => out.push(Ctx::ScriptExecutionContext),
            "CurrentDocument" | "RelevantDocument" | "IncumbentDocument" => out.push(Ctx::Document),
            "EntryDocument" => out.push(Ctx::EntryDocument),
            other => return Err(Skip::new(SkipKind::JsContext, format!("[CallWith={other}]"))),
        }
    }
    Ok(out)
}

/// The `settingsValues()` field name for a setting (`ToMethodName` in CodeGeneratorJS.pm).
pub fn setting_field(setting: &str) -> String {
    if setting.starts_with("CSSOM") {
        return setting.to_string();
    }
    let mut cs = setting.chars();
    let mut r = match cs.next() {
        Some(f) => f.to_lowercase().collect::<String>() + cs.as_str(),
        None => String::new(),
    };
    for (from, to) in [("cSS", "css"), ("dOM", "dom"), ("hTML", "html"), ("hDR", "hdr"), ("jS", "js"), ("uRL", "url"), ("xML", "xml"), ("xSLT", "xslt")] {
        if r.starts_with(from) {
            r = r.replacen(from, to, 1);
        }
    }
    r
}

/// A string type passed to WebCore as an AtomString.
fn as_atom(t: &Ty) -> Ty {
    match t {
        Ty::Str { null_to_empty, .. } => Ty::Str { atom: true, null_to_empty: *null_to_empty },
        Ty::Nullable(x) => Ty::Nullable(Box::new(as_atom(x))),
        other => other.clone(),
    }
}

/// Reflected content attribute name (`ContentAttributeName` in CodeGenerator.pm).
fn content_attribute(iface: &str, ext: &ExtAttrs, attr: &str, setter: bool) -> Option<String> {
    let v = ext.get("Reflect").or(ext.get("ReflectURL")).or(if setter { ext.get("ReflectSetter") } else { None })?;
    let mut name = if v.is_empty() { attr.to_lowercase() } else { crate::idl::unquote(v) };
    if name == "VALUE_IS_MISSING" {
        name = attr.to_lowercase();
    }
    let name = name.replace('-', "_");
    // The attributes of links and of fetching are HTML's, in the elements of SVG too.
    const NAMES_OF_HTML: &[&str] = &["crossorigin", "download", "fetchpriority", "ping", "referrerpolicy"];
    let ns = if iface.starts_with("SVG") && !NAMES_OF_HTML.contains(&name.as_str()) { "SVGNames" } else { "HTMLNames" };
    Some(format!("WebCore::{ns}::{name}Attr"))
}

#[allow(clippy::too_many_arguments)]
fn make_function(
    m: &Model,
    iface: &str,
    _im: &IMember,
    ext: &ExtAttrs,
    fgroup: Group,
    kind: FnKind,
    is_static: bool,
    idl_name: &str,
    args: &[Argument],
    ret: &Type,
    overload_suffix: Option<String>,
) -> Result<Function, Skip> {
    // Every member of a namespace is static.
    let is_static = is_static || m.interfaces[iface].kind == InterfaceKind::Namespace;
    let home = m.group_of_name(iface).unwrap_or(RUNTIME);
    let mut group = home.max(fgroup);
    let node = is_node(m, iface);

    // Return type.
    let number = kind == FnKind::Getter && listed(NUMBERS, iface, idl_name);
    let ret_ty = match kind {
        FnKind::Setter => Ty::Undefined,
        // As for an argument, the union is narrowed to what C can express.
        _ => resolve(m, ret, ext, number)?,
    };
    if let Ty::Callback(_) | Ty::CallbackInterface(_) = ret_ty.inner() {
        return Err(Skip::new(SkipKind::NotExposed, "returns a callback (only meaningful as a JavaScript function object)"));
    }
    crate::abi::supported(&ret_ty, true)?;
    group = group.max(types::group_of(m, &ret_ty));
    if let Ty::Dictionary(d) = ret_ty.inner() {
        if ret_ty.is_nullable() && !crate::abi::NULLABLE_RESULTS.iter().any(|(name, _)| name == d) {
            return Err(Skip::new(SkipKind::NotExposed, format!("returns {d} or null, and nothing in the struct says which")));
        }
        if let Some(s) = types::dictionary_unbindable(m, d) {
            return Err(s);
        }
    }

    // Parameters.
    let mut params = Vec::new();
    let mut return_value_arg = None;
    for (i, a) in args.iter().enumerate() {
        let mut aext = a.ext.clone();
        if kind == FnKind::Setter {
            // `[LegacyNullToEmptyString]` and `[AtomString]` on the attribute apply to the setter's value.
            aext.inherit(ext);
        }
        let mut ty = resolve(m, &a.ty, &aext, true).map_err(|s| Skip::new(s.kind, format!("argument {}: {}", a.name, s.detail)))?;
        // Resolved as a value the engine returns, the type keeps every union member, and fails where an input drops one.
        let narrowed = matches!(resolve(m, &a.ty, &aext, false), Err(s) if matches!(s.kind, SkipKind::OutsideSet | SkipKind::JsOnlyType | SkipKind::FeatureOff));
        if a.variadic {
            ty = Ty::Sequence(Box::new(ty));
        }
        crate::abi::supported(&ty, false).map_err(|s| Skip::new(s.kind, format!("argument {}: {}", a.name, s.detail)))?;
        if let Ty::Dictionary(d) = ty.inner() {
            if let Some(s) = types::dictionary_unbindable(m, d) {
                return Err(s);
            }
        }
        if let Ty::Callback(cb) = ty.inner() {
            check_callback(m, cb)?;
        }
        if let Ty::CallbackInterface(ci) = ty.inner() {
            if !crate::adapters::has_callback_interface_adapter(ci) {
                return Err(Skip::new(SkipKind::NotExposed, format!("argument {}: callback interface {ci} has no C adapter yet", a.name)));
            }
        }
        group = group.max(types::group_of(m, &ty));
        if a.ext.has("ReturnValue") {
            return_value_arg = Some(i);
        }
        params.push(Param {
            idl_name: a.name.clone(),
            c_name: naming::c_ident(&a.name),
            ty,
            optional: a.optional,
            default: a.default.clone(),
            variadic: a.variadic,
            narrowed,
        });
    }

    // Context arguments. A hand-written glue function gets what it needs itself.
    let overridden = glue_override(iface, idl_name).is_some();
    let mut ctx = if overridden { Vec::new() } else { contexts(ext.get("CallWith"))? };
    if kind == FnKind::Setter && !overridden {
        ctx.extend(contexts(ext.get("SetterCallWith"))?);
    }
    // Callback objects are tied to a document (they stop being called when it goes away), so a call taking a callback
    // needs one too: the node's document, or an explicit argument.
    let takes_callback = params.iter().any(|p: &Param| matches!(p.ty.inner(), Ty::Callback(_)));
    let explicit_document = (!ctx.is_empty() || takes_callback) && (is_static || kind == FnKind::Constructor || !node);
    if explicit_document {
        group = group.max(m.group_of_name("Document").unwrap_or(RUNTIME));
    }

    // Runtime setting gate.
    let setting = match ext.get("EnabledBySetting") {
        Some(s) => {
            if !node && !explicit_document {
                return Err(Skip::new(SkipKind::SettingGate, format!("[EnabledBySetting={s}] on an interface that is not a node")));
            }
            let any = s.contains('|');
            Some((s.split(['&', '|']).map(|x| setting_field(x.trim())).collect(), any))
        }
        None => None,
    };
    if ext.has("EnabledByDeprecatedGlobalSetting") || ext.has("CustomEnabledBy") || ext.has("EnabledByQuirk") || ext.has("EnabledForContext") {
        // These gates depend on global state the bindings cannot read; the member is generated ungated only if the gate
        // is the setting kind above.
        return Err(Skip::new(SkipKind::SettingGate, "gated by a global or custom condition"));
    }
    let conditional: Vec<String> = ext.get("Conditional").map(|c| c.split(['&', '|']).map(|x| x.trim().to_string()).collect()).unwrap_or_default();

    // The C++ call.
    let cpp_member = ext.get("ImplementedAs").map(str::to_string);
    // Reflected string attributes are set with setAttributeWithoutSynchronization(const QualifiedName&, const AtomString&).
    if kind == FnKind::Setter && content_attribute(iface, ext, idl_name, true).is_some() {
        if let Some(p) = params.first_mut() {
            p.ty = as_atom(&p.ty);
        }
    }
    let implemented_by = ext.get("ImplementedBy").map(str::to_string).filter(|_| !ext.has("Reflect"));
    let call = if let Some(g) = glue_override(iface, idl_name) {
        Call::Glue { name: g.to_string() }
    } else {
        match kind {
            FnKind::Constructor => Call::Create { class: m.cpp_class(iface) },
            FnKind::Getter | FnKind::Setter => {
                let setter = kind == FnKind::Setter;
                let reflected = content_attribute(iface, ext, idl_name, setter);
                let ty = if setter { &params[0].ty } else { &ret_ty };
                let base_name = cpp_member.clone().unwrap_or_else(|| {
                    let mut n = idl_name.to_string();
                    // `margin-top` to `marginTop` (AttributeNameForGetterAndSetter).
                    while let Some(p) = n.find('-') {
                        let rest: String = n[p + 1..].chars().enumerate().map(|(i, c)| if i == 0 { c.to_ascii_uppercase() } else { c }).collect();
                        n = format!("{}{}", &n[..p], rest);
                    }
                    n
                });
                match reflected {
                    Some(attr) => {
                        let ty_inner = ty.inner();
                        let (func, leading) = if !setter {
                            if ext.has("ReflectURL") {
                                ("getURLAttributeForBindings".to_string(), vec![attr])
                            } else {
                                match ty_inner {
                                    Ty::Bool => ("hasAttributeWithoutSynchronization".into(), vec![attr]),
                                    Ty::Float { double: true, .. } => ("numericAttribute".into(), vec![attr]),
                                    Ty::Int(types::IntKind::I32) => ("integralAttribute".into(), vec![attr]),
                                    Ty::Int(types::IntKind::U32) => ("unsignedIntegralAttribute".into(), vec![attr]),
                                    Ty::Interface(n) if n == "Element" => ("getElementAttributeForBindings".into(), vec![attr]),
                                    Ty::Sequence(_) => ("getElementsArrayAttributeForBindings".into(), vec![attr]),
                                    _ if attr == "WebCore::HTMLNames::idAttr" => ("getIdAttribute".into(), vec![]),
                                    _ if attr == "WebCore::HTMLNames::nameAttr" => ("getNameAttribute".into(), vec![]),
                                    _ => ("attributeWithoutSynchronization".into(), vec![attr]),
                                }
                            }
                        } else {
                            match ty_inner {
                                Ty::Bool => ("setBooleanAttribute".into(), vec![attr]),
                                Ty::Float { double: true, .. } => ("setNumericAttribute".into(), vec![attr]),
                                Ty::Int(types::IntKind::I32) => ("setIntegralAttribute".into(), vec![attr]),
                                Ty::Int(types::IntKind::U32) => ("setUnsignedIntegralAttribute".into(), vec![attr]),
                                Ty::Interface(n) if n == "Element" => ("setElementAttribute".into(), vec![attr]),
                                Ty::Sequence(_) => ("setElementsArrayAttribute".into(), vec![attr]),
                                _ => ("setAttributeWithoutSynchronization".into(), vec![attr]),
                            }
                        };
                        Call::Method { name: func, implemented_by: None, leading }
                    }
                    None => {
                        let name = match ty.inner() {
                            _ if setter => format!("set{}", naming::wk_ucfirst(&base_name)),
                            // `x()` of an SVG element is the value of the attribute, `xAnimated()` the object that holds it.
                            Ty::Interface(n) if n.starts_with("SVGAnimated") => format!("{}Animated", naming::wk_lcfirst(&base_name)),
                            _ => naming::wk_lcfirst(&base_name),
                        };
                        if is_static {
                            Call::Static { class: m.cpp_class(iface), name }
                        } else {
                            Call::Method { name, implemented_by: implemented_by.clone(), leading: vec![] }
                        }
                    }
                }
            }
            FnKind::Operation => {
                let name = cpp_member.clone().unwrap_or_else(|| idl_name.to_string());
                if is_static {
                    Call::Static { class: implemented_by.map(|b| format!("WebCore::{b}")).unwrap_or_else(|| m.cpp_class(iface)), name }
                } else {
                    Call::Method { name, implemented_by: implemented_by.clone(), leading: vec![] }
                }
            }
        }
    };

    let geometry = geometry(iface, idl_name, kind);
    let animations = listed(ANIMATIONS, iface, idl_name);
    let status = match kind {
        FnKind::Getter => ext.has("GetterMayThrowException") || setting.is_some() || explicit_document || geometry.is_some() || animations || number || is_optional_double(&ret_ty),
        _ => true,
    };
    let p = prefix(iface);
    let base = match kind {
        FnKind::Getter => format!("{p}_{}", naming::snake(idl_name)),
        FnKind::Setter => format!("{p}_set_{}", naming::snake(idl_name)),
        FnKind::Operation => format!("{p}_{}", naming::snake(idl_name)),
        FnKind::Constructor => format!("{p}_new"),
    };
    let c_name = match overload_suffix {
        Some(s) if !s.is_empty() => format!("{base}_{s}"),
        Some(_) => format!("{base}_0"),
        None => base,
    };
    Ok(Function {
        c_name,
        iface: iface.to_string(),
        idl_name: idl_name.to_string(),
        group,
        kind,
        is_static,
        idl: idl_text(kind, is_static, idl_name, args, ret),
        ctx,
        explicit_document,
        params,
        ret: ret_ty,
        status,
        call,
        result_field: ext.get("ResultField").map(str::to_string),
        return_value_arg,
        setting,
        geometry,
        conditional,
        renamed_from: None,
    })
}

/// A callback function can be bound if all its argument types can be passed out to C.
pub fn check_callback(m: &Model, name: &str) -> Result<(), Skip> {
    if !crate::adapters::has_callback_adapter(name) {
        return Err(Skip::new(SkipKind::NotExposed, format!("callback {name} has no C adapter yet")));
    }
    let cb = &m.callbacks[name];
    for a in &cb.args {
        let t = resolve(m, &a.ty, &a.ext, false).map_err(|s| Skip::new(s.kind, format!("callback {name} argument {}: {}", a.name, s.detail)))?;
        // The engine lends callback arguments: handles, strings, numbers and sequences of those.
        let ok = match t.inner() {
            x if x.is_plain() => true,
            Ty::Str { .. } | Ty::Interface(_) => true,
            Ty::Sequence(e) => matches!(e.inner(), Ty::Interface(_) | Ty::Str { .. }) || e.is_plain(),
            _ => false,
        };
        if !ok {
            return Err(Skip::new(SkipKind::NotExposed, format!("callback {name} argument {} of type {t}", a.name)));
        }
    }
    match resolve(m, &cb.ret, &ExtAttrs::default(), true) {
        Ok(t) if t == Ty::Undefined || t.is_plain() => Ok(()),
        Ok(t) => Err(Skip::new(SkipKind::NotExposed, format!("callback {name} returns {t}"))),
        Err(s) => Err(s),
    }
}

/// Renames functions whose C names collide: a getter that collides with an operation becomes `get_<name>`, a setter
/// `set_<name>_attribute`, and any remaining duplicate gets a numeric suffix.
/// C names the ABI uses for types and per-type helper functions; no member function may take one of them.
fn reserved_names(m: &Model) -> BTreeSet<String> {
    let mut out = BTreeSet::new();
    let mut reserve = |name: &str, suffixes: &[&str]| {
        let base = format!("margen_{}", naming::snake(name));
        out.extend(suffixes.iter().map(|suffix| format!("{base}{suffix}")));
        out.insert(format!("margen_optional_{}", naming::snake(name)));
    };
    // What the headers define for an interface. SVG has members called `result` and `clear` (`SVGFEBlendElement.result`,
    // `SVGLengthList.clear()`), which are free: only dictionaries, unions and the like have functions of those names. The other
    // interfaces were published with them reserved (`margen_document_clear_member`), and a published name stays.
    for name in m.interfaces.keys() {
        reserve(name, &["", "_slice", "_array", "_array_free", "_release", "_retain", "_downcast"]);
        if !name.starts_with("SVG") {
            reserve(name, &["_result", "_result_clear", "_tag", "_fn", "_default", "_clear"]);
        }
    }
    for name in m.dictionaries.keys().chain(m.enums.keys()).chain(m.callbacks.keys()).chain(m.typedefs.keys()) {
        reserve(
            name,
            &["", "_slice", "_array", "_array_free", "_result", "_result_clear", "_tag", "_fn", "_release", "_retain", "_downcast", "_default", "_clear"],
        );
    }
    out
}

fn resolve_collisions(m: &Model, plan: &mut Plan) {
    let reserved = reserved_names(m);
    for f in plan.functions.iter_mut() {
        if !reserved.contains(&f.c_name) && !f.c_name.contains("_as_") {
            continue;
        }
        let p = prefix(&f.iface);
        // A member named like a cast helper (`margen_x_as_y`) would only collide if y is an ancestor; checked below.
        if f.c_name.contains("_as_") && !reserved.contains(&f.c_name) {
            let tail = &f.c_name[p.len() + 1..];
            let is_cast = tail.strip_prefix("as_").map(|a| m.ancestors(&f.iface).iter().any(|x| naming::snake(x) == a)).unwrap_or(false);
            if !is_cast {
                continue;
            }
        }
        let old = f.c_name.clone();
        f.c_name = match f.kind {
            FnKind::Getter => format!("{p}_get_{}", &old[p.len() + 1..]),
            _ => format!("{old}_member"),
        };
        f.renamed_from = Some(old);
    }
    let mut ops: BTreeSet<String> = BTreeSet::new();
    for f in &plan.functions {
        if f.kind == FnKind::Operation || f.kind == FnKind::Constructor {
            ops.insert(f.c_name.clone());
        }
    }
    for f in plan.functions.iter_mut() {
        if f.kind == FnKind::Getter && ops.contains(&f.c_name) {
            let old = f.c_name.clone();
            let p = prefix(&f.iface);
            f.c_name = format!("{p}_get_{}", &old[p.len() + 1..]);
            f.renamed_from = Some(old);
        } else if f.kind == FnKind::Setter && ops.contains(&f.c_name) {
            let old = f.c_name.clone();
            f.c_name = format!("{old}_attribute");
            f.renamed_from = Some(old);
        }
    }
    let mut seen: BTreeMap<String, usize> = BTreeMap::new();
    for f in plan.functions.iter_mut() {
        let n = seen.entry(f.c_name.clone()).or_insert(0);
        *n += 1;
        if *n > 1 {
            let old = f.c_name.clone();
            f.c_name = format!("{old}_{}", *n);
            f.renamed_from = Some(old);
        }
    }
    // Reports carry the final names.
    let mut by_iface: BTreeMap<String, Vec<(String, Group)>> = BTreeMap::new();
    for f in &plan.functions {
        by_iface.entry(f.iface.clone()).or_default().push((f.c_name.clone(), f.group));
    }
    for r in plan.reports.iter_mut() {
        r.functions = by_iface.remove(&r.name).unwrap_or_default();
    }
}

/// Records every type used by a generated signature, then the types those mention (dictionary fields, union members,
/// callback arguments), with the direction of use.
fn collect_used(m: &Model, plan: &mut Plan) {
    let mut work: Vec<(Ty, bool)> = Vec::new();
    for f in &plan.functions {
        for p in &f.params {
            work.push((p.ty.clone(), false));
        }
        if f.ret != Ty::Undefined {
            work.push((f.ret.clone(), true));
        }
        if f.explicit_document {
            work.push((Ty::Interface("Document".into()), false));
        }
    }
    while let Some((t, out)) = work.pop() {
        let t = match t {
            Ty::Nullable(inner) => {
                plan.used.entry(Ty::Nullable(inner.clone())).or_default().insert(out);
                *inner
            }
            t => t,
        };
        let fresh = plan.used.entry(t.clone()).or_default().insert(out);
        if !fresh {
            continue;
        }
        match &t {
            Ty::Sequence(e) => work.push(((**e).clone(), out)),
            Ty::Union(u) => work.extend(u.members.iter().map(|x| (x.clone(), out))),
            Ty::Dictionary(d) => {
                let (fields, skipped) = types::dictionary_fields(m, d);
                for f in fields {
                    work.push((f.ty, out));
                }
                for (member, s) in skipped {
                    if !plan.dictionary_skips.iter().any(|(dd, mm, _)| dd == d && *mm == member) {
                        plan.dictionary_skips.push((d.clone(), member, s));
                    }
                }
            }
            Ty::Callback(c) => {
                // Callback arguments are lent to the callback, in their borrowed (input) form.
                for a in &m.callbacks[c].args {
                    if let Ok(at) = resolve(m, &a.ty, &a.ext, false) {
                        work.push((at, false));
                    }
                }
            }
            _ => {}
        }
    }
    plan.dictionary_skips.sort();
}
