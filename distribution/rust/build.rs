// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// Build script of the published `margen-abi` crate (distribution/package.py writes it into the crate at release time; the
// workspace's own `margen-abi` has a different build script and compiles the engine).
//
// The published crates contain no C++. Everything native is `libmargen`, the shared library of the release, and this script
// is what gets it:
//
//   1. MARGEN_SDK_DIR names an unpacked SDK (a folder with lib/ and include/): used as it is.
//   2. Otherwise the SDK archive of this release for the target is downloaded from the release's page, and its SHA-256 is
//      compared with the digest in release.txt, which was written into this crate when it was published. A different digest
//      stops the build: the file is never used, and nothing else is tried.
//   3. When no archive can be fetched (no network, no archive for the target, MARGEN_BUILD_FROM_SOURCE=1), the SDK is built
//      from source: the repository at the release's commit is cloned (or MARGEN_SOURCE_DIR is used) and
//      `cargo build --release -p margen` makes the library. That compiles WebKit's C++ and takes a long time; it needs git,
//      Python 3, a C++ toolchain and clang (see docs/INSTALL.md in the repository).
//
// Then Cargo is told to link `margen` from the SDK's lib/. Nothing is written outside OUT_DIR.
//
// Settings, all optional:
//   MARGEN_SDK_DIR            an unpacked SDK to use instead of downloading
//   MARGEN_RELEASE_BASE_URL   where the release assets are (default: the repository's GitHub releases), for mirrors and tests
//   MARGEN_SDK_CACHE          a folder that keeps downloaded archives between builds
//   MARGEN_BUILD_FROM_SOURCE  1 to skip the download
//   MARGEN_SOURCE_DIR         a checkout of the repository at the release's commit, for the source build
//   MARGEN_SOURCE_TARGET_DIR  where the source build keeps its Cargo target directory (default: inside OUT_DIR)

use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;

const REPOSITORY: &str = "@REPOSITORY@";
const DOWNLOAD_BASE: &str = "@DOWNLOAD_BASE@";
/// An SDK archive is about 25 MB. Anything larger than this is not one.
const MAX_ARCHIVE_BYTES: u64 = 256 * 1024 * 1024;
/// The release's tag, its commit and the SHA-256 of every SDK archive, written when the crate is published.
const RELEASE: &str = include_str!("release.txt");

struct Release {
    tag: String,
    commit: String,
    /// target triple, SHA-256 of `margen-<version>-<target>.tar.gz`
    archives: Vec<(String, String)>,
}

fn parse_release() -> Release {
    let mut release = Release { tag: String::new(), commit: String::new(), archives: Vec::new() };
    for line in RELEASE.lines().map(str::trim).filter(|l| !l.is_empty() && !l.starts_with('#')) {
        let mut words = line.split_whitespace();
        match (words.next(), words.next()) {
            (Some("tag"), Some(tag)) => release.tag = tag.to_owned(),
            (Some("commit"), Some(commit)) => release.commit = commit.to_owned(),
            (Some(target), Some(digest)) if digest.len() == 64 => release.archives.push((target.to_owned(), digest.to_owned())),
            _ => panic!("release.txt: cannot read the line {line:?}"),
        }
    }
    assert!(!release.tag.is_empty() && release.commit.len() == 40, "release.txt names no tag and commit");
    release
}

fn main() {
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=release.txt");
    for name in ["MARGEN_SDK_DIR", "MARGEN_RELEASE_BASE_URL", "MARGEN_SDK_CACHE", "MARGEN_BUILD_FROM_SOURCE", "MARGEN_SOURCE_DIR", "MARGEN_SOURCE_TARGET_DIR"] {
        println!("cargo:rerun-if-env-changed={name}");
    }
    // docs.rs builds with no network and never links.
    if env::var_os("DOCS_RS").is_some() {
        return;
    }
    let out = PathBuf::from(env::var("OUT_DIR").unwrap());
    let target = env::var("TARGET").unwrap();
    let version = env::var("CARGO_PKG_VERSION").unwrap();
    let release = parse_release();

    let sdk = if let Some(dir) = env::var_os("MARGEN_SDK_DIR") {
        PathBuf::from(dir)
    } else {
        let digest = release.archives.iter().find(|(t, _)| *t == target).map(|(_, d)| d.as_str());
        let downloaded = match digest {
            Some(digest) if env::var("MARGEN_BUILD_FROM_SOURCE").as_deref() != Ok("1") => fetch_sdk(&out, &release, &version, &target, digest),
            Some(_) => None,
            None => {
                println!("cargo:warning=there is no prebuilt Margen library for {target}; building it from source");
                None
            }
        };
        downloaded.unwrap_or_else(|| build_from_source(&out, &release, &target))
    };

    let lib = sdk.join("lib");
    let library = lib.join(library_file(&target));
    if !library.is_file() || !sdk.join("include/margen/abi.h").is_file() {
        panic!("{} is not a Margen SDK: it needs {} and include/margen/abi.h", sdk.display(), library.display());
    }
    println!("cargo:rustc-link-search=native={}", lib.display());
    println!("cargo:rustc-link-lib=dylib=margen");
    // For crates that build against the C headers (a build script, a `cc` build): `DEP_MARGEN_SDK_*` in their environment.
    println!("cargo:root={}", sdk.display());
    println!("cargo:include={}", sdk.join("include").display());
    println!("cargo:lib={}", lib.display());
}

fn library_file(target: &str) -> &'static str {
    if target.contains("windows") {
        "margen.dll"
    } else if target.contains("apple") {
        "libmargen.dylib"
    } else {
        "libmargen.so"
    }
}

/// Downloads, checks and unpacks the release's SDK for `target`. `None` when it cannot be downloaded; a wrong checksum is
/// an error, not a reason to try something else.
fn fetch_sdk(out: &Path, release: &Release, version: &str, target: &str, expected: &str) -> Option<PathBuf> {
    let name = format!("margen-{version}-{target}");
    let base = env::var("MARGEN_RELEASE_BASE_URL").unwrap_or_else(|_| DOWNLOAD_BASE.to_owned());
    let url = format!("{}/{}/{name}.tar.gz", base.trim_end_matches('/'), release.tag);
    let cache = env::var_os("MARGEN_SDK_CACHE").map(PathBuf::from).unwrap_or_else(|| out.join("download"));
    fs::create_dir_all(&cache).unwrap();
    let archive = cache.join(format!("{name}.tar.gz"));

    // A cached archive is checked like a fresh one; one that no longer matches is fetched again.
    let cached = archive.is_file() && sha256_file(&archive).as_deref() == Ok(expected);
    if !cached {
        let partial = archive.with_extension("part");
        let _ = fs::remove_file(&partial);
        // The release asset page redirects to a CDN, so redirects are followed. Only https is accepted, unless the base URL
        // was changed on purpose (a local mirror or a test).
        let protocols = if env::var_os("MARGEN_RELEASE_BASE_URL").is_some() { "=https,http" } else { "=https" };
        let status = Command::new("curl")
            .args(["--fail", "--silent", "--show-error", "--location", "--proto", protocols, "--proto-redir", protocols])
            .args(["--connect-timeout", "30", "--retry", "2", "--max-filesize", &MAX_ARCHIVE_BYTES.to_string(), "--output"])
            .arg(&partial)
            .arg(&url)
            .status();
        match status {
            Ok(s) if s.success() => {}
            Ok(s) => {
                println!("cargo:warning=could not download {url} ({s}); building from source");
                let _ = fs::remove_file(&partial);
                return None;
            }
            Err(e) => {
                println!("cargo:warning=could not run curl to download {url} ({e}); building from source");
                return None;
            }
        }
        fs::rename(&partial, &archive).unwrap();
    }
    let actual = sha256_file(&archive).unwrap_or_else(|e| panic!("cannot read {}: {e}", archive.display()));
    if actual != expected {
        let _ = fs::remove_file(&archive);
        panic!(
            "the SDK archive {url} has the SHA-256 digest {actual}, but this version of the crate was published with {expected}. \
             The file was not used. Check your network and any mirror, and try again."
        );
    }

    let unpacked = out.join("sdk");
    let _ = fs::remove_dir_all(&unpacked);
    fs::create_dir_all(&unpacked).unwrap();
    let status = Command::new("tar").arg("-xzf").arg(&archive).arg("-C").arg(&unpacked).status();
    if !matches!(status, Ok(s) if s.success()) {
        panic!("could not unpack {} with tar", archive.display());
    }
    Some(unpacked.join(name))
}

/// Builds the SDK from the repository at the release's commit.
fn build_from_source(out: &Path, release: &Release, target: &str) -> PathBuf {
    println!("cargo:warning=building Margen's engine from source: this compiles WebKit's C++ and takes a long time");
    let source = match env::var_os("MARGEN_SOURCE_DIR") {
        Some(dir) => {
            let dir = PathBuf::from(dir);
            // A checkout of another commit builds a library that this crate was not published with: say so, but it is the user's choice.
            let head = Command::new("git").arg("-C").arg(&dir).args(["rev-parse", "HEAD"]).output().ok().filter(|o| o.status.success());
            if let Some(head) = head {
                if String::from_utf8_lossy(&head.stdout).trim() != release.commit {
                    println!("cargo:warning=MARGEN_SOURCE_DIR is not at the commit {} this release was made from", release.commit);
                }
            }
            dir
        }
        None => {
            let dir = out.join("source");
            if !dir.join(".git").is_dir() {
                run(Command::new("git").args(["clone", "--quiet", "--no-checkout", REPOSITORY]).arg(&dir), "git clone");
            }
            run(Command::new("git").arg("-C").arg(&dir).args(["checkout", "--quiet", &release.commit]), "git checkout");
            dir
        }
    };
    let target_dir = env::var_os("MARGEN_SOURCE_TARGET_DIR").map(PathBuf::from).unwrap_or_else(|| out.join("source-target"));
    let cargo = env::var("CARGO").unwrap_or_else(|_| "cargo".into());
    let mut build = Command::new(cargo);
    build.current_dir(&source).args(["build", "--release", "-p", "margen"]).arg("--target-dir").arg(&target_dir);
    // For the machine this build runs on, Cargo's own folder layout is kept (target/release); another target has its own folder.
    let cross = env::var("HOST").map_or(true, |host| host != target);
    if cross {
        build.arg("--target").arg(target);
    }
    // The settings of this build do not apply to the engine's build: it is a different program with its own flags.
    for name in ["CARGO_ENCODED_RUSTFLAGS", "RUSTFLAGS", "CARGO_BUILD_TARGET", "CARGO_TARGET_DIR", "OUT_DIR", "TARGET", "HOST", "PROFILE", "OPT_LEVEL", "DEBUG"] {
        build.env_remove(name);
    }
    run(&mut build, "cargo build -p margen");
    let release_dir = if cross { target_dir.join(target).join("release") } else { target_dir.join("release") };
    let library = release_dir.join(library_file(target));
    let sdk = out.join("sdk-from-source");
    let _ = fs::remove_dir_all(&sdk);
    let mut assemble = Command::new(env::var("PYTHON").unwrap_or_else(|_| "python3".into()));
    assemble
        .current_dir(&source)
        .args(["distribution/package.py", "sdk", "--target", target, "--version", &env::var("CARGO_PKG_VERSION").unwrap(), "--library"])
        .arg(&library)
        .arg("--output")
        .arg(&sdk);
    run(&mut assemble, "python3 distribution/package.py sdk");
    sdk.join(format!("margen-{}-{target}", env::var("CARGO_PKG_VERSION").unwrap()))
}

fn run(command: &mut Command, what: &str) {
    match command.status() {
        Ok(s) if s.success() => {}
        Ok(s) => panic!("{what} failed ({s}); building Margen from source needs git, Python 3, a C++ toolchain and clang, see docs/INSTALL.md in {REPOSITORY}"),
        Err(e) => panic!("could not run {what}: {e}; building Margen from source needs git, Python 3, a C++ toolchain and clang, see docs/INSTALL.md in {REPOSITORY}"),
    }
}

// ---- SHA-256 (FIPS 180-4), so that the check needs no tool and no crate ---------------------------------------------------

fn sha256_file(path: &Path) -> Result<String, String> {
    use std::io::Read;
    let mut file = fs::File::open(path).map_err(|e| e.to_string())?;
    let mut state = Sha256::new();
    let mut buffer = vec![0u8; 1 << 20];
    loop {
        let n = file.read(&mut buffer).map_err(|e| e.to_string())?;
        if n == 0 {
            break;
        }
        state.update(&buffer[..n]);
    }
    Ok(state.finish().iter().map(|b| format!("{b:02x}")).collect())
}

struct Sha256 {
    h: [u32; 8],
    block: [u8; 64],
    filled: usize,
    length: u64,
}

const K: [u32; 64] = [
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
    0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
    0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
    0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
];

impl Sha256 {
    fn new() -> Sha256 {
        Sha256 { h: [0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19], block: [0; 64], filled: 0, length: 0 }
    }

    fn update(&mut self, mut data: &[u8]) {
        self.length += data.len() as u64;
        while !data.is_empty() {
            let n = (64 - self.filled).min(data.len());
            self.block[self.filled..self.filled + n].copy_from_slice(&data[..n]);
            self.filled += n;
            data = &data[n..];
            if self.filled == 64 {
                let block = self.block;
                self.compress(&block);
                self.filled = 0;
            }
        }
    }

    fn finish(mut self) -> [u8; 32] {
        let bits = self.length * 8;
        self.update(&[0x80]);
        while self.filled != 56 {
            self.update(&[0]);
        }
        self.update(&bits.to_be_bytes());
        let mut digest = [0u8; 32];
        for (i, word) in self.h.iter().enumerate() {
            digest[i * 4..i * 4 + 4].copy_from_slice(&word.to_be_bytes());
        }
        digest
    }

    fn compress(&mut self, block: &[u8; 64]) {
        let mut w = [0u32; 64];
        for i in 0..16 {
            w[i] = u32::from_be_bytes([block[i * 4], block[i * 4 + 1], block[i * 4 + 2], block[i * 4 + 3]]);
        }
        for i in 16..64 {
            let s0 = w[i - 15].rotate_right(7) ^ w[i - 15].rotate_right(18) ^ (w[i - 15] >> 3);
            let s1 = w[i - 2].rotate_right(17) ^ w[i - 2].rotate_right(19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16].wrapping_add(s0).wrapping_add(w[i - 7]).wrapping_add(s1);
        }
        let [mut a, mut b, mut c, mut d, mut e, mut f, mut g, mut h] = self.h;
        for i in 0..64 {
            let s1 = e.rotate_right(6) ^ e.rotate_right(11) ^ e.rotate_right(25);
            let ch = (e & f) ^ (!e & g);
            let t1 = h.wrapping_add(s1).wrapping_add(ch).wrapping_add(K[i]).wrapping_add(w[i]);
            let s0 = a.rotate_right(2) ^ a.rotate_right(13) ^ a.rotate_right(22);
            let maj = (a & b) ^ (a & c) ^ (b & c);
            let t2 = s0.wrapping_add(maj);
            h = g;
            g = f;
            f = e;
            e = d.wrapping_add(t1);
            d = c;
            c = b;
            b = a;
            a = t1.wrapping_add(t2);
        }
        for (state, add) in self.h.iter_mut().zip([a, b, c, d, e, f, g, h]) {
            *state = state.wrapping_add(add);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn hex(data: &[u8]) -> String {
        let mut state = Sha256::new();
        state.update(data);
        state.finish().iter().map(|b| format!("{b:02x}")).collect()
    }

    #[test]
    fn sha256_matches_the_published_test_vectors() {
        assert_eq!(hex(b""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        assert_eq!(hex(b"abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        assert_eq!(hex(b"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"), "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
        // Longer than one block and fed in uneven pieces.
        let mut state = Sha256::new();
        for _ in 0..1000 {
            state.update(&[b'a'; 1000]);
        }
        let digest: String = state.finish().iter().map(|b| format!("{b:02x}")).collect();
        assert_eq!(digest, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    }

    #[test]
    fn release_lines_are_read() {
        let release = parse_release();
        assert!(!release.tag.is_empty());
    }
}
