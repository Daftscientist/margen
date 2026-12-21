//! Link-time optimisation across Rust and C++.
//!
//! Cross-language LTO is on when the Rust code is compiled with `-Clinker-plugin-lto` (the `release-lto`
//! profile's documented command sets it; see docs/DECISIONS.md, 2026-12-21). rustc then leaves LLVM bitcode in
//! its objects instead of machine code, and so does clang for the C++ when it is given `-flto=thin`: the linker
//! optimises both together, so a Rust call into a small C++ shim function can be inlined like a Rust call. One
//! switch turns on both halves, so the C++ is never bitcode while the Rust side is not (or the reverse).
//!
//! Every bitcode object is read by the LLVM inside the linker. On Linux rustc links with its own `rust-lld`,
//! which is built from the same LLVM as rustc, so rustc's bitcode always matches the linker. clang's bitcode must
//! be readable by that LLVM: LLVM reads bitcode written by an older or equal version, never a newer one. So the
//! check here compares clang's LLVM major version with rustc's (`rustc -vV`, "LLVM version: N.x.y"):
//!
//! * equal: the supported combination;
//! * clang older: accepted, because the linker's LLVM (rustc's) reads older bitcode;
//! * clang newer: an error, because nothing in the link could read clang's bitcode.

use std::process::Command;

/// Whether the crate is being built with cross-language LTO: `-Clinker-plugin-lto` is among the Rust flags
/// (`CARGO_ENCODED_RUSTFLAGS`, which Cargo gives build scripts).
pub fn cross_language_lto() -> bool {
    std::env::var("CARGO_ENCODED_RUSTFLAGS").map(|flags| rustflags_enable_lto(&flags)).unwrap_or(false)
}

/// Whether Cargo's encoded Rust flags (separated by 0x1f) turn on `linker-plugin-lto`, as `-Clinker-plugin-lto`,
/// `-C linker-plugin-lto` or with a value other than an explicit "off" (`=no`, `=n`, `=off`, `=false`).
fn rustflags_enable_lto(encoded: &str) -> bool {
    let flags: Vec<&str> = encoded.split('\x1f').filter(|f| !f.is_empty()).collect();
    let mut enabled = false;
    for (i, flag) in flags.iter().enumerate() {
        let option = if let Some(option) = flag.strip_prefix("-C") {
            if option.is_empty() {
                flags.get(i + 1).copied().unwrap_or("")
            } else {
                option
            }
        } else if let Some(option) = flag.strip_prefix("--codegen=") {
            option
        } else if *flag == "--codegen" {
            flags.get(i + 1).copied().unwrap_or("")
        } else {
            continue;
        };
        if let Some(rest) = option.strip_prefix("linker-plugin-lto") {
            // A later flag overrides an earlier one, as in rustc.
            enabled = match rest.strip_prefix('=') {
                None if rest.is_empty() => true,
                None => continue,
                Some(value) => !matches!(value, "no" | "n" | "off" | "false"),
            };
        }
    }
    enabled
}

/// When the build uses cross-language LTO, compile `build`'s C and C++ as ThinLTO bitcode, after checking that
/// the linker can read clang's bitcode (see the module documentation). Does nothing otherwise.
pub fn apply(build: &mut cc::Build) {
    if !cross_language_lto() {
        return;
    }
    check_llvm_versions(build);
    build.flag("-flto=thin");
}

/// Panics when clang's LLVM is newer than rustc's, which links the bitcode.
fn check_llvm_versions(build: &cc::Build) {
    let rustc = std::env::var("RUSTC").unwrap_or_else(|_| "rustc".into());
    let rustc_text = run(Command::new(&rustc).arg("-vV"));
    let rustc_llvm = rustc_llvm_major(&rustc_text).unwrap_or_else(|| panic!("cross-language LTO: `{rustc} -vV` names no LLVM version:\n{rustc_text}"));
    let compiler = build.get_compiler();
    let clang_text = run(Command::new(compiler.path()).arg("--version"));
    let clang_llvm = clang_major(&clang_text).unwrap_or_else(|| {
        panic!("cross-language LTO needs clang (the C++ must be LLVM bitcode); {} says:\n{clang_text}", compiler.path().display())
    });
    if let Err(message) = compatible(clang_llvm, rustc_llvm) {
        panic!("cross-language LTO: {message} ({} is LLVM {clang_llvm}, {rustc} is LLVM {rustc_llvm})", compiler.path().display());
    }
}

/// Whether bitcode from clang's LLVM major version can be linked by rustc's: an error message when it cannot.
fn compatible(clang_llvm: u32, rustc_llvm: u32) -> Result<(), String> {
    if clang_llvm > rustc_llvm {
        Err("clang is newer than rustc, and the linker (rustc's rust-lld, built from rustc's LLVM) cannot read bitcode from a newer LLVM; use a clang whose LLVM major version is rustc's".into())
    } else {
        Ok(())
    }
}

fn run(command: &mut Command) -> String {
    let output = command.output().unwrap_or_else(|e| panic!("cross-language LTO: running {command:?}: {e}"));
    String::from_utf8_lossy(&output.stdout).into_owned() + &String::from_utf8_lossy(&output.stderr)
}

/// The major version in `rustc -vV`'s "LLVM version: 23.1.5" line.
fn rustc_llvm_major(text: &str) -> Option<u32> {
    text.lines().find_map(|line| line.strip_prefix("LLVM version: ")).and_then(leading_number)
}

/// The major version in `clang --version`'s first line ("Ubuntu clang version 20.1.2 (...)").
fn clang_major(text: &str) -> Option<u32> {
    let line = text.lines().next()?;
    let (_, version) = line.split_once("clang version ")?;
    leading_number(version)
}

fn leading_number(text: &str) -> Option<u32> {
    let digits: String = text.trim().chars().take_while(|c| c.is_ascii_digit()).collect();
    digits.parse().ok()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn linker_plugin_lto_in_any_spelling() {
        assert!(rustflags_enable_lto("-Clinker-plugin-lto"));
        assert!(rustflags_enable_lto("-C\x1flinker-plugin-lto"));
        assert!(rustflags_enable_lto("-Copt-level=3\x1f-Clinker-plugin-lto=/usr/lib/LLVMgold.so"));
        assert!(rustflags_enable_lto("--codegen=linker-plugin-lto"));
        assert!(rustflags_enable_lto("--codegen\x1flinker-plugin-lto=yes"));
        assert!(!rustflags_enable_lto(""));
        assert!(!rustflags_enable_lto("-Clink-arg=-Wl,--error-limit=0"));
        assert!(!rustflags_enable_lto("-Clinker-plugin-lto=no"));
        // The last flag wins.
        assert!(!rustflags_enable_lto("-Clinker-plugin-lto\x1f-Clinker-plugin-lto=off"));
        assert!(rustflags_enable_lto("-Clinker-plugin-lto=off\x1f-Clinker-plugin-lto"));
        // Another option that starts with the same letters.
        assert!(!rustflags_enable_lto("-Clinker-plugin-ltox"));
    }

    #[test]
    fn versions_are_read_from_the_tools_own_words() {
        let rustc = "rustc 1.100.1 (20ddd0171 2026-11-25)\nbinary: rustc\nhost: x86_64-unknown-linux-gnu\nrelease: 1.100.1\nLLVM version: 23.1.5\n";
        assert_eq!(rustc_llvm_major(rustc), Some(23));
        assert_eq!(rustc_llvm_major("rustc 1.0.0\n"), None);
        assert_eq!(clang_major("Ubuntu clang version 20.1.2 (0ubuntu1~24.04.3)\nTarget: x86_64-pc-linux-gnu\n"), Some(20));
        assert_eq!(clang_major("clang version 23.0.0git (https://github.com/llvm/llvm-project abc)\n"), Some(23));
        assert_eq!(clang_major("gcc (Ubuntu 13.3.0) 13.3.0\n"), None);
    }

    #[test]
    fn the_linker_reads_older_or_equal_bitcode_only() {
        assert!(compatible(23, 23).is_ok());
        assert!(compatible(20, 23).is_ok());
        assert!(compatible(24, 23).is_err());
    }
}
