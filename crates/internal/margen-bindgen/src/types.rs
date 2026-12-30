//! Resolved IDL types and the reasons a type cannot be bound.

use crate::groups::{Group, RUNTIME};
use crate::idl::{ExtAttrs, Type, Value};
use crate::model::{Model, NameKind};
use crate::naming;
use std::fmt;

#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub enum IntKind {
    I8,
    U8,
    I16,
    U16,
    I32,
    U32,
    I64,
    U64,
}

impl IntKind {
    pub fn c(self) -> &'static str {
        match self {
            IntKind::I8 => "int8_t",
            IntKind::U8 => "uint8_t",
            IntKind::I16 => "int16_t",
            IntKind::U16 => "uint16_t",
            IntKind::I32 => "int32_t",
            IntKind::U32 => "uint32_t",
            IntKind::I64 => "int64_t",
            IntKind::U64 => "uint64_t",
        }
    }
    pub fn rust(self) -> &'static str {
        match self {
            IntKind::I8 => "i8",
            IntKind::U8 => "u8",
            IntKind::I16 => "i16",
            IntKind::U16 => "u16",
            IntKind::I32 => "i32",
            IntKind::U32 => "u32",
            IntKind::I64 => "i64",
            IntKind::U64 => "u64",
        }
    }
}

/// A resolved type. Typedefs are gone; unions are flattened and named.
#[derive(Clone, Debug, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub enum Ty {
    Undefined,
    Bool,
    Int(IntKind),
    /// `float` (32 bits) or `double`; `unrestricted` allows NaN and infinities.
    Float {
        double: bool,
        unrestricted: bool,
    },
    /// `DOMString`, `USVString`, `ByteString` (and `CSSOMString`). `atom`: the C++ side takes an `AtomString`.
    /// `null_to_empty`: `[LegacyNullToEmptyString]`.
    Str {
        atom: bool,
        null_to_empty: bool,
    },
    Interface(String),
    /// `callback interface` (and `EventListener`, which WebKit declares as a plain interface).
    CallbackInterface(String),
    Dictionary(String),
    Enum(String),
    Callback(String),
    /// `sequence<T>`, `FrozenArray<T>` and variadic arguments.
    Sequence(Box<Ty>),
    Union(Union),
    Nullable(Box<Ty>),
}

#[derive(Clone, Debug, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub struct Union {
    /// Base of the C name: the typedef's name in snake case, or the member names joined with `_or_`.
    pub name: String,
    pub members: Vec<Ty>,
}

impl Ty {
    pub fn is_nullable(&self) -> bool {
        matches!(self, Ty::Nullable(_))
    }
    pub fn inner(&self) -> &Ty {
        match self {
            Ty::Nullable(t) => t,
            t => t,
        }
    }
    /// The name used for this type inside generated names (union names, slice and array types).
    pub fn slug(&self) -> String {
        match self {
            Ty::Undefined => "undefined".into(),
            Ty::Bool => "bool".into(),
            Ty::Int(k) => k.rust().into(),
            Ty::Float { double: true, .. } => "f64".into(),
            Ty::Float { double: false, .. } => "f32".into(),
            Ty::Str { .. } => "string".into(),
            Ty::Interface(n) | Ty::CallbackInterface(n) | Ty::Dictionary(n) | Ty::Enum(n) | Ty::Callback(n) => naming::snake(n),
            Ty::Sequence(t) => format!("{}_sequence", t.slug()),
            Ty::Union(u) => u.name.clone(),
            Ty::Nullable(t) => format!("nullable_{}", t.slug()),
        }
    }
    /// Is this a value type passed by value with no ownership (numbers, booleans, enumerations)?
    pub fn is_plain(&self) -> bool {
        matches!(self, Ty::Bool | Ty::Int(_) | Ty::Float { .. } | Ty::Enum(_))
    }
}

impl fmt::Display for Ty {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Ty::Undefined => write!(f, "undefined"),
            Ty::Bool => write!(f, "boolean"),
            Ty::Int(k) => write!(f, "{}", k.rust()),
            Ty::Float { double, unrestricted } => write!(f, "{}{}", if *unrestricted { "unrestricted " } else { "" }, if *double { "double" } else { "float" }),
            Ty::Str { .. } => write!(f, "DOMString"),
            Ty::Interface(n) | Ty::CallbackInterface(n) | Ty::Dictionary(n) | Ty::Enum(n) | Ty::Callback(n) => write!(f, "{n}"),
            Ty::Sequence(t) => write!(f, "sequence<{t}>"),
            Ty::Union(u) => {
                write!(f, "(")?;
                for (i, m) in u.members.iter().enumerate() {
                    if i > 0 {
                        write!(f, " or ")?;
                    }
                    write!(f, "{m}")?;
                }
                write!(f, ")")
            }
            Ty::Nullable(t) => write!(f, "{t}?"),
        }
    }
}

/// Why something is not generated. Every skipped member carries one; the coverage report groups them by kind.
#[derive(Clone, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub struct Skip {
    pub kind: SkipKind,
    pub detail: String,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub enum SkipKind {
    /// `EventHandler` attributes (`onclick`): JavaScript function properties; use `addEventListener`.
    EventHandler,
    /// `any`, `object`, buffers, `record`, `ObservableArray`: values that only exist in JavaScript.
    JsOnlyType,
    /// Promise-returning members: the engine's promise machinery went with JavaScript.
    Promise,
    /// `[Conditional]` feature that the engine build turns off.
    FeatureOff,
    /// Needs the JavaScript global object, window or call frame.
    JsContext,
    /// `[Custom]`, `[CustomGetter]`, `[CustomSetter]` with no hand-written C++ body.
    Custom,
    /// Uses a type from an API outside the bound set.
    OutsideSet,
    /// Uses a type the generator does not know.
    UnknownType,
    /// A runtime setting gate on an interface that has no document to read settings from.
    SettingGate,
    /// A construct the C ABI deliberately does not expose (iterators, `[PutForwards]` setters, legacy callers, ...).
    NotExposed,
    /// Declared in a file outside the bound set (a mixin or partial interface of another API).
    FileOutsideSet,
    /// An attribute named after a CSS property on a style declaration (`style.backgroundColor`, `descriptors.fontFamily`).
    CssPropertyShortcut,
    /// The IDL still declares it, but Margen's engine no longer implements it in C++.
    NotInEngine,
}

impl SkipKind {
    pub fn label(self) -> &'static str {
        match self {
            SkipKind::EventHandler => "event handler attribute (use addEventListener)",
            SkipKind::JsOnlyType => "JavaScript-only type",
            SkipKind::Promise => "returns a Promise (JavaScript promises were removed; see docs/BINDINGS.md section 14)",
            SkipKind::FeatureOff => "feature compiled out of the engine",
            SkipKind::JsContext => "needs the JavaScript global object or window",
            SkipKind::Custom => "custom JavaScript binding with no C ABI override yet",
            SkipKind::OutsideSet => "uses a type outside the bound API set",
            SkipKind::UnknownType => "uses a type no IDL file defines (removed from the engine)",
            SkipKind::SettingGate => "runtime setting gate without a document",
            SkipKind::NotExposed => "not exposed in the C ABI by design",
            SkipKind::FileOutsideSet => "declared in a file outside the bound API set",
            SkipKind::CssPropertyShortcut => "CSS property shortcut (use getPropertyValue / setProperty)",
            SkipKind::NotInEngine => "declared in the IDL but not implemented by Margen's engine",
        }
    }
}

impl Skip {
    pub fn new(kind: SkipKind, detail: impl Into<String>) -> Skip {
        Skip { kind, detail: detail.into() }
    }
}

const JS_ONLY: &[&str] = &[
    "any",
    "object",
    "ArrayBuffer",
    "ArrayBufferView",
    "DataView",
    "Int8Array",
    "Int16Array",
    "Int32Array",
    "Uint8Array",
    "Uint16Array",
    "Uint32Array",
    "Uint8ClampedArray",
    "Float16Array",
    "Float32Array",
    "Float64Array",
    "BigInt64Array",
    "BigUint64Array",
    "BufferSource",
    "AllowSharedBufferSource",
    "record",
    "ObservableArray",
    "JSON",
    "symbol",
    "bigint",
    "Function",
    "VoidFunction",
    "SerializedScriptValue",
];

const EVENT_HANDLERS: &[&str] = &[
    "EventHandler",
    "EventHandlerNonNull",
    "OnErrorEventHandler",
    "OnErrorEventHandlerNonNull",
    "OnBeforeUnloadEventHandler",
    "OnBeforeUnloadEventHandlerNonNull",
];

/// Resolves an IDL type. `ext` are the extended attributes of the argument or member carrying the type (WebKit puts
/// `[AtomString]` and `[LegacyNullToEmptyString]` either on the type or on the argument). `input` is true for values the
/// caller passes in: a union member that is outside the bound set is then dropped from the union (a caller cannot produce
/// such a value anyway), instead of making the whole union unbindable.
pub fn resolve(m: &Model, t: &Type, ext: &ExtAttrs, input: bool) -> Result<Ty, Skip> {
    resolve_inner(m, t, ext, input, 0, None)
}

fn resolve_inner(m: &Model, t: &Type, ext: &ExtAttrs, input: bool, depth: usize, typedef_name: Option<&str>) -> Result<Ty, Skip> {
    if depth > 16 {
        return Err(Skip::new(SkipKind::UnknownType, format!("{t}: typedef cycle")));
    }
    let base = if t.union {
        let mut members = Vec::new();
        let mut nullable_member = false;
        let mut dropped = Vec::new();
        for a in &t.args {
            match resolve_inner(m, a, &ExtAttrs::default(), input, depth + 1, None) {
                Ok(Ty::Union(u)) => members.extend(u.members),
                Ok(Ty::Nullable(inner)) => {
                    nullable_member = true;
                    match *inner {
                        Ty::Union(u) => members.extend(u.members),
                        x => members.push(x),
                    }
                }
                Ok(x) => members.push(x),
                // A member type the engine no longer defines at all (Trusted Types) can be neither passed nor returned, so
                // the union is narrowed in both directions. A member that exists but is not bound can only be dropped from
                // inputs: a caller cannot produce such a value, but the engine could still return one.
                Err(s) if s.kind == SkipKind::UnknownType => dropped.push(s),
                Err(s) if input && matches!(s.kind, SkipKind::OutsideSet | SkipKind::JsOnlyType | SkipKind::FeatureOff) => dropped.push(s),
                Err(s) => return Err(s),
            }
        }
        if members.is_empty() {
            return Err(dropped.into_iter().next().unwrap_or_else(|| Skip::new(SkipKind::UnknownType, "empty union")));
        }
        let ty = if members.len() == 1 {
            members.pop().unwrap()
        } else {
            let name = match typedef_name {
                Some(n) if dropped.is_empty() => naming::snake(n),
                _ => members.iter().map(Ty::slug).collect::<Vec<_>>().join("_or_"),
            };
            Ty::Union(Union { name, members })
        };
        if nullable_member {
            Ty::Nullable(Box::new(ty))
        } else {
            ty
        }
    } else {
        let has = |k: &str| t.ext.has(k) || ext.has(k);
        match t.name.as_str() {
            "undefined" | "void" => Ty::Undefined,
            "boolean" => Ty::Bool,
            "byte" => Ty::Int(IntKind::I8),
            "octet" => Ty::Int(IntKind::U8),
            "short" => Ty::Int(IntKind::I16),
            "unsigned short" => Ty::Int(IntKind::U16),
            "long" => Ty::Int(IntKind::I32),
            "unsigned long" => Ty::Int(IntKind::U32),
            "long long" => Ty::Int(IntKind::I64),
            "unsigned long long" => Ty::Int(IntKind::U64),
            "float" => Ty::Float { double: false, unrestricted: false },
            "unrestricted float" => Ty::Float { double: false, unrestricted: true },
            "double" => Ty::Float { double: true, unrestricted: false },
            "unrestricted double" => Ty::Float { double: true, unrestricted: true },
            // A moment: milliseconds since 1970 in UTC, the number in a JavaScript Date. JavaScript and Python give the
            // date itself (`plan::is_date`).
            "Date" => Ty::Float { double: true, unrestricted: false },
            "DOMString" | "USVString" | "ByteString" => {
                Ty::Str { atom: has("AtomString") || has("RequiresExistingAtomString"), null_to_empty: has("LegacyNullToEmptyString") }
            }
            "sequence" | "FrozenArray" => {
                let Some(a) = t.args.first() else { return Err(Skip::new(SkipKind::UnknownType, format!("{t}"))) };
                Ty::Sequence(Box::new(resolve_inner(m, a, &ExtAttrs::default(), input, depth + 1, None)?))
            }
            "Promise" => return Err(Skip::new(SkipKind::Promise, format!("{t}"))),
            n if EVENT_HANDLERS.contains(&n) => return Err(Skip::new(SkipKind::EventHandler, n.to_string())),
            "WindowProxy" => return Err(Skip::new(SkipKind::OutsideSet, "WindowProxy (the window is not in the bound set)")),
            n if JS_ONLY.contains(&n) => return Err(Skip::new(SkipKind::JsOnlyType, format!("{t}"))),
            n => match m.name_kind(n) {
                // Interfaces renamed by `[InterfaceName]` are known by their visible name.
                Some(NameKind::Interface) if m.aliases.contains_key(n) => {
                    let n = m.canonical(n);
                    check_in_set(m, n)?;
                    Ty::Interface(n.to_string())
                }
                Some(NameKind::Typedef) => {
                    let td = &m.typedefs[n];
                    let mut inner = td.ty.clone();
                    // `typedef [AtomString] DOMString Foo;` style attributes stay with the type.
                    inner.ext.inherit(&t.ext);
                    let r = resolve_inner(m, &inner, ext, input, depth + 1, Some(n))?;
                    return Ok(if t.nullable && !r.is_nullable() { Ty::Nullable(Box::new(r)) } else { r });
                }
                Some(NameKind::Interface) if n == "EventListener" => Ty::CallbackInterface(n.to_string()),
                Some(NameKind::Interface) => {
                    check_in_set(m, n)?;
                    Ty::Interface(n.to_string())
                }
                Some(NameKind::CallbackInterface) => {
                    check_in_set(m, n)?;
                    Ty::CallbackInterface(n.to_string())
                }
                Some(NameKind::Dictionary) => {
                    check_in_set(m, n)?;
                    Ty::Dictionary(n.to_string())
                }
                Some(NameKind::Enum) => {
                    check_in_set(m, n)?;
                    Ty::Enum(n.to_string())
                }
                Some(NameKind::Callback) => {
                    check_in_set(m, n)?;
                    Ty::Callback(n.to_string())
                }
                Some(k) => return Err(Skip::new(SkipKind::UnknownType, format!("{n} is a {k:?}, not a type"))),
                None => return Err(Skip::new(SkipKind::UnknownType, n.to_string())),
            },
        }
    };
    Ok(if t.nullable && !base.is_nullable() { Ty::Nullable(Box::new(base)) } else { base })
}

fn check_in_set(m: &Model, name: &str) -> Result<(), Skip> {
    match m.group_of_name(name) {
        Some(_) => {
            if let Some(cond) = conditional_of_type(m, name) {
                if let Some(f) = m.conditional_unmet(&cond) {
                    return Err(Skip::new(SkipKind::FeatureOff, format!("{name} needs ENABLE({f})")));
                }
            }
            Ok(())
        }
        None => Err(Skip::new(SkipKind::OutsideSet, format!("{name} ({})", m.file_of(name).unwrap_or("not defined in any IDL file")))),
    }
}

fn conditional_of_type(m: &Model, name: &str) -> Option<String> {
    let ext = if let Some(i) = m.interfaces.get(name) {
        &i.ext
    } else if let Some(d) = m.dictionaries.get(name) {
        &d.ext
    } else if let Some(e) = m.enums.get(name) {
        &e.ext
    } else {
        let c = m.callbacks.get(name)?;
        &c.ext
    };
    ext.get("Conditional").map(str::to_string)
}

/// The group in which a type can first be named: the highest group among the types it mentions. Dictionaries count the
/// members that are bound (see [`dictionary_fields`]).
pub fn group_of(m: &Model, t: &Ty) -> Group {
    group_of_inner(m, t, 0)
}

/// The group that declares a union, dictionary or sequence type made only of numbers, booleans and strings: the lowest
/// group with generated declarations.
pub const PLAIN_GROUP: Group = Group(1);

fn group_of_inner(m: &Model, t: &Ty, depth: usize) -> Group {
    if depth > 8 {
        return RUNTIME;
    }
    match t {
        Ty::Interface(n) | Ty::CallbackInterface(n) | Ty::Enum(n) => m.group_of_name(n).unwrap_or(RUNTIME),
        Ty::Callback(n) => {
            let mut g = m.group_of_name(n).unwrap_or(RUNTIME);
            let cb = &m.callbacks[n];
            for a in &cb.args {
                if let Ok(at) = resolve(m, &a.ty, &a.ext, false) {
                    g = g.max(group_of_inner(m, &at, depth + 1));
                }
            }
            g
        }
        Ty::Dictionary(n) => {
            let mut g = m.group_of_name(n).unwrap_or(RUNTIME);
            for f in dictionary_fields(m, n).0 {
                g = g.max(group_of_inner(m, &f.ty, depth + 1));
            }
            g
        }
        Ty::Sequence(t) | Ty::Nullable(t) => group_of_inner(m, t, depth),
        Ty::Union(u) => u.members.iter().map(|x| group_of_inner(m, x, depth)).max().unwrap_or(RUNTIME).max(PLAIN_GROUP),
        _ => RUNTIME,
    }
}

/// A bound dictionary member.
#[derive(Clone, Debug)]
pub struct Field {
    pub idl_name: String,
    pub c_name: String,
    pub cpp_name: String,
    pub ty: Ty,
    pub required: bool,
    pub default: Option<crate::idl::Value>,
}

impl Field {
    /// Is leaving the member out different from giving null? The web's `timeline` of `element.animate()` is one: left out it
    /// is the document's timeline, and null is none.
    pub fn null_is_not_absent(&self) -> bool {
        !self.required && self.default.is_none() && matches!(&self.ty, Ty::Nullable(x) if matches!(**x, Ty::Interface(_)))
    }

    /// Does the C struct have a `has_` member for it? A number has no value that says "left out", and a null pointer says
    /// nothing else unless the flag is set.
    pub fn has_flag(&self) -> bool {
        self.null_is_not_absent() || (!self.required && self.default.is_none() && self.ty.is_plain())
    }
}

/// The members of a dictionary that can be bound, and those that cannot (with the reason).
pub fn dictionary_fields(m: &Model, name: &str) -> (Vec<Field>, Vec<(String, Skip)>) {
    let mut ok = Vec::new();
    let mut skipped = Vec::new();
    for (dm, _file) in m.dictionary_members(name) {
        if let Some(c) = dm.ext.get("Conditional") {
            if let Some(f) = m.conditional_unmet(c) {
                skipped.push((dm.name.clone(), Skip::new(SkipKind::FeatureOff, format!("needs ENABLE({f})"))));
                continue;
            }
        }
        match resolve(m, &dm.ty, &dm.ext, true).and_then(|ty| crate::abi::supported(&ty, false).map(|_| ty)) {
            // `(FramesPerSecond or AnimationFrameRatePreset) frameRate = "auto"`: only the number is left of the union, and
            // the default is one of the names.
            Ok(ty @ (Ty::Int(_) | Ty::Float { .. })) if matches!(dm.default, Some(Value::Str(_))) => {
                skipped.push((dm.name.clone(), Skip::new(SkipKind::NotExposed, format!("the default is a string, and the C type is {ty}"))));
            }
            Ok(ty) => ok.push(Field {
                idl_name: dm.name.clone(),
                c_name: naming::c_ident(&dm.name),
                cpp_name: dm.ext.get("ImplementedAs").map(str::to_string).unwrap_or_else(|| dm.name.clone()),
                ty,
                required: dm.required,
                default: dm.default.clone(),
            }),
            Err(s) => skipped.push((dm.name.clone(), s)),
        }
    }
    (ok, skipped)
}

/// Can a dictionary be bound at all? Not if a `required` member cannot be.
pub fn dictionary_unbindable(m: &Model, name: &str) -> Option<Skip> {
    for (dm, _) in m.dictionary_members(name) {
        if dm.required {
            if let Err(s) = resolve(m, &dm.ty, &dm.ext, true) {
                return Some(Skip::new(s.kind, format!("required member {name}.{} uses {}", dm.name, s.detail)));
            }
        }
    }
    None
}
