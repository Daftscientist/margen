//! What the layers over the whole library wrap: the declarations of every wired group, merged. The C++ layer, the Python and
//! JavaScript bindings and `api.json` are all written from this, so they cover the same interfaces and functions.

use crate::decls::Decls;
use crate::groups;
use crate::model::Model;
use crate::plan::Plan;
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
}
