// SPDX-License-Identifier: MIT OR Apache-2.0
fn main() {
    println!("cargo:include={}/include", env!("CARGO_MANIFEST_DIR"));
    println!("cargo:rerun-if-changed=include");
}
