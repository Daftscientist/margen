//! What the layers over the whole library wrap: the declarations of every wired group, merged. The C++ layer, the Python and
//! JavaScript bindings and `api.json` are all written from this, so they cover the same interfaces and functions.

use crate::decls::Decls;
use crate::groups;
use crate::idl::MemberKind;
use crate::model::Model;
use crate::plan::{FnKind, Function, Plan};
use crate::types::{self, Ty, Union};
use std::collections::{BTreeMap, BTreeSet};

pub struct Scope<'a> {
    pub m: &'a Model,
    pub plan: &'a Plan,
    /// Interfaces with a handle type.
    pub handles: Vec<String>,
    pub handle_set: BTreeSet<String>,
    /// The handles whose operations the caller implements (`EventListener`, `NodeFilter`).
    pub callback_interfaces: Vec<String>,
    pub enums: Vec<String>,
    pub callbacks: Vec<String>,
    /// Unions and dictionaries, with whether each is passed in and whether it is returned.
    pub unions: BTreeMap<Union, (bool, bool)>,
    pub dicts: BTreeMap<String, (bool, bool)>,
    /// Indexes into the plan's functions and constants.
    pub functions: Vec<usize>,
    pub constants: Vec<usize>,
}

impl<'a> Scope<'a> {
    pub fn new(m: &'a Model, plan: &'a Plan, decls: &'a Decls) -> Self {
        let mut s = Scope {
            m,
            plan,
            handles: Vec::new(),
            handle_set: BTreeSet::new(),
            callback_interfaces: Vec::new(),
            enums: Vec::new(),
            callbacks: Vec::new(),
            unions: BTreeMap::new(),
            dicts: BTreeMap::new(),
            functions: Vec::new(),
            constants: Vec::new(),
        };
        for g in groups::wired() {
            let d = &decls.groups[&g];
            s.handles.extend(d.handles.iter().cloned());
            s.callback_interfaces.extend(d.callback_interfaces.iter().cloned());
            s.enums.extend(d.enums.iter().cloned());
            s.callbacks.extend(d.callbacks.iter().cloned());
            for u in &d.unions_in {
                s.unions.entry(u.clone()).or_default().0 = true;
            }
            for u in &d.unions_out {
                s.unions.entry(u.clone()).or_default().1 = true;
            }
            for n in &d.dicts_in {
                s.dicts.entry(n.clone()).or_default().0 = true;
            }
            for n in &d.dicts_out {
                s.dicts.entry(n.clone()).or_default().1 = true;
            }
            s.functions.extend(d.functions.iter().copied());
            s.constants.extend(d.constants.iter().copied());
        }
        s.handle_set = s.handles.iter().cloned().collect();
        s
    }

    /// The parent class of a handle class: its nearest ancestor that has a handle here.
    pub fn parent(&self, h: &str) -> Option<String> {
        self.m.ancestors(h).into_iter().find(|a| self.handle_set.contains(a))
    }

    pub fn root(&self, h: &str) -> String {
        let mut cur = h.to_string();
        while let Some(p) = self.parent(&cur) {
            cur = p;
        }
        cur
    }

    /// The dictionaries that a program passes.
    pub fn dicts_in(&self) -> Vec<&str> {
        self.dicts.iter().filter(|(_, (input, _))| *input).map(|(d, _)| d.as_str()).collect()
    }

    /// The dictionaries that a member returns.
    pub fn dicts_out(&self) -> Vec<&str> {
        self.dicts.iter().filter(|(_, (_, out))| *out).map(|(d, _)| d.as_str()).collect()
    }

    /// The dictionaries with a generated type in JavaScript and Python (see [`KEYFRAMES`]).
    pub fn dict_types(&self) -> Vec<&str> {
        self.dicts.keys().map(String::as_str).filter(|d| !KEYFRAMES.contains(d)).collect()
    }

    pub fn dict_fields(&self, d: &str) -> Vec<types::Field> {
        types::dictionary_fields(self.m, d).0
    }

    /// The arguments the engine gives a callback function, with their C names.
    pub fn callback_args(&self, c: &str) -> Vec<(String, Ty)> {
        let m = self.m;
        m.callbacks[c].args.iter().filter_map(|a| types::resolve(m, &a.ty, &a.ext, false).ok().map(|t| (crate::naming::c_ident(&a.name), t))).collect()
    }

    /// The handle classes, each after its parent.
    pub fn class_order(&self) -> Vec<String> {
        fn visit(s: &Scope, h: &str, out: &mut Vec<String>) {
            if out.iter().any(|x| x == h) {
                return;
            }
            if let Some(p) = s.parent(h) {
                visit(s, &p, out);
            }
            out.push(h.to_string());
        }
        let mut out: Vec<String> = Vec::new();
        for h in &self.handles {
            visit(self, h, &mut out);
        }
        out
    }

    /// Interfaces and namespaces with functions but no handle (`CSS`): classes with static members only.
    pub fn static_holders(&self) -> BTreeSet<String> {
        self.functions.iter().map(|i| &self.plan.functions[*i].iface).filter(|i| !self.handle_set.contains(*i)).cloned().collect()
    }

    /// Every class: the handle classes in [`Scope::class_order`], then the static holders.
    pub fn classes(&self) -> Vec<String> {
        let mut out = self.class_order();
        out.extend(self.static_holders());
        out
    }

    /// Whether an operation may return what the operation of the same name of a parent interface cannot: `namedItem` of a
    /// form's controls may find a RadioNodeList. The IDL allows that; the type checkers of Python and TypeScript do not.
    pub fn widens_parent(&self, interface: &str, name: &str, f: &Function) -> bool {
        matches!(f.ret.inner(), Ty::Union(..))
            && std::iter::successors(self.parent(interface), |p| self.parent(p))
                .any(|p| self.members(&p).iter().any(|(n, m)| n == name && m.operations.iter().any(|above| above.ret != f.ret)))
    }

    /// Whether an attribute has another type than the attribute of the same name of a parent interface: `className` of an SVG
    /// element is an SVGAnimatedString, and a string of every other element. The IDL allows that too; the type checkers do not.
    pub fn retypes_parent(&self, interface: &str, name: &str, getter: &Function) -> bool {
        std::iter::successors(self.parent(interface), |p| self.parent(p))
            .any(|p| self.members(&p).iter().any(|(n, m)| n == name && m.getter.is_some_and(|above| above.ret != getter.ret)))
    }

    /// The interfaces and dictionaries of the CSS object model, which the packages also offer beside the `Style` engine:
    /// what the `cssom` headers declare, and the `CSS` namespace.
    pub fn style_names(&self, decls: &Decls) -> Vec<String> {
        let d = &decls.groups[&crate::groups::by_name("cssom").expect("the cssom group exists")];
        let mut names: Vec<String> = d.handles.iter().cloned().chain(d.dicts_in.iter().cloned()).collect();
        names.extend(self.static_holders().into_iter().filter(|n| n == "CSS"));
        names.sort();
        names.dedup();
        names
    }

    /// The members of a class by web name, in the order of the IDL.
    pub fn members(&self, class: &str) -> Vec<(String, Member<'a>)> {
        let mut out: Vec<(String, Member<'a>)> = Vec::new();
        for i in &self.functions {
            let f = &self.plan.functions[*i];
            if f.iface != class {
                continue;
            }
            let at = match out.iter().position(|(n, _)| *n == f.idl_name) {
                Some(at) => at,
                None => {
                    out.push((f.idl_name.clone(), Member::default()));
                    out.len() - 1
                }
            };
            match f.kind {
                FnKind::Getter => out[at].1.getter = Some(f),
                FnKind::Setter => out[at].1.setter = Some(f),
                FnKind::Operation | FnKind::Constructor => out[at].1.operations.push(f),
            }
        }
        for (_, m) in &mut out {
            m.operations.sort_by_key(|f| (f.params.len(), f.params.iter().filter(|p| !p.optional).count()));
        }
        out
    }

    /// Is the interface a list: `length` and `item(index)`, or `getItem(index)` as the lists of SVG have it? Then the languages index it and loop over it (`list[0]`).
    pub fn list_item(&self, class: &str) -> Option<&'a Function> {
        let of = |name: &str, kind: FnKind| {
            self.functions.iter().map(|i| &self.plan.functions[*i]).find(|f| f.iface == class && f.idl_name == name && f.kind == kind)
        };
        of("length", FnKind::Getter)?;
        of("item", FnKind::Operation).or_else(|| of("getItem", FnKind::Operation)).filter(|f| f.params.len() == 1)
    }

    /// Where an assignment to a read-only attribute with `[PutForwards]` goes: `element.style = "color: red"` sets
    /// `element.style.cssText`. Gives the setter of that attribute. A language with properties writes the assignment; C, C++
    /// and Rust call the setter.
    pub fn forwarded(&self, getter: &Function) -> Option<&'a Function> {
        let is_it = |m: &MemberKind| matches!(m, MemberKind::Attribute { name, .. } if *name == getter.idl_name);
        let attribute = self.m.interfaces.get(&getter.iface)?.members.iter().find(|im| is_it(&im.member.kind))?;
        let target = attribute.member.ext.get("PutForwards")?;
        let Ty::Interface(class) = getter.ret.inner() else { return None };
        let setters = || self.functions.iter().map(|i| &self.plan.functions[*i]).filter(|f| f.kind == FnKind::Setter && f.idl_name == target);
        std::iter::successors(Some(class.clone()), |c| self.parent(c)).find_map(|c| setters().find(|f| f.iface == c))
    }

    /// The constants of an interface: web names and values.
    pub fn constants_of(&self, class: &str) -> Vec<(String, String)> {
        let all = self.constants.iter().map(|i| &self.plan.constants[*i]);
        all.filter(|c| c.0 == class).map(|(_, idl, _, _, v, _)| (idl.clone(), v.to_string())).collect()
    }
}

/// The functions of a class that share a web name, as a language with properties writes them: one property, or one method
/// for all the overloads, of which the one with the fewest parameters is first.
#[derive(Default)]
pub struct Member<'a> {
    pub getter: Option<&'a Function>,
    pub setter: Option<&'a Function>,
    pub operations: Vec<&'a Function>,
}

/// The keyframes of the Web Animations API. In JavaScript and Python they have the shapes that the web gives them, with a
/// property of the element as a key (`{ offset: 0, marginLeft: "4px" }`), which WebIDL cannot say; the C structs have a list
/// of names and values. Hand-written code converts between the two (`bun/keyframes.js`, `_keyframes.py`) and has the types.
pub const KEYFRAMES: [&str; 3] = ["Keyframe", "KeyframeProperty", "ComputedKeyframe"];

/// Is this the list of keyframes that a member takes or returns?
pub fn is_keyframes(t: &Ty) -> bool {
    matches!(t.inner(), Ty::Sequence(e) if matches!(&**e, Ty::Dictionary(d) if d == "Keyframe" || d == "ComputedKeyframe"))
}

/// The promises of an animation, with what each says when it settles. The engine has none (docs/BINDINGS.md, section 14):
/// the hand-written `bun/animations.js` and `_animations.py` make them from the animation's state, and only their types are
/// generated.
pub const PROMISES_OF_ANIMATION: [(&str, &str); 2] =
    [("ready", "Settles when the animation has started or paused."), ("finished", "Settles when the animation has reached its end.")];

/// Is a call of the overload `shorter` a call of `longest` with arguments left out at the end?
pub fn is_beginning_of(shorter: &Function, longest: &Function) -> bool {
    shorter.params.len() < longest.params.len() && shorter.params.iter().zip(&longest.params).all(|(a, b)| a.ty == b.ty)
}

/// Can `longest` never be called with as few arguments as `shorter` takes? The number of arguments tells the two apart then,
/// whatever their types: `scroll(options)` and `scroll(x, y)`.
pub fn differs_in_count(shorter: &Function, longest: &Function) -> bool {
    shorter.params.len() < longest.params.iter().filter(|p| !p.optional && !p.variadic).count()
}

/// `values` takes an object where `options` takes a dictionary, one argument each: the type tells the two apart
/// (`multiply(matrix)` and `multiply({ a: 2 })` of `SVGMatrix`).
pub fn object_or_dictionary(options: &Function, values: &Function) -> bool {
    let only = |f: &Function| if let [p] = &f.params[..] { Some(p.ty.inner().clone()) } else { None };
    matches!((only(options), only(values)), (Some(Ty::Dictionary(_)), Some(Ty::Interface(_))))
}

/// An event has no document of its own, but reads its time from one: the runtime finds it, so `timeStamp` stays a property.
pub fn needs_document_of_event(f: &Function) -> bool {
    f.explicit_document && !f.is_static && f.kind == FnKind::Getter
}

/// Operations that return an object and never run a callback of the program (a listener, a node filter).
const SILENT: &[&str] = &[
    "cloneNode", "closest", "createAttribute", "createComment", "createDocumentFragment", "createElement", "createElementNS", "createTextNode",
    "getAttributeNode", "getElementById", "getElementsByClassName", "getElementsByName", "getElementsByTagName", "getElementsByTagNameNS", "getNamedItem",
    "getRootNode", "item", "namedItem", "querySelector", "querySelectorAll",
];

/// Whether `f` never runs a callback of the program. A callback runs on the thread that made the call, except in a job on the
/// engine's thread (docs/BINDINGS.md, section 18), so only such a function may be called inside a job that the bindings
/// make: they do, to learn the class of the object it returns in the same hand-over. Reading an attribute runs none.
pub fn runs_no_callback(f: &Function) -> bool {
    f.kind == FnKind::Getter || SILENT.contains(&f.idl_name.as_str())
}
