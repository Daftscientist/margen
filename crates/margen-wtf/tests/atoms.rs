//! WebCore's common atom strings (`platform/CommonAtomStrings.cpp`).

extern crate margen_wtf;

use std::ffi::CString;

#[repr(C)]
struct Bytes {
    data: *mut u8,
    length: usize,
}

extern "C" {
    fn margen_wtf_initialize_main_thread();
    fn margen_wtf_initialize_common_atom_strings();
    fn margen_wtf_common_atom(name: *const std::os::raw::c_char, is_table_atom: *mut bool) -> Bytes;
    fn margen_wtf_bytes_free(bytes: Bytes);
}

/// The text of the common atom named `name` in CommonAtomStrings.h, and whether it is the atom the current thread's
/// atom table holds for that text.
fn common_atom(name: &str) -> (String, bool) {
    let name = CString::new(name).unwrap();
    let mut is_table_atom = false;
    // SAFETY: `name` is NUL-terminated; the returned buffer is copied, then freed once.
    unsafe {
        let bytes = margen_wtf_common_atom(name.as_ptr(), &mut is_table_atom);
        let text = if bytes.length == 0 { Vec::new() } else { std::slice::from_raw_parts(bytes.data, bytes.length).to_vec() };
        margen_wtf_bytes_free(bytes);
        (String::from_utf8(text).unwrap(), is_table_atom)
    }
}

#[test]
fn common_atoms_initialized() {
    // Atoms belong to the thread that creates them, so everything here runs on this one thread, which becomes WTF's
    // main thread (the common atoms are main-thread globals). This binary has no other test.
    // SAFETY: plain calls into the C side, all on this thread.
    unsafe {
        margen_wtf_initialize_main_thread();
        margen_wtf_initialize_common_atom_strings();
    }
    for (name, text) in [
        ("star", "*"),
        ("none", "none"),
        ("auto", "auto"),
        ("textHTMLContentType", "text/html"),
        ("cssContentType", "text/css"),
        ("imageSVGContentType", "image/svg+xml"),
        ("xmlns", "xmlns"),
    ] {
        assert_eq!(common_atom(name), (text.to_string(), true), "common atom {name}");
    }
    assert_eq!(common_atom("noSuchAtom"), (String::new(), false));
}
