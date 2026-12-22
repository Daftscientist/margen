/*
 * Runs the shared conformance suite (bindings/conformance/cases.json) through the C++ layer (margen/margen.hpp), against
 * the library it is linked with: libmargen, or the C test double.
 *
 *     conformance CASES.json
 *
 * The suite lists what every language binding must do; this is C++'s runner: a small interpreter with one function per
 * operation (the vocabulary is in bindings/conformance/README.md). Handles are the layer's RAII classes, so nothing is
 * released by hand: the leak checks after each case check that the classes release what they hold. The report, one line
 * per case, goes to the file named by MARGEN_CONFORMANCE_REPORT (default conformance-cpp.txt), for check.py.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include <margen/margen.hpp>

#include "../../c/test/json.h"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <variant>
#include <vector>

using namespace margen;

namespace {

/* An engine object, with the class of the interface that returned it. */
using Object = std::variant<EventTarget, Node, Element, Document, Event, EventListener, DOMTokenList>;

const std::vector<std::vector<std::string>> INTERFACES = {
    { "EventTarget" },
    { "Node", "EventTarget" },
    { "Element", "Node", "EventTarget" },
    { "Document", "Node", "EventTarget" },
    { "Event" },
    { "EventListener" },
    { "DOMTokenList" },
};

const void* address(const Object& o)
{
    return std::visit([](const auto& handle) -> const void* { return handle.as_raw(); }, o);
}

struct Value {
    enum Kind { Null, Bool, Number, String, List, Dict, Handle } kind = Null;
    bool boolean = false;
    double number = 0;
    std::string string;
    std::vector<Value> items;
    const json* dict = nullptr;
    std::shared_ptr<Object> object;

    static Value of(bool b) { Value v; v.kind = Bool; v.boolean = b; return v; }
    static Value of(double n) { Value v; v.kind = Number; v.number = n; return v; }
    static Value of(std::string s) { Value v; v.kind = String; v.string = std::move(s); return v; }
    static Value of(std::optional<std::string> s) { return s ? of(std::move(*s)) : Value(); }
    template<typename T> static Value of(T handle) requires requires { handle.as_raw(); }
    {
        Value v;
        v.kind = Handle;
        v.object = std::make_shared<Object>(std::move(handle));
        return v;
    }
    template<typename T> static Value of(std::optional<T> handle) { return handle ? of(std::move(*handle)) : Value(); }

    const Object& handle() const
    {
        if (kind != Handle)
            throw std::logic_error("not an object");
        return *object;
    }
    template<typename T> const T& as() const
    {
        const T* p = nullptr;
        std::visit([&](const auto& h) {
            if constexpr (std::is_base_of_v<T, std::decay_t<decltype(h)>>)
                p = &h;
        }, handle());
        if (!p)
            throw std::logic_error("not of the type the operation needs");
        return *p;
    }

    std::string describe() const
    {
        switch (kind) {
        case Null: return "null";
        case Bool: return boolean ? "true" : "false";
        case Number: return std::to_string(number);
        case String: return "\"" + string.substr(0, 40) + (string.size() > 40 ? "...\"" : "\"") + " (" + std::to_string(string.size()) + " bytes)";
        case List: return "a list of " + std::to_string(items.size());
        case Dict: return "a dictionary";
        case Handle: return "a " + INTERFACES[handle().index()][0];
        }
        return "?";
    }
};

bool operator==(const Value& a, const Value& b)
{
    if (a.kind != b.kind)
        return false;
    switch (a.kind) {
    case Value::Null: return true;
    case Value::Bool: return a.boolean == b.boolean;
    case Value::Number: return a.number == b.number;
    case Value::String: return a.string == b.string;
    case Value::List: return a.items == b.items;
    case Value::Dict: return false;
    case Value::Handle: return address(*a.object) == address(*b.object);
    }
    return false;
}

std::string text(const json* j) { return std::string(j->string, j->length); }

/* The state of one case: its variables, what its listeners logged, what they threw. Shared with the listeners. */
struct Context {
    std::map<std::string, Value> vars;
    std::vector<Value> log;
    std::vector<Value> reported;
    int callbacks = 0;

    Value var(const std::string& name)
    {
        auto it = vars.find(name);
        if (it == vars.end())
            throw std::logic_error("no variable " + name);
        return it->second;
    }
};

Context* current; /* the case being run, for the callback error handler */

Value resolve(Context& ctx, const json* j)
{
    switch (j->kind) {
    case JSON_NULL: return {};
    case JSON_BOOL: return Value::of(j->boolean);
    case JSON_NUMBER: return Value::of(j->number);
    case JSON_STRING: return j->string[0] == '$' ? ctx.var(j->string) : Value::of(text(j));
    case JSON_ARRAY: {
        Value v;
        v.kind = Value::List;
        for (size_t i = 0; i < j->length; i++)
            v.items.push_back(resolve(ctx, &j->items[i]));
        return v;
    }
    case JSON_OBJECT:
        if (json_get(j, "dict")) {
            Value v;
            v.kind = Value::Dict;
            v.dict = j;
            return v;
        }
        if (const json* repeat = json_get(j, "repeat")) {
            std::string out;
            for (int i = 0; i < int(json_get(j, "times")->number); i++)
                out += text(repeat);
            return Value::of(out);
        }
        if (const json* utf16 = json_get(j, "utf16")) {
            /* Code units as UTF-8, an unpaired surrogate as its three bytes (which are not UTF-8: the library replaces them). */
            std::string out;
            for (size_t i = 0; i < utf16->length; i++) {
                unsigned c = unsigned(utf16->items[i].number);
                if (c < 0x80) {
                    out += char(c);
                } else if (c < 0x800) {
                    out += char(0xC0 | (c >> 6));
                    out += char(0x80 | (c & 0x3F));
                } else {
                    out += char(0xE0 | (c >> 12));
                    out += char(0x80 | ((c >> 6) & 0x3F));
                    out += char(0x80 | (c & 0x3F));
                }
            }
            return Value::of(out);
        }
        break;
    }
    throw std::logic_error("cannot build a C++ value from this JSON");
}

bool flag(const json* dict, const char* name, bool fallback = false)
{
    const json* v = json_get(dict, name);
    return v && v->kind == JSON_BOOL ? v->boolean : fallback;
}

std::optional<bool> optional_flag(const json* dict, const char* name)
{
    const json* v = json_get(dict, name);
    if (!v || v->kind != JSON_BOOL)
        return std::nullopt;
    return v->boolean;
}

/* An EventListener that does what the actions say. */
EventListener make_listener(Context& ctx, const json* actions)
{
    struct Alive {
        Context& ctx;
        explicit Alive(Context& c) : ctx(c) { ctx.callbacks++; }
        ~Alive() { ctx.callbacks--; }
    };
    auto alive = std::make_shared<Alive>(ctx);
    return EventListener::create([alive, actions](const Event& event) {
        Context& ctx = alive->ctx;
        for (size_t i = 0; i < actions->length; i++) {
            const json* action = &actions->items[i];
            if (const char* log = json_get_string(action, "log")) {
                std::string kind = log;
                if (kind == "type")
                    ctx.log.push_back(Value::of(event.type()));
                else if (kind == "currentTargetIs") {
                    std::optional<EventTarget> target = event.current_target();
                    Value expected = ctx.var(json_get_string(action, "var"));
                    ctx.log.push_back(Value::of(target && expected.kind == Value::Handle && address(expected.handle()) == target->as_raw()));
                } else if (kind == "eventClass")
                    ctx.log.push_back(Value::of(std::string("Event"))); /* the listener is given a margen::Event */
                else if (kind == "text")
                    ctx.log.push_back(Value::of(std::string(json_get_string(action, "text"))));
            } else if (const char* keep = json_get_string(action, "keep")) {
                ctx.vars[keep] = Value::of(event);
            } else if (const char* thrown = json_get_string(action, "throw")) {
                throw std::runtime_error(thrown);
            } else if (const char* tag = json_get_string(action, "appendChild")) {
                Value document = ctx.var(json_get_string(action, "document"));
                std::optional<Node> target = Node::downcast(*event.current_target());
                target->append_child(document.as<Document>().create_element(tag));
            }
        }
    });
}

/* Carries out one operation; a failure the library reports is thrown as DomException. */
Value run_operation(Context& ctx, const std::string& op, const json* step, const Value& on, const std::vector<Value>& args)
{
    auto arg = [&](size_t i) -> const Value& {
        if (i >= args.size())
            throw std::logic_error(op + " needs more arguments");
        return args[i];
    };
    /* A new, empty HTML document: the one a window without content holds (the window itself is dropped at once). */
    if (op == "Document.new")
        return Value::of(Window().document());
    if (op == "Document.createElement")
        return Value::of(on.as<Document>().create_element(arg(0).string));
    if (op == "Node.nodeName")
        return Value::of(on.as<Node>().node_name());
    if (op == "Node.firstChild")
        return Value::of(on.as<Node>().first_child());
    if (op == "Node.hasChildNodes")
        return Value::of(on.as<Node>().has_child_nodes());
    if (op == "Node.appendChild")
        return Value::of(on.as<Node>().append_child(arg(0).as<Node>()));
    if (op == "Element.tagName")
        return Value::of(on.as<Element>().tag_name());
    if (op == "Element.id")
        return Value::of(on.as<Element>().id());
    if (op == "Element.setId")
        return on.as<Element>().set_id(arg(0).string), Value();
    if (op == "Element.getAttribute")
        return Value::of(on.as<Element>().get_attribute(arg(0).string));
    if (op == "Element.setAttribute")
        return on.as<Element>().set_attribute(arg(0).string, arg(1).string), Value();
    if (op == "Element.classList")
        return Value::of(on.as<Element>().class_list());
    if (op == "DOMTokenList.add") {
        std::vector<std::string_view> tokens;
        for (const Value& v : args)
            tokens.push_back(v.string);
        return on.as<DOMTokenList>().add(tokens), Value();
    }
    if (op == "DOMTokenList.value")
        return Value::of(on.as<DOMTokenList>().value());
    if (op == "DOMTokenList.length")
        return Value::of(double(on.as<DOMTokenList>().length()));
    if (op == "EventTarget.addEventListener") {
        const EventListener* listener = arg(1).kind == Value::Handle ? &arg(1).as<EventListener>() : nullptr;
        std::optional<AddEventListenerOptionsOrBool> options;
        if (args.size() > 2 && args[2].kind == Value::Bool)
            options = args[2].boolean;
        else if (args.size() > 2 && args[2].kind == Value::Dict)
            options = AddEventListenerOptions { .capture = flag(args[2].dict, "capture"), .passive = optional_flag(args[2].dict, "passive"), .once = flag(args[2].dict, "once") };
        return on.as<EventTarget>().add_event_listener(arg(0).string, listener, options), Value();
    }
    if (op == "EventTarget.dispatchEvent")
        return Value::of(on.as<EventTarget>().dispatch_event(arg(0).as<Event>()));
    if (op == "Event.new") {
        if (args.size() > 1 && args[1].kind == Value::Dict) {
            const json* d = args[1].dict;
            return Value::of(Event::create(arg(0).string, EventInit { .bubbles = flag(d, "bubbles"), .cancelable = flag(d, "cancelable"), .composed = flag(d, "composed") }));
        }
        return Value::of(Event::create(arg(0).string));
    }
    if (op == "Event.type")
        return Value::of(on.as<Event>().type());
    if (op == "Event.bubbles")
        return Value::of(on.as<Event>().bubbles());
    if (op == "Event.currentTarget")
        return Value::of(on.as<Event>().current_target());
    if (op == "EventListener.new")
        return Value::of(make_listener(ctx, &json_get(step, "args")->items[0]));
    if (op == "Node.downcast")
        return Value::of(Node::downcast(arg(0).as<EventTarget>()));
    if (op == "Element.downcast")
        return Value::of(Element::downcast(arg(0).as<EventTarget>()));
    if (op == "Document.downcast")
        return Value::of(Document::downcast(arg(0).as<EventTarget>()));
    if (op == "sameObject")
        return Value::of(arg(0).kind == Value::Handle && address(arg(0).handle()) == address(on.handle()));
    if (op == "isA") {
        const auto& names = INTERFACES[on.handle().index()];
        return Value::of(std::find(names.begin(), names.end(), arg(0).string) != names.end());
    }
    if (op == "liveObjects")
        return Value::of(double(margen_testing_live_objects()));
    if (op == "liveStrings")
        return Value::of(double(margen_testing_live_strings()));
    if (op == "liveCallbacks")
        return Value::of(double(ctx.callbacks));
    if (op == "pendingReleases")
        return Value::of(double(margen_testing_pending_releases()));
    if (op == "wrongThreadCalls")
        return Value::of(double(margen_testing_wrong_thread_calls()));
    if (op == "drainReleaseQueue")
        return Value::of(double(drain_release_queue()));
    if (op == "collect")
        return {}; /* C++ releases when the last handle goes: there is nothing to collect */
    if (op == "abiVersion")
        return Value::of(abi_matches() ? 1.0 : 0.0);
    if (op == "log" || op == "reportedErrors") {
        Value v;
        v.kind = Value::List;
        v.items = op == "log" ? ctx.log : ctx.reported;
        return v;
    }
    throw std::logic_error("unknown operation " + op);
}

bool matches(Context& ctx, const Value& actual, const json* expected)
{
    const json* starts = json_get(expected, "startsWith");
    const json* ends = json_get(expected, "endsWith");
    if (starts || ends) {
        if (actual.kind != Value::String)
            return false;
        const std::string& s = actual.string;
        return (!starts || s.starts_with(text(starts))) && (!ends || s.ends_with(text(ends)));
    }
    return actual == resolve(ctx, expected);
}

void run_step(Context& ctx, const json* step)
{
    std::string op = json_get_string(step, "op");
    if (op == "release") {
        ctx.vars.erase(json_get_string(step, "var"));
        return;
    }
    if (op == "dropOnOtherThread") {
        /* The variable's last reference goes to another thread, which queues the release (release_later). */
        auto it = ctx.vars.find(json_get_string(step, "var"));
        auto* raw = static_cast<margen_event_target*>(const_cast<void*>(address(*it->second.object)));
        margen_event_target_retain(raw); /* the reference the other thread drops; the variable's goes with it */
        ctx.vars.erase(it);
        std::thread([raw] { margen_release_later(raw, reinterpret_cast<margen_release_fn>(&margen_event_target_release)); }).join();
        return;
    }
    Value on;
    if (const char* name = json_get_string(step, "on"))
        on = ctx.var(name);
    std::vector<Value> args;
    const json* arg_list = json_get(step, "args");
    if (arg_list && op != "EventListener.new") {
        for (size_t i = 0; i < arg_list->length; i++)
            args.push_back(resolve(ctx, &arg_list->items[i]));
    }
    const json* throws = json_get(step, "throws");
    Value result;
    try {
        result = run_operation(ctx, op, step, on, args);
    } catch (const DomException& error) {
        if (!throws)
            throw std::runtime_error(op + " failed: " + error.what());
        for (size_t i = 0; i < throws->length; i++) {
            std::string key = throws->keys[i];
            const json* want = &throws->items[i];
            std::string got;
            if (key == "kind")
                got = error.code() == MARGEN_TYPE_ERROR ? "TypeError" : "DomException";
            else if (key == "code")
                got = std::to_string(error.code());
            else if (key == "name")
                got = error.name();
            else if (key == "message")
                got = error.message();
            std::string expected = want->kind == JSON_NUMBER ? std::to_string(int(want->number)) : text(want);
            if (got != expected)
                throw std::runtime_error(op + ": the error's " + key + " is " + got + ", expected " + expected);
        }
        return;
    }
    if (throws)
        throw std::runtime_error(op + " did not fail (it gave " + result.describe() + ")");
    if (const json* expected = json_get(step, "is"); expected && !matches(ctx, result, expected))
        throw std::runtime_error(op + ": got " + result.describe());
    if (const char* as = json_get_string(step, "as"))
        ctx.vars[as] = result;
}

void report_callback_error(std::exception_ptr error)
{
    try {
        std::rethrow_exception(error);
    } catch (const std::exception& e) {
        current->reported.push_back(Value::of(std::string(e.what())));
    }
}

/* Runs one case: every step, then the checks that nothing leaked. Throws what failed. */
void run_case(const json* c)
{
    if (margen_testing_live_objects() != 0)
        throw std::runtime_error("objects left over from an earlier case");
    {
        Context ctx;
        current = &ctx;
        const json* steps = json_get(c, "steps");
        for (size_t i = 0; i < steps->length; i++) {
            try {
                run_step(ctx, &steps->items[i]);
            } catch (const std::exception& e) {
                throw std::runtime_error("step " + std::to_string(i + 1) + " (" + json_get_string(&steps->items[i], "op") + "): " + e.what());
            }
        }
        // Dropped here, while the context the listeners count in is still alive.
        ctx.vars.clear();
        ctx.log.clear();
        current = nullptr;
    }
    if (int n = margen_testing_live_objects())
        throw std::runtime_error(std::to_string(n) + " engine objects leaked");
    if (int n = margen_testing_live_strings())
        throw std::runtime_error(std::to_string(n) + " strings leaked");
    if (int n = margen_testing_wrong_thread_calls())
        throw std::runtime_error(std::to_string(n) + " calls were made off the document thread");
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s CASES.json\n", argv[0]);
        return 2;
    }
    if (!margen::init()) {
        std::fprintf(stderr, "the engine belongs to another thread\n");
        return 2;
    }
    margen_testing_enable();
    set_callback_error_handler(report_callback_error);
    json spec = json_read_file(argv[1]);
    const char* path = std::getenv("MARGEN_CONFORMANCE_REPORT");
    FILE* report = std::fopen(path ? path : "conformance-cpp.txt", "w");
    const json* cases = json_get(&spec, "cases");
    int failures = 0;
    for (size_t i = 0; i < cases->length; i++) {
        const json* c = &cases->items[i];
        std::string id = json_get_string(c, "id");
        if (const char* reason = json_get_string(json_get(c, "notApplicable"), "cpp")) {
            std::fprintf(report, "na %s %s\n", id.c_str(), reason);
            continue;
        }
        try {
            run_case(c);
            std::fprintf(report, "ok %s\n", id.c_str());
        } catch (const std::exception& e) {
            std::fprintf(report, "not ok %s %s\n", id.c_str(), e.what());
            std::fprintf(stderr, "%s: %s\n", id.c_str(), e.what());
            failures++;
        }
    }
    std::fclose(report);
    std::printf("cpp: %zu cases, %d failed\n", cases->length, failures);
    json_free(&spec);
    return failures ? 1 : 0;
}
