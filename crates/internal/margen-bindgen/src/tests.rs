//! Unit tests of the type mappings: one small IDL interface per test, checked in all three outputs.

use crate::idl::Features;
use crate::plan::Function;
use crate::{emit_c, emit_cpp, emit_rust, parse_sources, Bindings};

const BASE: &str = "interface Node { }; interface Document : Node { };\n";

fn bind(idl: &str) -> Bindings {
    let features = Features::default();
    let text = format!("{BASE}{idl}");
    let files = parse_sources(&[("dom/Element.idl", &text)], &features).expect("test IDL parses");
    Bindings::build(files, features)
}

fn function<'a>(b: &'a Bindings, c_name: &str) -> &'a Function {
    b.plan.functions.iter().find(|f| f.c_name == c_name).unwrap_or_else(|| {
        let names: Vec<_> = b.plan.functions.iter().map(|f| f.c_name.as_str()).collect();
        let skipped: Vec<_> = b.plan.reports.iter().flat_map(|r| r.skipped.iter().map(|s| format!("{}: {}", s.member, s.skip.detail))).collect();
        panic!("no function {c_name}; have {names:?}; skipped {skipped:?}")
    })
}

/// The C prototype, the C++ glue and the Rust wrapper of one function.
struct Out {
    c: String,
    cpp: String,
    rust: String,
}

fn out(b: &Bindings, c_name: &str) -> Out {
    let f = function(b, c_name);
    Out { c: emit_c::prototype(f), cpp: emit_cpp::function_body(&b.model, f), rust: emit_rust::function_wrapper(&b.model, f) }
}

fn header(b: &Bindings) -> String {
    let g = b.model.group_of_name("Widget").expect("Widget is in a group");
    emit_c::header(&b.model, &b.plan, &b.decls, g)
}

/// The skip reason of member `member` of `iface`, as the coverage report shows it.
fn skip_of(b: &Bindings, iface: &str, member: &str) -> String {
    let r = b.plan.reports.iter().find(|r| r.name == iface).expect("interface reported");
    let s = r
        .skipped
        .iter()
        .find(|s| s.member == member)
        .unwrap_or_else(|| panic!("{member} not skipped: {:?}", r.skipped.iter().map(|s| &s.member).collect::<Vec<_>>()));
    format!("{}: {}", s.skip.kind.label(), s.skip.detail)
}

#[test]
fn booleans() {
    let b = bind("interface Widget { attribute boolean on; };");
    let get = out(&b, "margen_widget_on");
    assert_eq!(get.c, "bool margen_widget_on(margen_widget* self)");
    assert!(get.rust.contains("pub fn on(&self) -> bool {"), "{}", get.rust);
    assert!(get.cpp.contains("callDirect<bool>"), "{}", get.cpp);
    let set = out(&b, "margen_widget_set_on");
    assert_eq!(set.c, "margen_status margen_widget_set_on(margen_widget* self, bool value)");
    assert!(set.rust.contains("pub fn set_on(&self, value: bool) -> Result<(), DomException> {"), "{}", set.rust);
    assert!(set.cpp.contains("impl.setOn(v_1)"), "{}", set.cpp);
}

#[test]
fn integers_and_floats() {
    let b = bind(
        "interface Widget { attribute byte a; attribute octet b; attribute short c; attribute unsigned short d; attribute long e; \
         attribute unsigned long f; attribute long long g; attribute unsigned long long h; attribute float i; attribute unrestricted double j; };",
    );
    for (name, c, rust) in [
        ("a", "int8_t", "i8"),
        ("b", "uint8_t", "u8"),
        ("c", "int16_t", "i16"),
        ("d", "uint16_t", "u16"),
        ("e", "int32_t", "i32"),
        ("f", "uint32_t", "u32"),
        ("g", "int64_t", "i64"),
        ("h", "uint64_t", "u64"),
        ("i", "float", "f32"),
        ("j", "double", "f64"),
    ] {
        let get = out(&b, &format!("margen_widget_{name}"));
        assert_eq!(get.c, format!("{c} margen_widget_{name}(margen_widget* self)"));
        assert!(get.rust.contains(&format!("pub fn {name}(&self) -> {rust} {{")), "{}", get.rust);
        let set = out(&b, &format!("margen_widget_set_{name}"));
        assert_eq!(set.c, format!("margen_status margen_widget_set_{name}(margen_widget* self, {c} value)"));
        assert!(set.rust.contains(&format!("value: {rust})")), "{}", set.rust);
    }
}

#[test]
fn nullable_numbers() {
    let b = bind("interface Widget { attribute long? limit; };");
    let get = out(&b, "margen_widget_limit");
    assert_eq!(get.c, "margen_optional_i32 margen_widget_limit(margen_widget* self)");
    assert!(get.rust.contains("pub fn limit(&self) -> Option<i32> {"), "{}", get.rust);
    let set = out(&b, "margen_widget_set_limit");
    assert_eq!(set.c, "margen_status margen_widget_set_limit(margen_widget* self, margen_optional_i32 value)");
    assert!(set.rust.contains("value: Option<i32>"), "{}", set.rust);
    assert!(set.cpp.contains("optionalFromC(value)"), "{}", set.cpp);
}

#[test]
fn strings() {
    let b = bind(
        "interface Widget { attribute DOMString name; [AtomString] attribute DOMString id; attribute USVString url; \
         attribute DOMString? title; [LegacyNullToEmptyString] attribute DOMString text; };",
    );
    // Strings in are borrowed (margen_str, &str); strings out are owned (margen_string, String).
    let get = out(&b, "margen_widget_name");
    assert_eq!(get.c, "margen_string margen_widget_name(margen_widget* self)");
    assert!(get.rust.contains("pub fn name(&self) -> String {"), "{}", get.rust);
    let set = out(&b, "margen_widget_set_name");
    assert_eq!(set.c, "margen_status margen_widget_set_name(margen_widget* self, margen_str value)");
    assert!(set.rust.contains("value: &str"), "{}", set.rust);
    assert!(set.cpp.contains("fromC(value)"), "{}", set.cpp);
    // [AtomString] changes only the C++ conversion.
    let atom = out(&b, "margen_widget_set_id");
    assert_eq!(atom.c, "margen_status margen_widget_set_id(margen_widget* self, margen_str value)");
    assert!(atom.cpp.contains("WTF::AtomString { fromC(value) }"), "{}", atom.cpp);
    assert_eq!(out(&b, "margen_widget_set_url").c, "margen_status margen_widget_set_url(margen_widget* self, margen_str value)");
    // Nullable: a null data pointer is null.
    let title = out(&b, "margen_widget_title");
    assert!(title.rust.contains("pub fn title(&self) -> Option<String> {"), "{}", title.rust);
    assert!(out(&b, "margen_widget_set_title").rust.contains("value: Option<&str>"));
    // [LegacyNullToEmptyString]: null becomes the empty string.
    assert!(out(&b, "margen_widget_set_text").cpp.contains("fromCNullToEmpty(value)"));
}

#[test]
fn interfaces_and_inheritance() {
    let b = bind("interface Widget { readonly attribute Widget? parent; readonly attribute Widget self; }; interface Button : Widget { };");
    let parent = out(&b, "margen_widget_parent");
    assert_eq!(parent.c, "margen_widget* margen_widget_parent(margen_widget* self)");
    assert!(parent.rust.contains("pub fn parent(&self) -> Option<Widget> {"), "{}", parent.rust);
    assert!(out(&b, "margen_widget_self").rust.contains("pub fn self_(&self) -> Widget {"));
    // Upcasts are free, downcasts checked; handles are released and retained.
    let h = header(&b);
    for line in [
        "MARGEN_API void margen_button_release(margen_button* self);",
        "MARGEN_API margen_button* margen_button_retain(margen_button* self);",
        "MARGEN_API margen_button* margen_button_downcast(margen_widget* object);",
        "MARGEN_INLINE margen_widget* margen_button_as_widget(margen_button* self) { return (margen_widget*)self; }",
    ] {
        assert!(h.contains(line), "missing {line}\n{h}");
    }
    assert!(!h.contains("margen_widget_downcast"), "a root interface has no downcast");
}

#[test]
fn no_downcast_without_runtime_type() {
    // WebCore cannot tell a DOMRect from a DOMRectReadOnly, so there is no checked downcast.
    let b = bind("interface Widget { }; interface DOMRectReadOnly { }; interface DOMRect : DOMRectReadOnly { };");
    let g = b.model.group_of_name("DOMRect").unwrap();
    let h = emit_c::header(&b.model, &b.plan, &b.decls, g);
    assert!(!h.contains("margen_dom_rect_downcast"), "{h}");
    assert!(h.contains("margen_dom_rect_as_dom_rect_read_only"), "{h}");
}

#[test]
fn enums() {
    let b = bind(r#"enum WidgetMode { "open", "closed", "no-preference" }; interface Widget { attribute WidgetMode mode; attribute WidgetMode? fallback; };"#);
    let h = header(&b);
    assert!(h.contains("MARGEN_WIDGET_MODE_NO_PREFERENCE = 2, /* \"no-preference\" */"), "{h}");
    assert!(h.contains("typedef struct margen_optional_widget_mode { bool has_value; margen_widget_mode value; } margen_optional_widget_mode;"), "{h}");
    // `mode` collides with nothing, but getters named like their type get a get_ prefix (section 11).
    let get = b.plan.functions.iter().find(|f| f.idl_name == "mode" && f.c_name.ends_with("mode") && !f.c_name.contains("set_")).unwrap();
    assert_eq!(emit_c::prototype(get), format!("margen_widget_mode {}(margen_widget* self)", get.c_name));
    let set = out(&b, "margen_widget_set_mode");
    assert_eq!(set.c, "margen_status margen_widget_set_mode(margen_widget* self, margen_widget_mode value)");
    assert!(set.rust.contains("value: WidgetMode"), "{}", set.rust);
    assert!(set.cpp.contains("enumFromC(value)") && set.cpp.contains("typeError"), "values outside the enum are rejected\n{}", set.cpp);
    let opt = out(&b, "margen_widget_set_fallback");
    assert!(opt.rust.contains("value: Option<WidgetMode>"), "{}", opt.rust);
}

#[test]
fn dictionaries() {
    let b = bind(
        r#"dictionary WidgetOptions { boolean flag = false; DOMString label; long count = 3; };
           interface Widget { undefined configure(optional WidgetOptions options = {}); WidgetOptions current(); };"#,
    );
    let h = header(&b);
    assert!(h.contains("    size_t struct_size; /* sizeof(margen_widget_options) */"), "{h}");
    assert!(h.contains("    int32_t count; /* default: 3 */"), "{h}");
    assert!(h.contains("MARGEN_API void margen_widget_options_default(margen_widget_options* out);"), "{h}");
    // Results own their strings.
    assert!(h.contains("struct margen_widget_options_result {\n    bool flag;\n    margen_string label;"), "{h}");
    let set = out(&b, "margen_widget_configure");
    assert_eq!(set.c, "margen_status margen_widget_configure(margen_widget* self, const margen_widget_options* options /* optional */)");
    assert!(set.rust.contains("options: Option<&WidgetOptions>"), "{}", set.rust);
    assert!(set.cpp.contains("dictFromC(options, v_1)"), "{}", set.cpp);
    let get = out(&b, "margen_widget_current");
    assert_eq!(get.c, "margen_status margen_widget_current(margen_widget* self, margen_widget_options_result* result)");
    assert!(get.rust.contains("-> Result<WidgetOptions, DomException>"), "{}", get.rust);
}

#[test]
fn sequences_frozen_arrays_and_variadics() {
    let b = bind(
        "interface Widget { undefined setNames(sequence<DOMString> names); sequence<Widget> children(); \
         readonly attribute FrozenArray<DOMString> tags; undefined addAll(DOMString... names); };",
    );
    let set = out(&b, "margen_widget_set_names");
    assert_eq!(set.c, "margen_status margen_widget_set_names(margen_widget* self, margen_str_slice names)");
    assert!(set.rust.contains("names: &[&str]"), "{}", set.rust);
    let get = out(&b, "margen_widget_children");
    assert_eq!(get.c, "margen_status margen_widget_children(margen_widget* self, margen_widget_array* result)");
    assert!(get.rust.contains("-> Result<Vec<Widget>, DomException>"), "{}", get.rust);
    assert!(header(&b).contains("typedef struct margen_widget_array { margen_widget** items; size_t len; } margen_widget_array;"));
    let tags = out(&b, "margen_widget_tags");
    assert_eq!(tags.c, "margen_string_array margen_widget_tags(margen_widget* self)");
    assert!(tags.rust.contains("pub fn tags(&self) -> Vec<String> {"), "{}", tags.rust);
    let var = out(&b, "margen_widget_add_all");
    assert_eq!(var.c, "margen_status margen_widget_add_all(margen_widget* self, margen_str_slice names)");
    assert!(var.cpp.contains("WTF::FixedVector<WTF::String>"), "{}", var.cpp);
}

#[test]
fn unions() {
    let b = bind("typedef (Widget or DOMString) WidgetOrString; interface Widget { undefined put(WidgetOrString value); WidgetOrString pick(); };");
    let h = header(&b);
    assert!(h.contains("MARGEN_WIDGET_OR_STRING_WIDGET = 0,"), "{h}");
    assert!(h.contains("MARGEN_WIDGET_OR_STRING_NONE = -1 /* null; only in results */"), "{h}");
    let put = out(&b, "margen_widget_put");
    assert_eq!(put.c, "margen_status margen_widget_put(margen_widget* self, margen_widget_or_string value)");
    assert!(put.rust.contains("value: &WidgetOrString"), "{}", put.rust);
    assert!(put.cpp.contains("WTF::Variant<WTF::Ref<WebCore::Widget>, WTF::String>"), "{}", put.cpp);
    let pick = out(&b, "margen_widget_pick");
    assert_eq!(pick.c, "margen_status margen_widget_pick(margen_widget* self, margen_widget_or_string_result* result)");
    assert!(pick.rust.contains("-> Result<WidgetOrString, DomException>"), "{}", pick.rust);
}

#[test]
fn callbacks() {
    let b = bind(
        "interface MutationRecord { }; interface MutationObserver { constructor(MutationCallback callback); }; \
         callback MutationCallback = undefined (sequence<MutationRecord> mutations, MutationObserver observer); interface Widget { };",
    );
    let h = header(&b);
    assert!(h.contains("typedef struct margen_mutation_callback {"), "{h}");
    assert!(
        h.contains("typedef void (*margen_mutation_callback_fn)(void* user_data, margen_mutation_record_slice mutations, margen_mutation_observer* observer);"),
        "{h}"
    );
    assert!(h.contains("    void* user_data;\n    margen_free_fn free_user_data;"), "{h}");
    // A constructor taking a callback names the document the callback belongs to (section 9).
    let new = out(&b, "margen_mutation_observer_new");
    assert_eq!(
        new.c,
        "margen_status margen_mutation_observer_new(margen_document* document, margen_mutation_callback callback, margen_mutation_observer** result)"
    );
    assert!(new.rust.contains("pub fn new(document: &Document, callback: impl Fn("), "{}", new.rust);
    assert!(new.cpp.contains("MargenMutationCallback::create(context, callback)"), "{}", new.cpp);
    // A callback without a hand-written adapter is reported, not dropped.
    let b = bind("callback WidgetCallback = undefined (Widget widget); interface Widget { undefined watch(WidgetCallback callback); };");
    assert!(skip_of(&b, "Widget", "watch(callback)").contains("has no C adapter yet"));
}

#[test]
fn callback_interfaces() {
    let b = bind(
        "callback interface NodeFilter { const unsigned short FILTER_ACCEPT = 1; unsigned short acceptNode(Node node); }; \
         interface Widget { };",
    );
    let h = emit_c::header(&b.model, &b.plan, &b.decls, b.model.group_of_name("NodeFilter").unwrap());
    assert!(h.contains("typedef uint16_t (*margen_node_filter_accept_node_fn)(void* user_data, margen_node* node);"), "{h}");
    assert!(h.contains("MARGEN_API margen_node_filter* margen_node_filter_new(margen_node_filter_accept_node_fn accept_node, void* user_data, margen_free_fn free_user_data);"), "{h}");
    assert!(h.contains("#define MARGEN_NODE_FILTER_FILTER_ACCEPT ((uint16_t)1)"), "{h}");
}

#[test]
fn exceptions_return_status() {
    let b = bind("interface Widget { [MayThrowException] undefined fail(); readonly attribute long width; };");
    let fail = out(&b, "margen_widget_fail");
    assert_eq!(fail.c, "margen_status margen_widget_fail(margen_widget* self)");
    assert!(fail.rust.contains("pub fn fail(&self) -> Result<(), DomException> {"), "{}", fail.rust);
    assert!(fail.cpp.contains("return call("), "{}", fail.cpp);
    // Plain getters cannot fail and return the value.
    assert_eq!(out(&b, "margen_widget_width").c, "int32_t margen_widget_width(margen_widget* self)");
}

#[test]
fn overloads_statics_constructors_and_constants() {
    let b = bind(
        "interface Widget { constructor(DOMString name); const unsigned short FIRST = 1; static long count(); \
         undefined resize(long width); undefined resize(DOMString size); };",
    );
    assert_eq!(out(&b, "margen_widget_new").c, "margen_status margen_widget_new(margen_str name, margen_widget** result)");
    assert!(out(&b, "margen_widget_new").cpp.contains("WebCore::Widget::create(WTF::move(v_1))"));
    let count = out(&b, "margen_widget_count");
    assert_eq!(count.c, "margen_status margen_widget_count(int32_t* result)");
    assert!(count.rust.contains("pub fn count() -> Result<i32, DomException> {"), "{}", count.rust);
    // The first overload keeps the plain name; the others add their parameter names (section 11).
    assert_eq!(out(&b, "margen_widget_resize").c, "margen_status margen_widget_resize(margen_widget* self, int32_t width)");
    assert_eq!(out(&b, "margen_widget_resize_size").c, "margen_status margen_widget_resize_size(margen_widget* self, margen_str size)");
    assert!(header(&b).contains("#define MARGEN_WIDGET_FIRST ((uint16_t)1) /* Widget.FIRST */"));
}

#[test]
fn javascript_only_members_are_reported() {
    let b = bind("interface Widget { any data(); Promise<undefined> later(); attribute EventHandler onchange; undefined take(object o); };");
    assert!(skip_of(&b, "Widget", "data()").starts_with("JavaScript-only type"));
    assert!(skip_of(&b, "Widget", "later()").starts_with("returns a Promise"));
    assert!(skip_of(&b, "Widget", "attribute onchange").starts_with("event handler attribute"));
    assert!(skip_of(&b, "Widget", "take(o)").starts_with("JavaScript-only type"));
}

#[test]
fn webkit_dialect() {
    // Preprocessing, partial interfaces, mixins, [Conditional] and [EnabledBySetting].
    let features = Features::from_cmakeconfig("#define ENABLE_ON 1\n#define ENABLE_OFF 0\n");
    let text = "interface Node { }; interface Document : Node { };\n\
                interface Widget : Node {\n\
                #if ENABLE(ON)\n    readonly attribute long kept;\n#endif\n\
                #if ENABLE(OFF)\n    readonly attribute long dropped;\n#endif\n\
                    [Conditional=OFF] readonly attribute long conditional;\n\
                    [EnabledBySetting=WidgetsEnabled] readonly attribute long gated;\n\
                    [ImplementedAs=realName] readonly attribute long renamed;\n\
                };\n\
                partial interface Widget { readonly attribute long fromPartial; };\n\
                interface mixin WidgetMixin { readonly attribute long fromMixin; };\n\
                Widget includes WidgetMixin;\n";
    let files = parse_sources(&[("dom/Element.idl", text)], &features).unwrap();
    let b = Bindings::build(files, features);
    let names: Vec<&str> = b.plan.functions.iter().filter(|f| f.iface == "Widget").map(|f| f.c_name.as_str()).collect();
    assert!(names.contains(&"margen_widget_kept"), "{names:?}");
    assert!(!names.iter().any(|n| n.contains("dropped")), "{names:?}");
    assert!(names.contains(&"margen_widget_from_partial") && names.contains(&"margen_widget_from_mixin"), "{names:?}");
    assert!(skip_of(&b, "Widget", "readonly attribute conditional").starts_with("feature compiled out"));
    // A setting gate on a node checks the node's document settings and can fail.
    let gated = out(&b, "margen_widget_gated");
    assert_eq!(gated.c, "margen_status margen_widget_gated(margen_widget* self, int32_t* result)");
    assert!(gated.cpp.contains("widgetsEnabled"), "{}", gated.cpp);
    assert!(out(&b, "margen_widget_renamed").cpp.contains("impl.realName()"));
}

#[test]
fn output_is_deterministic() {
    let idl = r#"enum E { "a" }; dictionary D { E e = "a"; }; interface Widget { undefined f(optional D d = {}); attribute E e; };"#;
    let a = bind(idl);
    let b = bind(idl);
    let g = a.model.group_of_name("Widget").unwrap();
    assert_eq!(emit_c::header(&a.model, &a.plan, &a.decls, g), emit_c::header(&b.model, &b.plan, &b.decls, g));
    assert_eq!(emit_rust::module(&a.model, &a.plan, &a.decls, g), emit_rust::module(&b.model, &b.plan, &b.decls, g));
}

#[test]
fn cpp_names_of_dictionaries_and_enumerations() {
    // WebKit's rule: a file's main definition (interface, else callback, else the dictionary named like the file) is a
    // top-level class, and the file's other dictionaries and enumerations are nested in it.
    let features = Features::default();
    let files = parse_sources(
        &[
            ("dom/Element.idl", "interface Node { }; interface Document : Node { }; interface Widget { };"),
            ("dom/MutationObserver.idl", "dictionary MutationObserverInit { boolean childList = false; }; interface MutationObserver { };"),
            ("dom/AriaNotifyOptions.idl", r#"enum AriaNotificationPriority { "normal", "high" }; dictionary AriaNotifyOptions { AriaNotificationPriority priority; };"#),
            ("dom/ShadowRootInit.idl", r#"enum ShadowRootMode { "open", "closed" }; dictionary ShadowRootInit { ShadowRootMode mode; };"#),
        ],
        &features,
    )
    .unwrap();
    let b = Bindings::build(files, features);
    assert_eq!(b.model.cpp_dictionary("MutationObserverInit"), "WebCore::MutationObserver::Init");
    assert_eq!(b.model.cpp_dictionary("AriaNotifyOptions"), "WebCore::AriaNotifyOptions");
    assert_eq!(b.model.cpp_enum("AriaNotificationPriority"), "WebCore::AriaNotifyOptions::NotificationPriority");
    assert_eq!(b.model.cpp_enum("ShadowRootMode"), "WebCore::ShadowRootInit::Mode");
}

/// The glue header of the group that holds `Widget`, with every engine header assumed present.
fn glue_header(b: &Bindings) -> String {
    let g = b.model.group_of_name("Widget").expect("Widget is in a group");
    let engine = emit_cpp::Engine { headers: None, type_checked: None };
    emit_cpp::group_header(&b.model, &b.plan, &b.decls, &engine, g)
}

#[test]
fn defaults_of_optional_arguments() {
    let b = bind(
        r#"dictionary WidgetOptions { boolean deep = false; };
           interface Widget {
             undefined copy(optional (boolean or WidgetOptions) options = false);
             undefined open(optional (DOMString or WidgetOptions) options = {});
             undefined show(optional DOMString type = "text/html");
           };"#,
    );
    // WebCore takes the plain union, so the glue builds the IDL default when the caller passes null.
    let copy = out(&b, "margen_widget_copy");
    assert!(copy.c.contains("const margen_bool_or_widget_options* options /* optional, default: false */"), "{}", copy.c);
    assert!(copy.cpp.contains("if (!v_1)\n        v_1.emplace(WTF::InPlaceIndex<0>, false);"), "{}", copy.cpp);
    assert!(copy.cpp.contains("impl.copy(WTF::move(*v_1))"), "{}", copy.cpp);
    let open = out(&b, "margen_widget_open");
    assert!(open.cpp.contains("v_1.emplace(WTF::InPlaceIndex<1>);"), "{}", open.cpp);
    // A string default is applied when the C string is null.
    let show = out(&b, "margen_widget_show");
    assert!(show.cpp.contains(r#"WTF::String v_1 = type.data ? WTF::String { fromC(type) } : WTF::String { WTF::String::fromUTF8("text/html") };"#), "{}", show.cpp);
}

#[test]
fn atom_strings() {
    let b = bind(
        r#"interface Widget {
             [Reflect] attribute DOMString title;
             getter DOMString? (DOMString name);
             undefined plain(DOMString value);
           };"#,
    );
    // Reflected attributes are set through setAttributeWithoutSynchronization, which takes an AtomString.
    let set = out(&b, "margen_widget_set_title");
    assert!(set.cpp.contains("auto v_1 = WTF::AtomString { fromC(value) };"), "{}", set.cpp);
    assert!(set.cpp.contains("impl.setAttributeWithoutSynchronization(WebCore::HTMLNames::titleAttr, WTF::move(v_1))"), "{}", set.cpp);
    // Named property getters get the name as an AtomString, as in WebKit's JavaScript bindings.
    let named = out(&b, "margen_widget_named_item");
    assert!(named.cpp.contains("auto v_1 = WTF::AtomString { fromC(name) };"), "{}", named.cpp);
    let plain = out(&b, "margen_widget_plain");
    assert!(plain.cpp.contains("auto v_1 = fromC(value);"), "{}", plain.cpp);
}

#[test]
fn dictionaries_with_required_objects() {
    let b = bind(
        r#"dictionary WidgetInit { boolean bubbles = false; };
           dictionary WidgetRangeInit : WidgetInit { required Node start; required unsigned long offset; };
           interface Widget { constructor(WidgetRangeInit init); };"#,
    );
    // The C++ struct holds a Ref<Node>, so it has no default constructor: it is created from the object members, then
    // the other members are assigned.
    let h = glue_header(&b);
    let cpp = b.model.cpp_dictionary("WidgetRangeInit");
    assert!(h.contains(&format!("inline margen_status dictFromC(const margen_widget_range_init* in, std::optional<{cpp}>& out)")), "{h}");
    assert!(h.contains("if (!c.start) return nullArgument(\"WidgetRangeInit.start\");"), "{h}");
    assert!(h.contains(&format!("out.emplace({cpp} {{ {{ }}, WTF::move(v_1), {{ }} }});")), "{h}");
    assert!(h.contains("assignMember(out->bubbles, v_2);"), "{h}");
    assert!(h.contains("assignMember(out->offset, v_3);"), "{h}");
    let new = out(&b, "margen_widget_new");
    assert!(new.cpp.contains(&format!("std::optional<{cpp}> v_1;")), "{}", new.cpp);
    assert!(new.cpp.contains("WebCore::Widget::create(WTF::move(*v_1))"), "{}", new.cpp);
}

#[test]
fn variadic_objects_are_passed_as_references() {
    let b = bind("interface Widget { undefined adopt(Node... nodes); };");
    let adopt = out(&b, "margen_widget_adopt");
    assert_eq!(adopt.c, "margen_status margen_widget_adopt(margen_widget* self, margen_node_slice nodes)");
    assert!(adopt.cpp.contains("WTF::FixedVector<std::reference_wrapper<WebCore::Node>> variadic_3 { WTF::move(variadic_3_items) };"), "{}", adopt.cpp);
}

/// The generated file `name` of a language's package.
fn package_file(files: Vec<(String, String)>, name: &str) -> String {
    files.into_iter().find(|(path, _)| path.ends_with(name)).unwrap_or_else(|| panic!("no {name}")).1
}

#[test]
fn an_assignment_to_a_forwarding_attribute_reaches_its_target() {
    let b = bind(
        "interface Label { readonly attribute long size; }; interface Text : Label { attribute DOMString cssText; };
         interface Widget { [PutForwards=cssText] readonly attribute Text styleText; [PutForwards=size] readonly attribute Text fixed; };",
    );
    let python = crate::emit_python::all(&b.model, &b.plan, &b.decls);
    let module = package_file(python.clone(), "web.py");
    assert!(module.contains("    @style_text.setter\n    def style_text(self, value):\n        self.style_text.css_text = value\n"), "{module}");
    assert!(!module.contains("@fixed.setter"), "the attribute it forwards to is read-only\n{module}");
    let stubs = package_file(python, "web.pyi");
    assert!(stubs.contains("    @style_text.setter\n    def style_text(self, value: str) -> None: ...\n"), "{stubs}");
    let js = crate::emit_js::all(&crate::scope::Scope::new(&b.model, &b.plan, &b.decls), &b.decls);
    let module = package_file(js.clone(), "web.js");
    assert!(module.contains("  set styleText(value) {\n    this.styleText.cssText = value;\n  }\n"), "{module}");
    let types = package_file(js, "web.d.ts");
    assert!(types.contains("  get styleText(): Text;\n  set styleText(value: string);\n"), "{types}");
    assert!(types.contains("  readonly fixed: Text;\n"), "{types}");
}

#[test]
fn overloads_that_only_the_number_of_arguments_tells_apart() {
    let b = bind(
        "dictionary MoveOptions { double left; };
         interface Widget { undefined move(optional MoveOptions options = {}); undefined move(double x, double y); };",
    );
    let python = crate::emit_python::all(&b.model, &b.plan, &b.decls);
    let js = crate::emit_js::all(&crate::scope::Scope::new(&b.model, &b.plan, &b.decls), &b.decls);
    let module = package_file(python, "web.py");
    let method = "    def move(self, x=MISSING, y=MISSING, **options):\n";
    let body = "        if x is MISSING and y is MISSING:
            check(_c.margen_widget_move(self._ptr, MOVE_OPTIONS.optional_arg(options)))
            return
        if options or x is MISSING or y is MISSING:
            raise TypeError(\"move takes x and y, or keyword arguments\")
        check(_c.margen_widget_move_x_y(self._ptr, number(x), number(y)))
";
    assert!(module.contains(method) && module.contains(body), "{module}");
    let module = package_file(js, "bun/web.js");
    let body = "    if (arguments.length <= 1) {
      rt.check(_c.margen_widget_move(rt.self(this), MOVE_OPTIONS.arg(x)));
      return;
    }
    rt.check(_c.margen_widget_move_x_y(rt.self(this), Number(x), Number(y)));
";
    assert!(module.contains(body), "{module}");
}

#[test]
fn a_number_that_may_be_left_out_is_not_zero() {
    let b = bind("interface Widget { undefined scale(optional double x = 1, optional double y); };");
    let python = crate::emit_python::all(&b.model, &b.plan, &b.decls);
    let js = crate::emit_js::all(&crate::scope::Scope::new(&b.model, &b.plan, &b.decls), &b.decls);
    let module = package_file(python, "web.py");
    assert!(module.contains("check(_c.margen_widget_scale(self._ptr, number(x), OptionalF64.make(y)))"), "{module}");
    let module = package_file(js.clone(), "bun/web.js");
    assert!(module.contains("rt.check(_c.margen_widget_scale(rt.self(this), Number(x), rt.optionalF64(y)));"), "{module}");
    let abi = package_file(js, "bun/abi.js");
    assert!(abi.contains(r#"margen_widget_scale: ["status", "ptr", "f64", "optional_f64"]"#), "{abi}");
}

#[test]
fn escaped_identifiers_and_custom_constructors() {
    let b = bind("interface Widget { [Custom] constructor(); static Widget _any(sequence<Widget> widgets); };");
    // WebIDL's leading underscore escapes a keyword and is not part of the name.
    let any = out(&b, "margen_widget_any");
    assert!(any.cpp.contains("WebCore::Widget::any("), "{}", any.cpp);
    assert_eq!(skip_of(&b, "Widget", "constructor()"), "custom JavaScript binding with no C ABI override yet: [Custom] constructor");
}

#[test]
fn narrowed_unions_are_widened_for_webcore() {
    // CSSNumericValue is defined in a file outside the bound API set, so the C API takes `CSSNumberish?` as a nullable
    // double; WebCore takes the whole union (or a class built from it), which the glue's `widen` converts to.
    let features = Features::default();
    let widget = format!(
        "{BASE}{}",
        r#"typedef (double or CSSNumericValue) CSSNumberish;
           interface Widget {
             attribute CSSNumberish? startTime;
             undefined seek(CSSNumberish time, double rate);
           };"#
    );
    let files = parse_sources(&[("dom/Element.idl", &widget), ("css/typedom/CSSNumericValue.idl", "interface CSSNumericValue { };")], &features).unwrap();
    let b = Bindings::build(files, features);
    let seek = out(&b, "margen_widget_seek");
    assert!(seek.c.contains("double time"), "{}", seek.c);
    assert!(seek.cpp.contains("impl.seek(widen(v_1), v_2)"), "{}", seek.cpp);
    assert!(!seek.cpp.contains("widen(v_2)"), "a plain double is passed as it is\n{}", seek.cpp);
    let set = out(&b, "margen_widget_set_start_time");
    assert!(set.c.contains("margen_optional_f64 value"), "{}", set.c);
    assert!(set.cpp.contains("impl.setStartTime(widen("), "{}", set.cpp);
    // The engine may return a value the C type cannot hold, so the getter is not generated.
    assert_eq!(skip_of(&b, "Widget", "attribute startTime"), "uses a type outside the bound API set: CSSNumericValue (css/typedom/CSSNumericValue.idl)");
}

/// `DOMQuad(p1, p2, p3, p4)`: four points of one kind. Only an options dictionary is keyword arguments in Python.
#[test]
fn the_last_of_several_like_dictionaries_is_no_options_dictionary() {
    let b = bind(
        "dictionary Point { double x = 0; };\ndictionary Options { boolean on = false; };\n\
         interface Widget { undefined corners(optional Point p1 = {}, optional Point p2 = {}); undefined move(optional Point to = {}, optional Options how = {}); };",
    );
    let keywords = |c_name: &str| crate::emit_python::keyword_dictionary(function(&b, c_name)).map(|p| p.idl_name.clone());
    assert_eq!(keywords("margen_widget_corners"), None);
    assert_eq!(keywords("margen_widget_move").as_deref(), Some("how"));
}
