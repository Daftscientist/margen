//! The compiled half of the Python bindings: which members of `web.py` the extension module `margen._native` replaces with C,
//! and that C. `bindings/python/native/native.c` is the hand-written part and explains how the two halves share the work.
//!
//! * `classes.h`: every class, each after its parent;
//! * `members.h`: a function for each member whose arguments and result are plain values, and the tables that name them.
//!
//! A member with anything else (a dictionary that is given, a union, a callback, a list of objects, overloads) stays in
//! `web.py`: [`Shape`] says what is plain. So a new kind of value needs nothing here, it is only slower until it is added.

use crate::abi;
use crate::emit_c;
use crate::emit_python::{doc, ident, keyword_dictionary, literal, method_name, parameters};
use crate::plan::Function;
use crate::scope::Scope;
use crate::types::{IntKind, Ty};
use std::fmt::Write;

pub const CLASSES: &str = "python-native/classes.h";
pub const MEMBERS: &str = "python-native/members.h";

/// Operations that may work for milliseconds: they parse, serialize or copy a part of the document, or make the engine compute
/// styles. Python's interpreter lock is let go for them on the engine's own thread too, so that other Python threads run
/// meanwhile. For the rest that would cost as much as the call, and Python itself switches threads only every 5 ms.
const LONG_OPERATIONS: &[&str] = &[
    "cloneNode", "getHTML", "getPropertyValue", "importNode", "insertAdjacentHTML", "insertRule", "normalize", "replaceSync", "setHTMLUnsafe", "write", "writeln",
];

/// Operations that return an object and never run a callback of the program (a listener, a node filter): called from another
/// thread they are made in one hand-over with the questions that tell the object's class. Reading an attribute never runs one.
const SILENT: &[&str] = &[
    "cloneNode", "closest", "createAttribute", "createComment", "createDocumentFragment", "createElement", "createElementNS", "createTextNode",
    "getAttributeNode", "getElementById", "getElementsByClassName", "getElementsByName", "getElementsByTagName", "getElementsByTagNameNS", "getNamedItem",
    "getRootNode", "item", "namedItem", "querySelector", "querySelectorAll",
];

/// Attributes that parse, serialize or walk a part of the document.
const LONG_ATTRIBUTES: &[&str] = &["cssText", "innerHTML", "innerText", "outerHTML", "outerText", "text", "textContent"];

/// The group whose members make the engine lay the page out first.
const LAYOUT_GROUP: &str = "cssom_view";

fn speed(quick: bool) -> &'static str {
    if quick { "QUICK" } else { "LONG" }
}

fn lays_out(f: &Function) -> bool {
    crate::groups::info(f.group).name == LAYOUT_GROUP
}

fn attribute_speed(f: &Function) -> &'static str {
    speed(!LONG_ATTRIBUTES.contains(&f.idl_name.as_str()) && !lays_out(f))
}

/// How a result is received and converted: its C type and the function of native.c.
fn plain_result(t: &Ty) -> Option<(String, &'static str)> {
    let convert = match t {
        Ty::Nullable(x) if matches!(**x, Ty::Str { .. }) => "from_nullable_text",
        Ty::Str { .. } => "from_text",
        Ty::Bool => "from_flag",
        Ty::Int(IntKind::U64) => return None,
        Ty::Int(_) => "from_integer",
        Ty::Float { .. } => "from_number",
        _ => return None,
    };
    Some((abi::c_out(t), convert))
}

fn object_result(t: &Ty) -> Option<&str> {
    match t.inner() {
        Ty::Interface(n) => Some(n),
        _ => None,
    }
}

/// How an argument is read: the C type of the variable, the condition that reads it from `value` (true when it is plain),
/// and the expression that is passed. None for a type that stays in Python.
fn argument(t: &Ty, omittable: bool, value: &str, var: &str) -> Option<(String, String, String)> {
    let optional = omittable || t.is_nullable();
    let simple = |c: &str, take: &str| Some((c.to_string(), format!("{take}({value}, &{var})"), var.to_string()));
    match t.inner() {
        Ty::Str { null_to_empty: true, .. } if !optional => simple("margen_str", "take_text_or_empty"),
        Ty::Str { .. } => simple("margen_str", if optional { "take_optional_text" } else { "take_text" }),
        Ty::Bool => simple(if optional { "margen_optional_bool" } else { "bool" }, if optional { "take_optional_flag" } else { "take_flag" }),
        Ty::Int(k) if !optional => Some(("int64_t".into(), format!("take_integer({value}, &{var})"), format!("({}){var}", k.c()))),
        Ty::Float { double, .. } if !optional => {
            Some(("double".into(), format!("take_number({value}, &{var})"), if *double { var.into() } else { format!("(float){var}") }))
        }
        Ty::Interface(n) => {
            let take = if optional { "take_optional_object" } else { "take_object" };
            Some(("void *".into(), format!("{take}({value}, CLASS_{n}, &{var})"), var.to_string()))
        }
        _ => None,
    }
}

fn place(s: &str) -> String {
    s.replace('\\', "\\\\").replace('"', "\\\"")
}

/// The members written so far: their C functions, each at its place in the table `members`.
struct Members {
    code: String,
    functions: Vec<String>,
    attributes: String,
    methods: String,
}

impl Members {
    fn add(&mut self, f: &Function) -> usize {
        self.functions.push(f.c_name.clone());
        self.functions.len() - 1
    }
}

fn attribute(o: &mut Members, class: &str, name: &str, getter: &Function, setter: Option<&Function>) {
    if getter.explicit_document || getter.is_static {
        return;
    }
    let (function, quick) = (format!("{class}_{name}"), attribute_speed(getter));
    let place_of_getter = o.functions.len();
    if let Some((c, convert)) = plain_result(&getter.ret) {
        let shape = if getter.status { "GETTER_OR_ERROR" } else { "GETTER" };
        let _ = writeln!(o.code, "{shape}({place_of_getter}, get_{function}, {}, {quick}, {c}, {convert})", getter.c_name);
    } else if let Some(returned) = object_result(&getter.ret) {
        let read = if getter.status { "read_object_or_fail" } else { "read_object" };
        let _ = writeln!(o.code, "OBJECT_GETTER({place_of_getter}, get_{function}, {}, {quick}, CLASS_{returned}, {read})", getter.c_name);
    } else {
        return;
    }
    o.add(getter);
    let mut place_of_setter = place_of_getter;
    let plain = setter.filter(|f| f.status && !f.explicit_document && f.params.len() == 1).and_then(|f| Some((f, argument(&f.params[0].ty, false, "", "")?)));
    match plain.filter(|(f, _)| object_result(&f.params[0].ty).is_none()) {
        Some((f, (c, condition, passed))) => {
            place_of_setter = o.add(f);
            let take = condition.split('(').next().unwrap_or_default();
            let _ = writeln!(o.code, "SETTER({place_of_setter}, set_{function}, {}, {}, {c}, {take}, {passed})", f.c_name, attribute_speed(f));
        }
        None => {
            let _ = writeln!(o.code, "SETTER_IN_PYTHON({place_of_getter}, set_{function})");
        }
    }
    let _ = writeln!(
        o.attributes,
        "    {{ CLASS_{class}, \"{name}\", get_{function}, set_{function}, \"{}\", {place_of_getter}, {place_of_setter} }},",
        place(&doc(getter))
    );
}

fn method(o: &mut Members, s: &Scope, class: &str, name: &str, f: &Function) {
    if f.explicit_document || f.is_static {
        return;
    }
    let dictionary = keyword_dictionary(f).map(|p| p.idl_name.clone());
    let mut declared = String::new();
    let mut conditions = Vec::new();
    let mut passed: Vec<String> = Vec::new();
    let mut fields = Vec::new();
    let (mut least, mut most) = (0, Some(0));
    for (i, p) in f.params.iter().enumerate() {
        if Some(&p.idl_name) == dictionary.as_ref() {
            passed.push("NULL".into()); // its members are keyword arguments, which web.py takes
            fields.push(None);
            continue;
        }
        let var = format!("a{i}");
        if p.variadic {
            let Ty::Sequence(e) = &p.ty else { return };
            if !matches!(**e, Ty::Str { .. }) {
                return;
            }
            let _ = writeln!(declared, "    margen_str {var}_items[MOST_TEXTS];\n    margen_str_slice {var};");
            conditions.push(format!("take_texts(arguments + {i}, count - {i}, {var}_items, &{var})"));
            passed.push(var);
            fields.push(None);
            most = None;
            continue;
        }
        let value = if p.optional { format!("count > {i} ? arguments[{i}] : NULL") } else { format!("arguments[{i}]") };
        most = most.map(|n| n + 1);
        if !p.optional {
            least = i + 1;
        }
        let c = abi::c_in(&p.ty, p.omittable());
        if p.omittable() && c.ends_with('*') && !matches!(p.ty.inner(), Ty::Interface(_)) {
            // A dictionary, a union or a callback interface that is left out; one that is given is for web.py.
            conditions.push(format!("left_out({value})"));
            passed.push("NULL".into());
            fields.push(None);
            continue;
        }
        let Some((t, condition, expression)) = argument(&p.ty, p.omittable(), &value, &var) else { return };
        match (&p.default, p.optional && !p.omittable()) {
            (Some(v), true) => {
                let default = match literal(v).as_str() {
                    "True" => "true".to_string(),
                    "False" => "false".to_string(),
                    n if n.parse::<f64>().is_ok() => n.to_string(),
                    _ => return,
                };
                let _ = writeln!(declared, "    {t} {var} = {default};");
                conditions.push(format!("(count <= {i} || {})", condition.replace(&value, &format!("arguments[{i}]"))));
            }
            _ => {
                let _ = writeln!(declared, "    {t} {var};");
                conditions.push(condition);
            }
        }
        fields.push(Some((t, expression.clone())));
        passed.push(expression);
    }
    let quick = !LONG_OPERATIONS.contains(&f.idl_name.as_str()) && !lays_out(f);
    let function = format!("{class}_{name}");
    let at = o.functions.len();
    let count = match (least, most) {
        (least, Some(most)) if least == most => format!("count != {most}"),
        (0, Some(most)) => format!("count > {most}"),
        (least, Some(most)) => format!("count < {least} || count > {most}"),
        (0, None) => String::new(),
        (least, None) => format!("count < {least}"),
    };
    let mut plain = vec!["names".to_string()];
    plain.extend((!count.is_empty()).then_some(count));
    plain.push(format!("!ready(&members[{at}])"));
    plain.extend(conditions.iter().map(|c| format!("!{c}")));
    let start = format!(
        "\nstatic PyObject *call_{function}(PyObject *self, PyObject *const *arguments, Py_ssize_t count, PyObject *names)\n{{\n{declared}    if ({})\n        return call_in_python(&members[{at}], self, arguments, count, names);\n",
        plain.join(" || ")
    );
    let comma = |v: &[String]| v.iter().map(|x| format!(", {x}")).collect::<String>();
    if let Some(returned) = object_result(&f.ret) {
        // The call as a struct, which the engine's thread can run (see `Call` in native.c).
        let mut members = String::new();
        let mut values = Vec::new();
        let mut inside = Vec::new();
        for (i, field) in fields.iter().enumerate() {
            match field {
                Some((t, expression)) => {
                    let _ = write!(members, " {t}{}a{i};", if t.ends_with('*') { "" } else { " " });
                    values.push(format!("a{i}"));
                    inside.push(expression.replace(&format!("a{i}"), &format!("made->a{i}")));
                }
                None if passed[i] == "NULL" => inside.push("NULL".into()),
                None => return,
            }
        }
        let c = abi::c_out(&f.ret);
        let _ = writeln!(o.code, "\ntypedef struct {{ Call call; void *self;{members} }} {function}_call;\nstatic void run_{function}(Call *call)\n{{\n    {function}_call *made = ({function}_call *)call;");
        if f.status {
            let _ = writeln!(o.code, "    {c} result = NULL;\n    call->status = FUNCTION({at}, {})(made->self{}, &result);\n    call->result = result;\n}}", f.c_name, comma(&inside));
        } else {
            let _ = writeln!(o.code, "    call->result = FUNCTION({at}, {})(made->self{});\n}}", f.c_name, comma(&inside));
        }
        let silent = if SILENT.contains(&f.idl_name.as_str()) { "SILENT" } else { "WITH_CALLBACKS" };
        let _ = writeln!(
            o.code,
            "{}    {function}_call call = {{ {{ .run = run_{function} }}, address(self){} }};\n    return call_for_object(&call.call, {silent}, {}, &classes[CLASS_{returned}]);\n}}",
            start.trim_start_matches('\n'),
            comma(&values),
            speed(quick)
        );
    } else {
        let (result, finish) = match (&f.ret, plain_result(&f.ret)) {
            (Ty::Undefined, _) => (None, "Py_NewRef(Py_None)".to_string()),
            (_, Some((c, convert))) => (Some(c), format!("{convert}(result)")),
            _ => return,
        };
        let c_call = format!("FUNCTION({at}, {})(address(self){}", f.c_name, comma(&passed));
        o.code.push_str(&start);
        let speed = speed(quick);
        let _ = match (&result, f.status) {
            (Some(c), true) => writeln!(
                o.code,
                "    {c} result = {{ 0 }};\n    PyThreadState *state = leave_python({speed});\n    margen_status status = {c_call}, &result);\n    enter_python(state);\n    return settle(status) ? {finish} : NULL;\n}}"
            ),
            (Some(c), false) => writeln!(o.code, "    PyThreadState *state = leave_python({speed});\n    {c} result = {c_call});\n    enter_python(state);\n    return {finish};\n}}"),
            (None, true) => writeln!(
                o.code,
                "    PyThreadState *state = leave_python({speed});\n    margen_status status = {c_call});\n    enter_python(state);\n    return settle(status) ? {finish} : NULL;\n}}"
            ),
            (None, false) => writeln!(o.code, "    PyThreadState *state = leave_python({speed});\n    {c_call});\n    enter_python(state);\n    return {finish};\n}}"),
        };
    }
    o.add(f);
    let mut signature = vec!["$self".to_string()];
    signature.extend(parameters(s, f, false, usize::MAX));
    let _ = writeln!(
        o.methods,
        "    {{ CLASS_{class}, {at}, {{ \"{name}\", (PyCFunction)(void (*)(void))call_{function}, METH_FASTCALL | METH_KEYWORDS, \"{name}({})\\n--\\n\\n{}\" }} }},",
        signature.join(", "),
        place(&doc(f))
    );
}

fn classes(s: &Scope) -> String {
    let order: Vec<String> = s.class_order().into_iter().filter(|n| !s.callback_interfaces.contains(n)).collect();
    let mut o = String::new();
    let _ = writeln!(o, "// The classes of margen.web that wrap an object of the engine, for native.c.\n//\n// {}\n\nenum {{", emit_c::BANNER);
    for n in &order {
        let _ = writeln!(o, "    CLASS_{n},");
    }
    o.push_str("};\n\nstatic Class classes[] = {\n");
    for n in &order {
        let parent = s.parent(n).map_or("-1".to_string(), |p| format!("CLASS_{p}"));
        // As `Handle.__init_subclass__` counts them: a class without a cast of its own is never looked for.
        let leaf = !order.iter().any(|c| s.parent(c).as_ref() == Some(n) && crate::adapters::has_downcast(c));
        let _ = writeln!(o, "    {{ \"{}\", {parent}, {leaf}, NULL, NULL }},", abi::handle(n));
    }
    o.push_str("    { NULL, -1, false, NULL, NULL },\n};\n");
    o
}

fn members(s: &Scope) -> String {
    let mut o = Members { code: String::new(), functions: Vec::new(), attributes: String::new(), methods: String::new() };
    for class in s.class_order().iter().filter(|n| !s.callback_interfaces.contains(n)) {
        let _ = writeln!(o.code, "\n// {class}");
        for (web, g) in s.members(class) {
            if let Some(getter) = g.getter {
                attribute(&mut o, class, &ident(&web), getter, g.setter);
            }
            if let [f] = g.operations[..] {
                if f.kind == crate::plan::FnKind::Operation {
                    method(&mut o, s, class, &method_name(&web), f);
                }
            }
        }
    }
    let mut text = String::new();
    let _ = writeln!(
        text,
        "// The members of margen.web that margen._native has in C, for native.c, which explains them. The number of each is its\n// place in `members`.\n//\n// {}\n\nstatic Member members[] = {{",
        emit_c::BANNER
    );
    for f in &o.functions {
        let _ = writeln!(text, "    {{ \"{f}\", NULL, NULL }},");
    }
    let _ = write!(
        text,
        "}};\n{}\nstatic Attribute attributes[] = {{\n{}    {{ 0, NULL, NULL, NULL, NULL, 0, 0 }},\n}};\n\nstatic Method methods[] = {{\n{}    {{ 0, 0, {{ NULL, NULL, 0, NULL }} }},\n}};\n",
        o.code, o.attributes, o.methods
    );
    text
}

pub fn all(s: &Scope) -> Vec<(String, String)> {
    vec![(CLASSES.to_string(), classes(s)), (MEMBERS.to_string(), members(s))]
}
