// SPDX-License-Identifier: LGPL-2.1-or-later
fn main() {
    println!("cargo:include={}/include", env!("CARGO_MANIFEST_DIR"));
    println!("cargo:rerun-if-changed=include");
}
