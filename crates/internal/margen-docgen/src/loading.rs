// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

//! The declarations of the Load engine and what goes around its hook, which no WebIDL has: they are written by hand in every
//! language. This table says what each language calls them, and [`declarations`] checks that the bindings still do.

use crate::lang::Lang;
use crate::surface::Declaration;
use std::path::Path;

/// Where each language declares them.
fn source(lang: Lang) -> &'static [&'static str] {
    match lang {
        Lang::Rust => &["crates/loader/src/loader.rs", "crates/loader/src/controls.rs", "crates/loader/src/record.rs", "crates/loader/src/cache.rs"],
        Lang::C => &["crates/loader/include/margen/loader.h"],
        Lang::Cpp => &["crates/margen/include/margen/margen.hpp", "crates/loader/include/margen/loader.hpp"],
        Lang::Python => &["bindings/python/src/margen/loader.py"],
        Lang::Bun => &["bindings/js/lib/index.d.ts", "bindings/js/lib/loader.d.ts"],
    }
}

/// What a language has to import or include for them.
fn home(lang: Lang, interface: &str) -> &'static str {
    match (lang, interface) {
        (Lang::Rust, "Load") => "margen::Load",
        (Lang::Rust, "Controls") => "margen::loader::Controls",
        (Lang::Rust, "Recording") => "margen::loader::Recording",
        (Lang::Rust, "Cache") => "margen::loader::Cache",
        _ => "",
    }
}

/// A member: its interface and web name, and in each language its name, the text to find in the binding, and the signature to
/// show where the text alone does not say enough (empty: the text itself).
type Row = (Lang, &'static str, &'static str, &'static str, &'static str, &'static str);

const MEMBERS: &[Row] = &[
    (Lang::Rust, "Load", "constructor", "Load::new", "pub fn new(hook: impl Hook + 'static) -> Load", ""),
    (Lang::C, "Load", "constructor", "margen_load_hook_new", "margen_load_hook* margen_load_hook_new(margen_load_fn load, void* user_data, margen_free_fn free_user_data)", ""),
    (Lang::Cpp, "Load", "constructor", "Load", "explicit Load(F function)", "Load(std::function<load::Response(const load::Request&)> function)"),
    (Lang::Python, "Load", "constructor", "Load", "def __init__(self, hook: Union[HookFunction, Hook, Controls], cors: bool = True, csp: bool = True, limits: Optional[Limits] = None)", "Load(hook: Hook, cors: bool = True, csp: bool = True, limits: Limits | None = None)"),
    (Lang::Bun, "Load", "constructor", "Load", "constructor(hook: LoadHook, options?: {", "new Load(hook: LoadHook, options?: { cors?: boolean, csp?: boolean, limits?: LoadLimits })"),
    (Lang::Rust, "Controls", "constructor", "Controls::new", "pub fn new(inner: impl Hook + 'static) -> Controls", ""),
    (Lang::C, "Controls", "constructor", "margen_load_controls_new", "margen_load_controls* margen_load_controls_new(margen_load_hook* inner)", ""),
    (Lang::Cpp, "Controls", "constructor", "Controls", "explicit Controls(const Hook& inner)", "load::Controls(const load::Hook& inner)"),
    (Lang::Python, "Controls", "constructor", "Controls", "allow_private_addresses: bool = False, limits: Optional[Limits] = None, cache: Optional[Cache] = None", "Controls(hook: Hook, allow: Iterable[Rule] = (), deny: Iterable[Rule] = (), allow_private_addresses: bool = False, limits: Limits | None = None, cache: Cache | None = None, record: Recording | None = None, headers: Mapping[str, str] | None = None)"),
    (Lang::Bun, "Controls", "constructor", "Controls", "constructor(hook: LoadHook, init?: ControlsInit)", "new Controls(hook: LoadHook, init?: ControlsInit)"),
    (Lang::Rust, "Controls", "log", "log", "pub fn log(&self) -> Vec<LogEntry>", ""),
    (Lang::C, "Controls", "log", "margen_load_controls_log_count", "size_t margen_load_controls_log_count(margen_load_controls* controls)", ""),
    (Lang::Cpp, "Controls", "log", "log", "std::vector<LogEntry> log()", ""),
    (Lang::Python, "Controls", "log", "log", "def log(self) -> List[LogEntry]:", "log: List[LogEntry]"),
    (Lang::Bun, "Controls", "log", "log", "readonly log: LogEntry[]", "log: LogEntry[]"),
    (Lang::Rust, "Recording", "constructor", "Recording::new", "pub fn new() -> Recording", ""),
    (Lang::C, "Recording", "constructor", "margen_load_recording_new", "margen_load_recording* margen_load_recording_new(void)", ""),
    (Lang::Cpp, "Recording", "constructor", "Recording", "Recording() : m_recording", "load::Recording()"),
    (Lang::Python, "Recording", "constructor", "Recording", "class Recording:", "Recording()"),
    (Lang::Bun, "Recording", "constructor", "Recording", "export class Recording {", "new Recording()"),
    (Lang::Rust, "Recording", "save", "to_bytes", "pub fn to_bytes(&self) -> Vec<u8>", ""),
    (Lang::C, "Recording", "save", "margen_load_recording_save", "size_t margen_load_recording_save(const margen_load_recording* recording, uint8_t* destination, size_t capacity)", ""),
    (Lang::Cpp, "Recording", "save", "save", "std::vector<uint8_t> save()", ""),
    (Lang::Python, "Recording", "save", "save", "def save(self) -> bytes", "save() -> bytes"),
    (Lang::Bun, "Recording", "save", "save", "save(): Uint8Array", ""),
    (Lang::Rust, "Recording", "load", "Recording::from_bytes", "pub fn from_bytes(bytes: &[u8]) -> Result<Recording, LoadError>", ""),
    (Lang::C, "Recording", "load", "margen_load_recording_load", "margen_status margen_load_recording_load(const uint8_t* bytes, size_t length, margen_load_recording** result)", ""),
    (Lang::Cpp, "Recording", "load", "load", "static Recording load(std::span<const uint8_t> bytes)", ""),
    (Lang::Python, "Recording", "load", "load", "def load(cls, data: bytes) -> \"Recording\"", "Recording.load(data: bytes) -> Recording"),
    (Lang::Bun, "Recording", "load", "load", "static load(bytes: Uint8Array | ArrayBuffer): Recording", "Recording.load(bytes: Uint8Array | ArrayBuffer): Recording"),
    (Lang::Rust, "Recording", "replay", "replay", "pub fn replay(&self) -> Replay", ""),
    (Lang::C, "Recording", "replay", "margen_load_recording_replay", "margen_load_hook* margen_load_recording_replay(margen_load_recording* recording)", ""),
    (Lang::Cpp, "Recording", "replay", "replay", "Hook replay()", ""),
    (Lang::Python, "Recording", "replay", "replay", "def replay(self) -> Hook", "replay() -> Hook"),
    (Lang::Bun, "Recording", "replay", "replay", "replay(): LoadHook", ""),
    (Lang::Rust, "Cache", "constructor", "Cache::with_limit", "pub fn with_limit(max_bytes: u64) -> Cache", ""),
    (Lang::C, "Cache", "constructor", "margen_load_cache_new", "margen_load_cache* margen_load_cache_new(uint64_t max_bytes)", ""),
    (Lang::Cpp, "Cache", "constructor", "Cache", "explicit Cache(uint64_t maxBytes = 0)", "load::Cache(uint64_t maxBytes = 0)"),
    (Lang::Python, "Cache", "constructor", "Cache", "def __init__(self, max_bytes: int = 0)", "Cache(max_bytes: int = 0)"),
    (Lang::Bun, "Cache", "constructor", "Cache", "constructor(maxBytes?: number)", "new Cache(maxBytes?: number)"),
];

/// Whether this table has the members of an interface.
pub fn declares(interface: &str) -> bool {
    MEMBERS.iter().any(|(_, i, ..)| *i == interface)
}

/// Every member with its interface, web name and declaration; an error names one that a binding no longer declares.
pub fn declarations(root: &Path) -> Result<Vec<(Lang, &'static str, &'static str, Declaration)>, String> {
    let mut out = Vec::new();
    for lang in Lang::ALL {
        // The tests' fixture leaves files out.
        if source(lang).iter().any(|path| !root.join(path).exists()) {
            continue;
        }
        let mut text = String::new();
        for path in source(lang) {
            text += &std::fs::read_to_string(root.join(path)).map_err(|e| format!("cannot read {path}: {e}"))?;
        }
        for (_, interface, member, name, find, shown) in MEMBERS.iter().filter(|(l, ..)| *l == lang) {
            if !text.contains(find) {
                return Err(format!("{}: {interface}.{member} is no longer declared as {find:?}", source(lang).join(", ")));
            }
            let signature = if shown.is_empty() { find.trim_start_matches("pub ").to_string() } else { shown.to_string() };
            out.push((lang, *interface, *member, Declaration { name: name.to_string(), signature, home: home(lang, interface).into(), setter: false }));
        }
    }
    Ok(out)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_language_has_every_member() {
        for (_, interface, member, ..) in MEMBERS {
            for lang in Lang::ALL {
                assert_eq!(MEMBERS.iter().filter(|(l, i, m, ..)| (*l, i, m) == (lang, interface, member)).count(), 1, "{} {interface}.{member}", lang.title());
            }
        }
    }
}
