//! One interface's generated output as a single text, for the snapshot tests (tests/snapshots/).

use crate::{coverage, emit_c, emit_cpp, emit_rust, groups, Bindings};
use std::fmt::Write;

pub fn interface(b: &Bindings, name: &str) -> String {
    let (m, plan) = (&b.model, &b.plan);
    let mut o = String::new();
    let functions: Vec<_> = plan.functions.iter().filter(|f| f.iface == name).collect();
    let _ = writeln!(o, "==== {name}: coverage ====\n");
    if let Some(r) = plan.reports.iter().find(|r| r.name == name) {
        match (&r.interface_skip, r.group) {
            (Some(s), _) => {
                let _ = writeln!(o, "not generated: {}: {}", s.kind.label(), s.detail);
            }
            (None, Some(g)) => o.push_str(&coverage::interface_entry(m, r, g)),
            (None, None) => {
                let _ = writeln!(o, "outside the bound API set");
            }
        }
    }
    let _ = writeln!(o, "\n==== {name}: C ====\n");
    if plan.handle_types.values().any(|hs| hs.iter().any(|h| h == name)) {
        emit_c::emit_handle_functions(&mut o, m, name);
    }
    for f in &functions {
        let _ = writeln!(o, "/* in margen/{}.h */", groups::info(f.group).name);
        o.push_str(&emit_c::function_decl(f));
    }
    let _ = writeln!(o, "==== {name}: C++ glue ====\n");
    for f in &functions {
        o.push_str(&emit_cpp::function_body(m, f));
        o.push('\n');
    }
    let _ = writeln!(o, "==== {name}: Rust ====\n");
    for f in &functions {
        o.push_str(&emit_rust::function_wrapper(m, f));
        o.push('\n');
    }
    o
}
