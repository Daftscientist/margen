//! Hand-written C++ the generator inserts into the glue: the classes that turn C function pointers into WebCore callback
//! objects, and the members whose WebKit implementation lived in the JavaScript bindings.
//!
//! WebCore's callback classes have hand-written virtual signatures (some take the observer twice, some once, some have a
//! second "rethrowing" entry point), so each adapter is written out here rather than derived from the IDL.

use crate::abi;
use crate::groups::Group;
use crate::model::Model;
use crate::naming;

/// The C++ class adapting a C callback struct to WebCore callback `name`.
pub fn callback_adapter_class(name: &str) -> String {
    format!("Margen{name}")
}

/// Callbacks with an adapter: (callback, header, observer interface, entry interface, takes `this` observer first,
/// has a rethrowing entry point, returns `CallbackResult`).
const OBSERVER_CALLBACKS: &[(&str, &str, &str, bool, bool, bool)] = &[
    ("MutationCallback", "MutationObserver", "MutationRecord", true, false, true),
    ("IntersectionObserverCallback", "IntersectionObserver", "IntersectionObserverEntry", true, true, true),
    ("ResizeObserverCallback", "ResizeObserver", "ResizeObserverEntry", false, false, false),
];

/// Is there an adapter for callback `name`?
pub fn has_callback_adapter(name: &str) -> bool {
    OBSERVER_CALLBACKS.iter().any(|c| c.0 == name)
}

/// Callback interfaces with an adapter.
pub fn has_callback_interface_adapter(name: &str) -> bool {
    matches!(name, "EventListener" | "NodeFilter")
}

pub fn callback_adapter(_m: &Model, name: &str) -> String {
    let Some(&(cb, observer, entry, this_first, rethrowing, result)) = OBSERVER_CALLBACKS.iter().find(|c| c.0 == name) else {
        return String::new();
    };
    let class = callback_adapter_class(cb);
    let c = abi::callback(cb);
    let obs_h = abi::handle(observer);
    let entry_h = abi::handle(entry);
    let slice = format!("margen_{}_slice", naming::snake(entry));
    let ret = if result { "WebCore::CallbackResult<void>" } else { "void" };
    let params = if this_first {
        format!("WebCore::{observer}&, const WTF::Vector<WTF::Ref<WebCore::{entry}>>& entries, WebCore::{observer}& observer")
    } else {
        format!("WebCore::{observer}& observer, const WTF::Vector<WTF::Ref<WebCore::{entry}>>& entries")
    };
    let args = if this_first { "thisObject, entries, observer" } else { "observer, entries" };
    let _ = args;
    let body = format!(
        "        BorrowedHandleSlice<{slice}, {entry_h}> slice {{ entries }};\n        callProgram([&] {{ m_callback.invoke(m_callback.user_data, slice.c(), borrowHandle<{obs_h}>(observer)); }});\n{}",
        if result { "        return { };\n" } else { "" }
    );
    let mut o = format!(
        "// Calls a {c} (docs/BINDINGS.md, section 8). The engine owns the adapter; free_user_data runs when it is destroyed.\n\
class {class} final : public WebCore::{cb} {{\n\
public:\n\
    static WTF::Ref<{class}> create(WebCore::ScriptExecutionContext* context, const {c}& callback)\n\
    {{\n\
        return WTF::adoptRef(*new {class}(context, callback));\n\
    }}\n\
    ~{class}()\n\
    {{\n\
        freeUserData(m_callback.free_user_data, m_callback.user_data);\n\
    }}\n"
    );
    if result {
        o.push_str("    bool hasCallback() const final { return !!m_callback.invoke; }\n");
    }
    o.push_str(&format!("    {ret} invoke({params}) final\n    {{\n{body}    }}\n"));
    if rethrowing {
        o.push_str(&format!("    {ret} invokeRethrowingException({params}) final\n    {{\n{body}    }}\n"));
    }
    o.push_str(&format!(
        "\nprivate:\n    {class}(WebCore::ScriptExecutionContext* context, const {c}& callback)\n        : WebCore::{cb}(context)\n        , m_callback(callback)\n    {{\n    }}\n\n    {c} m_callback;\n}};\n\n"
    ));
    o
}

pub fn callback_interface_adapter(_m: &Model, name: &str) -> String {
    match name {
        "EventListener" => "\
// An event listener calling a C function (docs/BINDINGS.md, section 8).
class MargenEventListener final : public WebCore::EventListener {
public:
    static WTF::Ref<MargenEventListener> create(margen_event_listener_handle_event_fn handleEvent, void* userData, margen_free_fn freeUserData)
    {
        return WTF::adoptRef(*new MargenEventListener(handleEvent, userData, freeUserData));
    }
    ~MargenEventListener()
    {
        freeUserData(m_freeUserData, m_userData);
    }
    void handleEvent(WebCore::ScriptExecutionContext&, WebCore::Event& event) final
    {
        // On the thread that dispatched the event, while it waits (docs/BINDINGS.md, section 18).
        callProgram([&] { m_handleEvent(m_userData, borrowHandle<margen_event>(event)); });
    }

private:
    MargenEventListener(margen_event_listener_handle_event_fn handleEvent, void* userData, margen_free_fn freeUserData)
        : WebCore::EventListener(CPPEventListenerType)
        , m_handleEvent(handleEvent)
        , m_userData(userData)
        , m_freeUserData(freeUserData)
    {
    }

    margen_event_listener_handle_event_fn m_handleEvent;
    void* m_userData;
    margen_free_fn m_freeUserData;
};

"
        .to_string(),
        "NodeFilter" => "\
// A node filter calling a C function (docs/BINDINGS.md, section 8).
class MargenNodeFilter final : public WebCore::NodeFilter {
public:
    static WTF::Ref<MargenNodeFilter> create(margen_node_filter_accept_node_fn acceptNode, void* userData, margen_free_fn freeUserData)
    {
        return WTF::adoptRef(*new MargenNodeFilter(acceptNode, userData, freeUserData));
    }
    ~MargenNodeFilter()
    {
        freeUserData(m_freeUserData, m_userData);
    }
    WebCore::CallbackResult<unsigned short> acceptNode(WebCore::Node& node) final
    {
        return callProgram([&] { return static_cast<unsigned short>(m_acceptNode(m_userData, borrowHandle<margen_node>(node))); });
    }
    WebCore::CallbackResult<unsigned short> acceptNodeRethrowingException(WebCore::Node& node) final
    {
        return acceptNode(node);
    }
    bool hasCallback() const final { return true; }

private:
    MargenNodeFilter(margen_node_filter_accept_node_fn acceptNode, void* userData, margen_free_fn freeUserData)
        : WebCore::NodeFilter(nullptr)
        , m_acceptNode(acceptNode)
        , m_userData(userData)
        , m_freeUserData(freeUserData)
    {
    }

    margen_node_filter_accept_node_fn m_acceptNode;
    void* m_userData;
    margen_free_fn m_freeUserData;
};

"
        .to_string(),
        _ => String::new(),
    }
}

/// The exported `margen_<callback interface>_new`.
pub fn callback_interface_new(_m: &Model, name: &str) -> String {
    let h = abi::handle(name);
    let (fn_ty, param, class) = match name {
        "EventListener" => ("margen_event_listener_handle_event_fn", "handle_event", "MargenEventListener"),
        "NodeFilter" => ("margen_node_filter_accept_node_fn", "accept_node", "MargenNodeFilter"),
        _ => return String::new(),
    };
    format!(
        "MARGEN_API {h}* {h}_new({fn_ty} {param}, void* user_data, margen_free_fn free_user_data)\n{{\n    MARGEN_ON_DOCUMENT_THREAD({h}_new, {param}, user_data, free_user_data);\n    if (!{param}) {{\n        freeUserData(free_user_data, user_data);\n        nullArgument(\"{param}\");\n        return nullptr;\n    }}\n    return toHandle<{h}>({class}::create({param}, user_data, free_user_data));\n}}\n\n"
    )
}

/// Interfaces without a checked downcast: WebCore keeps no runtime type for them, so a `DOMRectReadOnly` cannot be told
/// apart from a `DOMRect` (docs/BINDINGS.md, section 12). Their headers have no `_downcast` function.
const NO_DOWNCAST: &[&str] = &["DOMMatrix", "DOMPoint", "DOMRect"];

/// Does the ABI offer `margen_<name>_downcast`? (Only interfaces with a parent have one at all.)
pub fn has_downcast(name: &str) -> bool {
    !NO_DOWNCAST.contains(&name)
}

/// How the glue checks that an object is of C++ class `class`, for the classes WebKit gives no `is<T>()` check (the
/// HTML element classes shared by several tags, and a few events) and those whose check says something else than the
/// interfaces do. `{x}` stands for the object, as a reference to the parent class. `None`: use `WTF::is<T>()`.
pub fn type_check(class: &str) -> Option<String> {
    let tags = |names: &[&str]| names.iter().map(|t| format!("{{x}}.hasTagName(WebCore::HTMLNames::{t}Tag)")).collect::<Vec<_>>().join(" || ");
    Some(match class.trim_start_matches("WebCore::") {
        "ClipboardEvent" | "CustomEvent" | "FormDataEvent" | "MediaQueryListEvent" => {
            format!("{{x}}.interfaceType() == WebCore::EventInterfaceType::{}", class.trim_start_matches("WebCore::"))
        }
        "HTMLModElement" => tags(&["del", "ins"]),
        "HTMLPreElement" => tags(&["pre", "listing", "xmp"]),
        "HTMLQuoteElement" => tags(&["q", "blockquote"]),
        "HTMLUnknownElement" => "{x}.isHTMLUnknownElement()".to_string(),
        // RadioNodeList's type check is declared against LiveNodeList, not NodeList.
        "RadioNodeList" => "{x}.isLiveNodeList() && WTF::is<WebCore::RadioNodeList>(static_cast<const WebCore::LiveNodeList&>({x}))".to_string(),
        // In WebCore a <clipPath> is a graphics element. In the API it is not one: `interface SVGClipPathElement : SVGElement`.
        "SVGGraphicsElement" => "WTF::is<WebCore::SVGGraphicsElement>({x}) && !WTF::is<WebCore::SVGClipPathElement>({x})".to_string(),
        _ => return None,
    })
}

/// Headers the hand-written C++ of a group needs.
pub fn extra_headers(_g: Group, group: &str) -> &'static [&'static str] {
    match group {
        "dom" => &[
            "AbortSignal.h",
            "AddEventListenerOptions.h",
            "CallbackResult.h",
            "Event.h",
            "EventInterfaces.h",
            "EventListener.h",
            "EventListenerOptions.h",
            "EventTarget.h",
            "NodeFilter.h",
            "ScriptExecutionContext.h",
            "ShadowRoot.h",
        ],
        "cssom" => &["EventInterfaces.h"],
        "html" => &["DOMFormData.h", "EventInterfaces.h", "File.h", "HTMLCollection.h", "HTMLDocument.h", "HTMLInputElement.h", "HTMLNames.h"],
        "ui_events" => &["EventInterfaces.h", "HTMLNames.h"],
        // SVGAnimatedLength and the other animated attributes are names for templates. The path data types are ours, and
        // SVGPathElement.h only names them.
        "svg" => &["SVGAnimatedPropertyImpl.h", "SVGPathData.h"],
        "web_animations" => &["CSSNumericValue.h", "NodeDocument.h", "WebAnimationTime.h"],
        _ => &[],
    }
}

/// `IDLForm` specialisations of a group (MargenGlue.h): WebCore classes that stand for a WebIDL value of another C++ type,
/// the way WebKit's JavaScript bindings convert them.
pub fn idl_forms(_g: Group, group: &str) -> &'static str {
    match group {
        // Times of animations are CSSNumberish values (milliseconds, or a percentage for scroll-driven animations, which is a
        // CSS Typed OM object and so has no C form).
        "web_animations" => "template<> struct IDLForm<WebCore::WebAnimationTime> { using Type = WebCore::CSSNumberish; };\n\n",
        _ => "",
    }
}

const WEB_ANIMATIONS: &str = "\
// The members that need the document's animations to run: not MARGEN_OK for the document of a window without the Animations
// engine, with what to add in the last error. Defined in animtimeline (AnimationsForHosts.cpp).
margen_status needsAnimations(WebCore::Document&, WTF::ASCIILiteral member);

// A time of the Web Animations API in milliseconds, or none. A percentage, which the times of a scroll-driven animation are,
// is a CSS Typed OM object and has no form in C.
template<typename T> WebCore::ExceptionOr<std::optional<double>> asNumber(const std::optional<T>& time)
{
    if (!time)
        return std::optional<double> { };
    auto value = static_cast<WebCore::CSSNumberish>(*time);
    if (auto* milliseconds = std::get_if<double>(&value))
        return std::optional<double> { *milliseconds };
    return WebCore::Exception { WebCore::ExceptionCode::NotSupportedError, \"the time is a percentage of a scroll-driven timeline, which the C API does not provide\"_s };
}

";

const HTML: &str = "\
// The value of an entry of a form as text. A file is its name, as in the forms that are sent as text.
inline WTF::String formDataText(const WebCore::DOMFormData::FormDataEntryValue& value)
{
    return WTF::switchOn(value, [](const WTF::Ref<WebCore::File>& file) { return file->name(); }, [](const WTF::String& text) { return text; });
}

// FormData.get.
inline WTF::String formDataValue(WebCore::DOMFormData& data, const WTF::String& name)
{
    auto value = data.get(name);
    return value ? formDataText(*value) : WTF::String();
}

// FormData.getAll.
inline WTF::Vector<WTF::String> formDataValues(WebCore::DOMFormData& data, const WTF::String& name)
{
    return data.getAll(name).map([](auto& value) { return formDataText(value); });
}

// FormData.keys and FormData.values: of every entry, in their order.
inline WTF::Vector<WTF::String> formDataNames(WebCore::DOMFormData& data)
{
    return data.items().map([](auto& item) { return item.name; });
}
inline WTF::Vector<WTF::String> allFormDataValues(WebCore::DOMFormData& data)
{
    return data.items().map([](auto& item) { return formDataText(item.data); });
}

// The named properties of a document: the element with this name, or the collection of them when there are more.
inline std::optional<WTF::Variant<WTF::RefPtr<WebCore::Element>, WTF::RefPtr<WebCore::HTMLCollection>>> documentNamedItem(WebCore::HTMLDocument& document, const WTF::AtomString& name)
{
    if (name.isNull() || !document.hasDocumentNamedItem(name))
        return std::nullopt;
    if (document.documentNamedItemContainsMultipleElements(name))
        return { WTF::RefPtr<WebCore::HTMLCollection> { document.documentNamedItems(name) } };
    return { document.documentNamedItem(name) };
}

// HTMLInputElement.valueAsDate, in milliseconds since 1970. WebCore's null is a time that is not a number.
inline std::optional<double> inputValueAsDate(WebCore::HTMLInputElement& input)
{
    auto milliseconds = input.valueAsDate().secondsSinceEpoch().milliseconds();
    return std::isfinite(milliseconds) ? std::optional { milliseconds } : std::nullopt;
}
inline WebCore::ExceptionOr<void> inputValueAsDate(WebCore::HTMLInputElement& input, std::optional<double> milliseconds)
{
    if (milliseconds)
        return input.setValueAsDate(WTF::WallTime::fromRawSeconds(*milliseconds / 1000));
    // Null empties the field. WebCore only forgets its value, and the one in the markup shows again. It is asked all the same,
    // because it refuses a field that has no date.
    auto result = input.setValueAsDate(WTF::WallTime::nan());
    return result.hasException() ? WTF::move(result) : input.setValue(WTF::emptyString());
}

";

/// Hand-written replacements for members WebKit implemented in its JavaScript bindings (see `GLUE_OVERRIDES` in the plan).
pub fn overrides(_g: Group, group: &str) -> String {
    if group == "web_animations" {
        return WEB_ANIMATIONS.to_string();
    }
    if group == "html" {
        return HTML.to_string();
    }
    if group != "dom" {
        return String::new();
    }
    "\
// EventTarget.addEventListener: the options are either a dictionary or the `capture` flag.
inline void addEventListener(WebCore::EventTarget& target, WTF::AtomString&& type, WTF::RefPtr<WebCore::EventListener>&& listener, std::optional<WTF::Variant<WebCore::AddEventListenerOptions, bool>>&& options)
{
    if (!listener)
        return;
    WebCore::AddEventListenerOptions resolved;
    if (options) {
        WTF::switchOn(*options, [&](WebCore::AddEventListenerOptions& dictionary) {
            resolved = WTF::move(dictionary);
        }, [&](bool capture) {
            resolved.capture = capture;
        });
    }
    target.addEventListener(type, listener.releaseNonNull(), resolved);
}

// EventTarget.removeEventListener.
inline void removeEventListener(WebCore::EventTarget& target, WTF::AtomString&& type, WTF::RefPtr<WebCore::EventListener>&& listener, std::optional<WTF::Variant<WebCore::EventListenerOptions, bool>>&& options)
{
    if (!listener)
        return;
    WebCore::EventListenerOptions resolved;
    if (options) {
        WTF::switchOn(*options, [&](WebCore::EventListenerOptions& dictionary) {
            resolved = dictionary;
        }, [&](bool capture) {
            resolved.capture = capture;
        });
    }
    target.removeEventListener(type, *listener, resolved);
}

// EventTarget.dispatchEvent: events dispatched through the API are untrusted.
inline WebCore::ExceptionOr<bool> dispatchEvent(WebCore::EventTarget& target, WebCore::Event& event)
{
    if (!event.isInitialized() || event.isBeingDispatched())
        return WebCore::Exception { WebCore::ExceptionCode::InvalidStateError };
    event.setUntrusted();
    target.dispatchEvent(event);
    return event.legacyReturnValue();
}

// Document.URL and Document.documentURI: the document's URL, about:blank when it has none.
inline WTF::String documentURL(WebCore::Document& document)
{
    auto& url = document.url();
    return url.isEmpty() ? WTF::aboutBlankURL().string() : url.string();
}

// Event.composedPath: without what is inside a closed shadow tree, as seen from where the event is now.
inline WTF::Vector<WTF::Ref<WebCore::EventTarget>> composedPath(WebCore::Event& event)
{
    return event.composedPath();
}

// Element.shadowRoot: only open shadow roots are visible.
inline WebCore::ShadowRoot* openShadowRoot(WebCore::Element& element)
{
    auto* root = element.shadowRoot();
    return root && root->mode() == WebCore::ShadowRootMode::Open ? root : nullptr;
}

"
    .to_string()
}
