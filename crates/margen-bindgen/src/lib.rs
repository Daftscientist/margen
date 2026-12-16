//! margen-bindgen: generates Margen's C ABI for the web APIs from WebKit's WebIDL files.
//!
//! See the crate README for how to run it and docs/BINDINGS.md for the design it implements.

pub mod abi;
pub mod decls;
pub mod emit_c;
pub mod groups;
pub mod idl;
pub mod model;
pub mod naming;
pub mod plan;
pub mod types;
pub mod adapters;
pub mod emit_cpp;
