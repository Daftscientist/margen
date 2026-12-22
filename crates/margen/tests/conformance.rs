//! Runs the shared conformance suite (bindings/conformance/cases.json) against the engine, through the Rust API.
//!
//! The suite lists what every language binding must do; this file is Rust's half: it reads the cases and carries out each
//! step with the generated web API and the `Window`. The vocabulary is described in bindings/conformance/README.md. The
//! result of every case is written to the file named by MARGEN_CONFORMANCE_REPORT (default: the test's scratch
//! directory), which bindings/conformance/check.py reads.
//!
//! One test, because the counters it checks after every case (live objects, strings, wrong-thread calls) count for the
//! whole process. The calls are made on the test's thread and handed to the engine's own.

use std::collections::HashMap;
use std::path::PathBuf;
use std::sync::{Arc, Mutex, Weak};

use margen::dom::{
    AddEventListenerOptions, AddEventListenerOptionsOrBool, Document, DomTokenList, Element, Event, EventInit, EventListener, EventTarget, Node,
};
use margen::{DomException, Window, WindowInit};
use margen_abi::testing;
use serde_json::{Map, Value as Json};

const LANGUAGE: &str = "rust";

/// An engine object, with the type of the interface that returned it.
#[derive(Clone)]
enum Object {
    EventTarget(EventTarget),
    Node(Node),
    Element(Element),
    Document(Document),
    Event(Event),
    EventListener(EventListener),
    DomTokenList(DomTokenList),
}

impl Object {
    /// The engine object's address: every handle of one object holds the same one (docs/BINDINGS.md, section 12).
    fn address(&self) -> usize {
        match self {
            Object::EventTarget(o) => o.as_raw() as usize,
            Object::Node(o) => o.as_raw() as usize,
            Object::Element(o) => o.as_raw() as usize,
            Object::Document(o) => o.as_raw() as usize,
            Object::Event(o) => o.as_raw() as usize,
            Object::EventListener(o) => o.as_raw() as usize,
            Object::DomTokenList(o) => o.as_raw() as usize,
        }
    }

    /// The interfaces the value's type is, most derived first.
    fn interfaces(&self) -> &'static [&'static str] {
        match self {
            Object::EventTarget(_) => &["EventTarget"],
            Object::Node(_) => &["Node", "EventTarget"],
            Object::Element(_) => &["Element", "Node", "EventTarget"],
            Object::Document(_) => &["Document", "Node", "EventTarget"],
            Object::Event(_) => &["Event"],
            Object::EventListener(_) => &["EventListener"],
            Object::DomTokenList(_) => &["DOMTokenList"],
        }
    }

    fn event_target(&self) -> &EventTarget {
        match self {
            Object::EventTarget(o) => o,
            Object::Node(o) => o,
            Object::Element(o) => o,
            Object::Document(o) => o,
            _ => panic!("not an EventTarget"),
        }
    }

    fn node(&self) -> &Node {
        match self {
            Object::Node(o) => o,
            Object::Element(o) => o,
            Object::Document(o) => o,
            _ => panic!("not a Node"),
        }
    }

    fn element(&self) -> &Element {
        match self {
            Object::Element(o) => o,
            _ => panic!("not an Element"),
        }
    }

    fn document(&self) -> &Document {
        match self {
            Object::Document(o) => o,
            _ => panic!("not a Document"),
        }
    }

    fn event(&self) -> &Event {
        match self {
            Object::Event(o) => o,
            _ => panic!("not an Event"),
        }
    }

    fn token_list(&self) -> &DomTokenList {
        match self {
            Object::DomTokenList(o) => o,
            _ => panic!("not a DOMTokenList"),
        }
    }
}

/// A value of the suite: what a step gives and gets.
#[derive(Clone)]
enum Value {
    Null,
    Bool(bool),
    Number(f64),
    String(String),
    List(Vec<Value>),
    Dictionary(String, Map<String, Json>),
    Object(Object),
}

impl Value {
    fn object(&self) -> &Object {
        match self {
            Value::Object(o) => o,
            _ => panic!("not an object"),
        }
    }

    fn text(&self) -> &str {
        match self {
            Value::String(s) => s,
            _ => panic!("not a string"),
        }
    }

    fn describe(&self) -> String {
        match self {
            Value::Null => "null".into(),
            Value::Bool(b) => b.to_string(),
            Value::Number(n) => n.to_string(),
            Value::String(s) if s.len() > 60 => format!("{:?}... ({} bytes)", &s[..s.char_indices().nth(40).map_or(s.len(), |(i, _)| i)], s.len()),
            Value::String(s) => format!("{s:?}"),
            Value::List(items) => format!("[{}]", items.iter().map(Value::describe).collect::<Vec<_>>().join(", ")),
            Value::Dictionary(name, _) => format!("a {name}"),
            Value::Object(o) => format!("a {} at {:#x}", o.interfaces()[0], o.address()),
        }
    }
}

fn optional<T>(value: Option<T>, wrap: impl FnOnce(T) -> Object) -> Value {
    value.map_or(Value::Null, |v| Value::Object(wrap(v)))
}

/// The state of one case: its variables, what its listeners logged, and the callbacks it gave the engine. Shared with
/// the listeners, which read and set variables while the engine calls them.
#[derive(Default)]
struct Context {
    vars: Mutex<HashMap<String, Value>>,
    log: Mutex<Vec<Value>>,
    callbacks: Mutex<Vec<Weak<()>>>,
}

impl Context {
    fn var(&self, name: &str) -> Value {
        self.vars.lock().unwrap().get(name).cloned().unwrap_or_else(|| panic!("no variable {name}"))
    }
}

fn resolve(ctx: &Context, value: &Json) -> Value {
    match value {
        Json::Null => Value::Null,
        Json::Bool(b) => Value::Bool(*b),
        Json::Number(n) => Value::Number(n.as_f64().unwrap()),
        Json::String(s) if s.starts_with('$') => ctx.var(s),
        Json::String(s) => Value::String(s.clone()),
        Json::Array(items) => Value::List(items.iter().map(|i| resolve(ctx, i)).collect()),
        Json::Object(map) => {
            if let Some(name) = map.get("dict").and_then(Json::as_str) {
                let mut fields = map.clone();
                fields.remove("dict");
                Value::Dictionary(name.to_string(), fields)
            } else if let (Some(text), Some(times)) = (map.get("repeat").and_then(Json::as_str), map.get("times").and_then(Json::as_u64)) {
                Value::String(text.repeat(times as usize))
            } else {
                panic!("cannot build a Rust value from {value}")
            }
        }
    }
}

fn flag(fields: &Map<String, Json>, name: &str) -> Option<bool> {
    fields.get(name).and_then(Json::as_bool)
}

fn event_init(value: Option<&Value>) -> Option<EventInit> {
    match value {
        None | Some(Value::Null) => None,
        Some(Value::Dictionary(name, fields)) if name == "EventInit" => Some(EventInit {
            bubbles: flag(fields, "bubbles").unwrap_or(false),
            cancelable: flag(fields, "cancelable").unwrap_or(false),
            composed: flag(fields, "composed").unwrap_or(false),
            ..Default::default()
        }),
        Some(other) => panic!("not an EventInit: {}", other.describe()),
    }
}

fn listener_options(value: Option<&Value>) -> Option<AddEventListenerOptionsOrBool> {
    match value {
        None | Some(Value::Null) => None,
        Some(Value::Bool(b)) => Some(AddEventListenerOptionsOrBool::Bool(*b)),
        Some(Value::Dictionary(name, fields)) if name == "AddEventListenerOptions" => {
            Some(AddEventListenerOptionsOrBool::AddEventListenerOptions(AddEventListenerOptions {
                capture: flag(fields, "capture").unwrap_or(false),
                passive: flag(fields, "passive"),
                once: flag(fields, "once").unwrap_or(false),
                ..Default::default()
            }))
        }
        Some(other) => panic!("not an AddEventListenerOptions or a boolean: {}", other.describe()),
    }
}

/// An EventListener that does what the actions say (bindings/conformance/README.md).
fn make_listener(ctx: &Arc<Context>, actions: &[Json]) -> EventListener {
    let alive = Arc::new(());
    ctx.callbacks.lock().unwrap().push(Arc::downgrade(&alive));
    let context = Arc::downgrade(ctx);
    let actions = actions.to_vec();
    EventListener::new(move |event: &Event| {
        let _alive = &alive;
        let Some(ctx) = context.upgrade() else { return };
        for action in &actions {
            if let Some(kind) = action.get("log").and_then(Json::as_str) {
                let entry = match kind {
                    "type" => Value::String(event.type_()),
                    "currentTargetIs" => {
                        let expected = ctx.var(action["var"].as_str().unwrap());
                        let target = event.current_target().map(|t| t.as_raw() as usize);
                        Value::Bool(target == Some(expected.object().address()))
                    }
                    // The class of the wrapper the listener is given.
                    "eventClass" => Value::String("Event".into()),
                    "text" => Value::String(action["text"].as_str().unwrap().into()),
                    other => panic!("unknown log kind {other}"),
                };
                ctx.log.lock().unwrap().push(entry);
            } else if let Some(name) = action.get("keep").and_then(Json::as_str) {
                ctx.vars.lock().unwrap().insert(name.into(), Value::Object(Object::Event(event.clone())));
            } else if let Some(tag) = action.get("appendChild").and_then(Json::as_str) {
                let document = ctx.var(action["document"].as_str().unwrap());
                let target = event.current_target().expect("dispatching");
                let node = Node::downcast(&target).expect("a node");
                let child = document.object().document().create_element(tag, None).unwrap();
                node.append_child(&child).unwrap();
            } else {
                panic!("the action {action} is not available in Rust");
            }
        }
    })
}

fn live_callbacks(ctx: &Context) -> usize {
    ctx.callbacks.lock().unwrap().iter().filter(|w| w.upgrade().is_some()).count()
}

/// Carries out one operation. `Err` is a failure the library reported.
fn operation(ctx: &Arc<Context>, step: &Json, op: &str, on: Option<&Value>, args: &[Value]) -> Result<Value, DomException> {
    let on = || on.expect("the operation needs a receiver").object();
    let arg = |i: usize| args.get(i).unwrap_or_else(|| panic!("{op} needs argument {}", i + 1));
    Ok(match op {
        // A new, empty HTML document: the one a window without content holds (the window itself is dropped at once).
        "Document.new" => Value::Object(Object::Document(Window::new(WindowInit::default())?.document())),
        "Document.createElement" => Value::Object(Object::Element(on().document().create_element(arg(0).text(), None)?)),
        "Node.nodeName" => Value::String(on().node().node_name()),
        "Node.firstChild" => optional(on().node().first_child(), Object::Node),
        "Node.hasChildNodes" => Value::Bool(on().node().has_child_nodes()?),
        "Node.appendChild" => Value::Object(Object::Node(on().node().append_child(arg(0).object().node())?)),
        "Element.tagName" => Value::String(on().element().tag_name()),
        "Element.id" => Value::String(on().element().id()),
        "Element.setId" => {
            on().element().set_id(arg(0).text())?;
            Value::Null
        }
        "Element.getAttribute" => on().element().get_attribute(arg(0).text())?.map_or(Value::Null, Value::String),
        "Element.setAttribute" => {
            on().element().set_attribute(arg(0).text(), arg(1).text())?;
            Value::Null
        }
        "Element.classList" => Value::Object(Object::DomTokenList(on().element().class_list())),
        "DOMTokenList.add" => {
            let tokens: Vec<&str> = args.iter().map(Value::text).collect();
            on().token_list().add(&tokens)?;
            Value::Null
        }
        "DOMTokenList.value" => Value::String(on().token_list().value()),
        "DOMTokenList.length" => Value::Number(on().token_list().length() as f64),
        "EventTarget.addEventListener" => {
            let listener = match arg(1) {
                Value::Null => None,
                Value::Object(Object::EventListener(l)) => Some(l.clone()),
                other => panic!("not a listener: {}", other.describe()),
            };
            let options = listener_options(args.get(2));
            on().event_target().add_event_listener(arg(0).text(), listener.as_ref(), options.as_ref())?;
            Value::Null
        }
        "EventTarget.dispatchEvent" => Value::Bool(on().event_target().dispatch_event(arg(0).object().event())?),
        "Event.new" => Value::Object(Object::Event(Event::new(arg(0).text(), event_init(args.get(1)).as_ref())?)),
        "Event.type" => Value::String(on().event().type_()),
        "Event.bubbles" => Value::Bool(on().event().bubbles()),
        "Event.currentTarget" => optional(on().event().current_target(), Object::EventTarget),
        "EventListener.new" => {
            let actions = step["args"][0].as_array().expect("a list of listener actions");
            Value::Object(Object::EventListener(make_listener(ctx, actions)))
        }
        "Node.downcast" => optional(Node::downcast(arg(0).object().event_target()), Object::Node),
        "Element.downcast" => optional(Element::downcast(arg(0).object().event_target()), Object::Element),
        "Document.downcast" => optional(Document::downcast(arg(0).object().event_target()), Object::Document),
        "sameObject" => Value::Bool(matches!(arg(0), Value::Object(o) if o.address() == on().address())),
        "isA" => Value::Bool(on().interfaces().contains(&arg(0).text())),
        "liveObjects" => Value::Number(testing::live_objects() as f64),
        "liveStrings" => Value::Number(testing::live_strings() as f64),
        "liveCallbacks" => Value::Number(live_callbacks(ctx) as f64),
        "pendingReleases" => Value::Number(testing::pending_releases() as f64),
        "wrongThreadCalls" => Value::Number(testing::wrong_thread_calls() as f64),
        "drainReleaseQueue" => Value::Number(margen::drain_release_queue() as f64),
        // Rust frees an object when its last handle is dropped: there is nothing to collect.
        "collect" => Value::Null,
        "abiVersion" => Value::Number(if margen::runtime::abi_matches() { 1.0 } else { 0.0 }),
        "log" => Value::List(ctx.log.lock().unwrap().clone()),
        // A Rust listener cannot fail (see the case's notApplicable), so nothing is ever reported.
        "reportedErrors" => Value::List(Vec::new()),
        // "release" and "dropOnOtherThread" take a variable's name and are handled by run_step.
        other => panic!("unknown operation {other}"),
    })
}

fn equals(actual: &Value, expected: &Value) -> bool {
    match (actual, expected) {
        (Value::Null, Value::Null) => true,
        (Value::Bool(a), Value::Bool(b)) => a == b,
        (Value::Number(a), Value::Number(b)) => a == b,
        (Value::String(a), Value::String(b)) => a == b,
        (Value::List(a), Value::List(b)) => a.len() == b.len() && a.iter().zip(b).all(|(x, y)| equals(x, y)),
        (Value::Object(a), Value::Object(b)) => a.address() == b.address(),
        _ => false,
    }
}

fn matches(ctx: &Context, actual: &Value, expected: &Json) -> bool {
    if let Some(map) = expected.as_object() {
        if let Some(name) = map.get("same").and_then(Json::as_str) {
            return equals(actual, &ctx.var(name));
        }
        if map.contains_key("startsWith") || map.contains_key("endsWith") {
            let Value::String(text) = actual else { return false };
            return text.starts_with(map.get("startsWith").and_then(Json::as_str).unwrap_or(""))
                && text.ends_with(map.get("endsWith").and_then(Json::as_str).unwrap_or(""));
        }
    }
    equals(actual, &resolve(ctx, expected))
}

fn run_step(ctx: &Arc<Context>, step: &Json) -> Result<(), String> {
    let op = step["op"].as_str().unwrap();
    if op == "release" {
        ctx.vars.lock().unwrap().remove(step["var"].as_str().unwrap());
        return Ok(());
    }
    if op == "dropOnOtherThread" {
        return Err("Rust handles cannot be moved to another thread (see the case's notApplicable)".into());
    }
    // Arguments and receiver are resolved first, so that no variable is borrowed while the engine runs a listener.
    let receiver = step.get("on").and_then(Json::as_str).map(|name| ctx.var(name));
    let args: Vec<Value> = if op == "EventListener.new" {
        Vec::new()
    } else {
        step.get("args").and_then(Json::as_array).map(|a| a.iter().map(|v| resolve(ctx, v)).collect()).unwrap_or_default()
    };
    let result = operation(ctx, step, op, receiver.as_ref(), &args);
    drop((receiver, args));
    if let Some(throws) = step.get("throws").and_then(Json::as_object) {
        let error = match result {
            Ok(value) => return Err(format!("{op} did not fail (it gave {})", value.describe())),
            Err(error) => error,
        };
        for (key, want) in throws {
            let got = match key.as_str() {
                // The library's TypeError is a DomException in Rust too: Rust has no TypeError of its own.
                "kind" => Json::from("DomException"),
                "code" => Json::from(error.code),
                "name" => Json::from(error.name.clone()),
                "message" => Json::from(error.message.clone()),
                other => return Err(format!("unknown error field {other}")),
            };
            if &got != want {
                return Err(format!("{op}: the error's {key} is {got}, expected {want}"));
            }
        }
        return Ok(());
    }
    let value = result.map_err(|e| format!("{op} failed: {e}"))?;
    if let Some(expected) = step.get("is") {
        if !matches(ctx, &value, expected) {
            return Err(format!("{op}: got {}, expected {expected}", value.describe()));
        }
    }
    if let Some(name) = step.get("as").and_then(Json::as_str) {
        ctx.vars.lock().unwrap().insert(name.into(), value);
    }
    Ok(())
}

/// Runs one case: every step, then the checks that nothing leaked.
fn run_case(case: &Json) -> Result<(), String> {
    if testing::live_objects() != 0 {
        return Err("objects left over from an earlier case".into());
    }
    let ctx = Arc::new(Context::default());
    for (index, step) in case["steps"].as_array().unwrap().iter().enumerate() {
        run_step(&ctx, step).map_err(|e| format!("step {} ({step}): {e}", index + 1))?;
    }
    ctx.vars.lock().unwrap().clear();
    drop(ctx);
    let (objects, strings, wrong) = (testing::live_objects(), testing::live_strings(), testing::wrong_thread_calls());
    if objects != 0 {
        return Err(format!("{objects} engine objects leaked"));
    }
    if strings != 0 {
        return Err(format!("{strings} strings leaked"));
    }
    if wrong != 0 {
        return Err(format!("{wrong} calls were made off the document thread"));
    }
    Ok(())
}

#[test]
fn every_case_of_the_shared_suite() {
    testing::enable();
    let manifest = PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    let cases: Json = serde_json::from_str(&std::fs::read_to_string(manifest.join("../../bindings/conformance/cases.json")).unwrap()).unwrap();
    // Starts the engine's thread, which every call below is handed to.
    assert!(margen::init(), "the engine is free for this test");

    let mut report = Vec::new();
    let mut failures = Vec::new();
    for case in cases["cases"].as_array().unwrap() {
        let id = case["id"].as_str().unwrap();
        if let Some(reason) = case.get("notApplicable").and_then(|n| n.get(LANGUAGE)).and_then(Json::as_str) {
            report.push(format!("na {id} {reason}"));
            continue;
        }
        match run_case(case) {
            Ok(()) => report.push(format!("ok {id}")),
            Err(error) => {
                report.push(format!("not ok {id} {}", error.lines().next().unwrap_or("")));
                failures.push(format!("{id}: {error}"));
            }
        }
    }
    let path = std::env::var_os("MARGEN_CONFORMANCE_REPORT")
        .map(PathBuf::from)
        .unwrap_or_else(|| PathBuf::from(env!("CARGO_TARGET_TMPDIR")).join("conformance-rust.txt"));
    if let Some(parent) = path.parent() {
        std::fs::create_dir_all(parent).unwrap();
    }
    std::fs::write(&path, report.iter().map(|l| format!("{l}\n")).collect::<String>()).unwrap();
    assert!(failures.is_empty(), "{} of the suite's cases failed:\n{}", failures.len(), failures.join("\n"));
}
