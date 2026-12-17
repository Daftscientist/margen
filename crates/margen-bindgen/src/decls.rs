//! What each group declares: handle types, enumerations, dictionaries, unions, callbacks, slice and array types,
//! constants and functions. Every type is declared once, in the lowest group that can name everything it mentions.

use crate::groups::{self, Group, RUNTIME};
use crate::model::{InterfaceKind, Model};
use crate::plan::{Function, Plan};
use crate::types::{self, Ty, Union};
use std::collections::{BTreeMap, BTreeSet};

#[derive(Default)]
pub struct GroupDecls {
    pub handles: Vec<String>,
    /// Callback interfaces (and `EventListener`) declared here; they get a `_new` constructor.
    pub callback_interfaces: Vec<String>,
    pub enums: Vec<String>,
    pub callbacks: Vec<String>,
    pub unions_in: Vec<Union>,
    pub unions_out: Vec<Union>,
    pub dicts_in: Vec<String>,
    pub dicts_out: Vec<String>,
    /// Element types whose slice (input) and array (output) types are declared here.
    pub slices: Vec<Ty>,
    pub arrays: Vec<Ty>,
    pub constants: Vec<usize>,
    pub functions: Vec<usize>,
    /// Lower groups this group's header must include.
    pub deps: BTreeSet<Group>,
}

pub struct Decls {
    pub groups: BTreeMap<Group, GroupDecls>,
}

fn named_groups(m: &Model, t: &Ty, out: &mut BTreeSet<Group>) {
    match t {
        Ty::Interface(n) | Ty::CallbackInterface(n) | Ty::Enum(n) | Ty::Callback(n) | Ty::Dictionary(n) => {
            out.insert(types::group_of(m, t));
            if let Some(g) = m.group_of_name(n) {
                out.insert(g);
            }
        }
        Ty::Union(u) => {
            out.insert(types::group_of(m, t));
            for x in &u.members {
                named_groups(m, x, out);
            }
        }
        Ty::Sequence(e) => {
            out.insert(types::group_of(m, t));
            named_groups(m, e, out);
        }
        Ty::Nullable(x) => named_groups(m, x, out),
        _ => {}
    }
}

/// Element types whose slice and array types live in `common.h` (numbers and booleans) and `margen/abi.h` (strings).
pub fn runtime_elem(t: &Ty) -> bool {
    matches!(t.inner(), Ty::Bool | Ty::Int(_) | Ty::Float { .. } | Ty::Str { .. })
}

pub fn build(m: &Model, plan: &Plan) -> Decls {
    let mut gs: BTreeMap<Group, GroupDecls> = groups::all().map(|g| (g, GroupDecls::default())).collect();
    for (g, names) in &plan.handle_types {
        for n in names {
            let cb = n == "EventListener" || m.interfaces[n].kind == InterfaceKind::CallbackInterface;
            let d = gs.get_mut(g).unwrap();
            d.handles.push(n.clone());
            if cb {
                d.callback_interfaces.push(n.clone());
            }
        }
    }
    let mut seen_slices = BTreeSet::new();
    let mut seen_arrays = BTreeSet::new();
    for (t, dirs) in &plan.used {
        let g = types::group_of(m, t);
        let d = gs.get_mut(&g).unwrap();
        match t {
            Ty::Enum(n) => d.enums.push(n.clone()),
            Ty::Callback(n) => d.callbacks.push(n.clone()),
            Ty::Dictionary(n) => {
                if dirs.contains(&false) {
                    d.dicts_in.push(n.clone());
                }
                if dirs.contains(&true) {
                    d.dicts_out.push(n.clone());
                }
            }
            Ty::Union(u) => {
                if dirs.contains(&false) {
                    d.unions_in.push(u.clone());
                }
                if dirs.contains(&true) {
                    d.unions_out.push(u.clone());
                }
            }
            Ty::Sequence(e) => {
                let e = e.inner().clone();
                if runtime_elem(&e) {
                    continue;
                }
                let eg = types::group_of(m, &e);
                if dirs.contains(&false) && seen_slices.insert(crate::abi::slice(&e)) {
                    gs.get_mut(&eg).unwrap().slices.push(e.clone());
                }
                if dirs.contains(&true) && seen_arrays.insert(crate::abi::array(&e)) {
                    gs.get_mut(&eg).unwrap().arrays.push(e.clone());
                }
            }
            _ => {}
        }
    }
    // Enumerations used only inside sequences or as union members are still declared.
    let mut extra_enums = Vec::new();
    for t in plan.used.keys() {
        if let Ty::Sequence(e) = t {
            if let Ty::Enum(n) = e.inner() {
                extra_enums.push(n.clone());
            }
        }
    }
    for n in extra_enums {
        let g = types::group_of(m, &Ty::Enum(n.clone()));
        let d = gs.get_mut(&g).unwrap();
        if !d.enums.contains(&n) {
            d.enums.push(n);
        }
    }
    for (i, c) in plan.constants.iter().enumerate() {
        gs.get_mut(&c.5).unwrap().constants.push(i);
    }
    for (i, f) in plan.functions.iter().enumerate() {
        gs.get_mut(&f.group).unwrap().functions.push(i);
    }
    // Dependencies: every group whose types this group's declarations mention.
    let mut deps: BTreeMap<Group, BTreeSet<Group>> = BTreeMap::new();
    for (g, d) in &gs {
        let mut set = BTreeSet::new();
        for f in d.functions.iter().map(|i| &plan.functions[*i]) {
            fn_groups(m, f, &mut set);
        }
        for h in &d.handles {
            for a in m.ancestors(h) {
                if let Some(ag) = m.group_of_name(&a) {
                    set.insert(ag);
                }
            }
        }
        for n in &d.dicts_in {
            for f in types::dictionary_fields(m, n).0 {
                named_groups(m, &f.ty, &mut set);
            }
        }
        for n in &d.dicts_out {
            for f in types::dictionary_fields(m, n).0 {
                named_groups(m, &f.ty, &mut set);
            }
        }
        for u in d.unions_in.iter().chain(&d.unions_out) {
            for x in &u.members {
                named_groups(m, x, &mut set);
            }
        }
        for c in &d.callbacks {
            for a in &m.callbacks[c].args {
                if let Ok(t) = types::resolve(m, &a.ty, &a.ext, false) {
                    named_groups(m, &t, &mut set);
                }
            }
        }
        for e in d.slices.iter().chain(&d.arrays) {
            named_groups(m, e, &mut set);
        }
        set.remove(g);
        set.remove(&RUNTIME);
        set.retain(|x| x < g);
        deps.insert(*g, set);
    }
    for (g, d) in gs.iter_mut() {
        d.deps = deps.remove(g).unwrap_or_default();
        d.enums.sort();
        d.enums.dedup();
        d.callbacks.sort();
        d.callbacks.dedup();
    }
    Decls { groups: gs }
}

pub fn fn_groups(m: &Model, f: &Function, set: &mut BTreeSet<Group>) {
    for p in &f.params {
        named_groups(m, &p.ty, set);
    }
    named_groups(m, &f.ret, set);
    if let Some(g) = m.group_of_name(&f.iface) {
        set.insert(g);
    }
    if f.explicit_document {
        if let Some(g) = m.group_of_name("Document") {
            set.insert(g);
        }
    }
}
