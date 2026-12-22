#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Isolation test for one crate: it must build and pass its tests from a copy of the workspace that contains
# only the crate and its dependencies (no webkit/ tree, no engine build), and its linked test binary must not
# contain engine subsystems it does not own.
# ISOLATION_PROFILE=debug builds and tests the unoptimised profile instead of release: assertions are on (no NDEBUG, so WTF's ASSERT and
# the debug members of RefCounted and LayoutDisallowedScope exist), which is how the assertion-enabled text-control path is verified.
# Usage: scripts/check-isolation.sh CRATE "FORBIDDEN_SYMBOL_REGEX" [DEP_CRATE...]
#   e.g. scripts/check-isolation.sh cssparse 'WebCore::(Document|Render|Style::|Node|Frame|Page)|Skia|SkCanvas|FontCascade' margen-wtf margen-build
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
. scripts/rust-env.sh
crate="$1"; forbidden="$2"; shift 2
profile="${ISOLATION_PROFILE:-release}"
case "$profile" in release) profile_flag=(--release) ;; debug) profile_flag=() ;; *) echo "ISOLATION_PROFILE must be release or debug" >&2; exit 2 ;; esac
deps=("$@")
# A crate's directory: crates/NAME, crates/support/NAME or crates/internal/NAME.
crate_dir() { for d in "crates/$1" "crates/support/$1" "crates/internal/$1"; do [ -f "$d/Cargo.toml" ] && { echo "$d"; return; }; done; echo "no crate $1" >&2; exit 2; }

# Stable per-worktree paths (so cargo can reuse its fingerprints, and concurrent worktrees never share a source copy or a target directory:
# a shared target held another worktree's test binary, which the forbidden-symbol scan then counted as this crate's). ISOLATION_SRC and
# ISOLATION_TARGET override them.
wt="$(basename "$PWD")"
tmp="${ISOLATION_SRC:-/tmp/margen-isolation-src-$wt}"
# One isolation run at a time across all worktrees (upstream): the cargo registry and the ccache are shared, and parallel runs contend for them.
exec 9>/tmp/margen-isolation.lock
flock 9
rm -rf "$tmp"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/crates/support" "$tmp/crates/internal" "$tmp/.cargo"
cp .cargo/config.toml "$tmp/.cargo/"
for c in "$crate" "${deps[@]}"; do d=$(crate_dir "$c"); cp -a "$d" "$tmp/$d"; done
{
  echo '[workspace]'; echo 'resolver = "2"'; printf 'members = ['
  for c in "$crate" "${deps[@]}"; do printf '"%s", ' "$(crate_dir "$c")"; done
  echo ']'
  sed -n '/^\[workspace.package\]/,/^$/p' Cargo.toml
  echo '[profile.release]'; echo 'debug = false'
} > "$tmp/Cargo.toml"
cp Cargo.lock "$tmp/" 2>/dev/null || true

echo "== isolated build ($profile) in $tmp (crates: $crate ${deps[*]})"
test ! -e "$tmp/webkit" && echo "no webkit/ tree present"
target="${ISOLATION_TARGET:-/tmp/margen-isolation-target-$wt-$profile}"
log="$(mktemp)"
status=0
( cd "$tmp" && CARGO_TARGET_DIR="$target" cargo test ${profile_flag[@]+"${profile_flag[@]}"} -p "$crate" -j "${JOBS:-3}" > "$log" 2>&1 ) || status=$?
grep -E "^error|test result|FAILED|Finished" "$log" || true
if [ "$status" -ne 0 ]; then
  # the summary alone hides compiler and linker diagnostics of the native build; show them
  grep -E -B1 -A6 "error(\[|:)|undefined reference|undefined symbol|panicked|FAILED" "$log" | head -150
  echo "ISOLATION FAILED ($crate): the isolated build or its tests failed (full log: $log)"
  exit 1
fi
rm -f "$log"

# The test binaries of this crate only: the target directory is shared by every crate checked from this worktree, and another crate's binary there
# (cssparse, domtree...) must not be scanned with this crate's forbidden set.
bins=$( cd "$tmp" && CARGO_TARGET_DIR="$target" cargo test ${profile_flag[@]+"${profile_flag[@]}"} -p "$crate" --no-run --message-format=json 2>/dev/null \
  | python3 -c 'import json, sys
for line in sys.stdin:
    try:
        m = json.loads(line)
    except ValueError:
        continue
    if m.get("reason") == "compiler-artifact" and m.get("executable") and m.get("profile", {}).get("test"):
        print(m["executable"])' )
echo "== linked test binaries"
fail=0
for b in $bins; do
  size=$(stat -c %s "$b")
  hits=$(nm -C --defined-only "$b" 2>/dev/null | grep -E -c "$forbidden" || true)
  webcore=$({ nm -C --defined-only "$b" 2>/dev/null | grep -o -E 'WebCore::[A-Za-z_]+' || true; } | sort -u | wc -l)
  libs=$({ ldd "$b" | awk '{print $1}' | grep -E -v '^(linux-vdso|/lib64)' || true; } | sed 's/\.so.*//' | tr '\n' ' ')
  printf '%s: %d bytes, %d distinct WebCore:: classes, %d forbidden symbols\n  dynamic libs: %s\n' "$(basename "$b")" "$size" "$webcore" "$hits" "$libs"
  [ "$hits" -eq 0 ] || fail=1
done
echo "== WebCore classes linked:"
for b in $bins; do nm -C --defined-only "$b" 2>/dev/null | grep -o -E 'WebCore::[A-Za-z_]+' || true; done | sort | uniq -c | sort -rn | sed -n 1,15p
if [ "$fail" -eq 0 ]; then echo "ISOLATION OK ($crate)"; else echo "ISOLATION FAILED ($crate): forbidden engine symbols linked"; exit 1; fi
