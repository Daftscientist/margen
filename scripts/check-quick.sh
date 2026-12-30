#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Quick tier of the reference-build check, for changes to webkit/ that affect rendering: build the whole engine,
# then run the quick reftest sample and the feature tests against the golden lists. Needs a large machine.
# The normal checks before review are listed in CONTRIBUTING.md ("Changing engine code").
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

echo "== merge-conflict markers"
if git grep -nE '^(<<<<<<<|>>>>>>>) ' -- docs scripts webkit/Source/WebCore webkit/Source/Margen; then echo "ERROR: conflict markers committed"; exit 1; fi

echo "== build"
JOBS="${JOBS:-3}" scripts/build.sh margen_smoke margen_render margen_reftest margen_features margen_snapshot 2>&1 | tail -2

# Plumbing checks of the cut interfaces (lead, 2026-12-02): G1 services and the G3 IS/IR/SV layers in
# margen_g1_plumbing, the G3 animation layer in margen_g3_an_plumbing. D1, N1 and Z switch paths these cover.
echo "== plumbing"
JOBS="${JOBS:-3}" scripts/build.sh margen_g1_plumbing margen_g3_an_plumbing margen_g4_p3_plumbing margen_g4_p4_plumbing margen_g4_p6_plumbing margen_g5_plumbing margen_g4_p1_plumbing margen_g4_p9_plumbing margen_g4_p2_plumbing margen_g4_p11_plumbing margen_g4_p5_plumbing margen_g4_p8_plumbing margen_g4_p10_plumbing 2>&1 | tail -1
"${BUILD_DIR:-build/htmlcss}/bin/margen_g1_plumbing" | grep -E "PASS|FAIL"
"${BUILD_DIR:-build/htmlcss}/bin/margen_g3_an_plumbing" | tail -1
"${BUILD_DIR:-build/htmlcss}/bin/margen_g4_p3_plumbing" | tail -1
"${BUILD_DIR:-build/htmlcss}/bin/margen_g4_p4_plumbing" | tail -1
"${BUILD_DIR:-build/htmlcss}/bin/margen_g4_p6_plumbing" | tail -1
"${BUILD_DIR:-build/htmlcss}/bin/margen_g5_plumbing" | tail -1
"${BUILD_DIR:-build/htmlcss}/bin/margen_g4_p1_plumbing" | tail -1
"${BUILD_DIR:-build/htmlcss}/bin/margen_g4_p9_plumbing" | tail -1
"${BUILD_DIR:-build/htmlcss}/bin/margen_g4_p2_plumbing" | tail -1
"${BUILD_DIR:-build/htmlcss}/bin/margen_g4_p11_plumbing" | tail -1
"${BUILD_DIR:-build/htmlcss}/bin/margen_g4_p5_plumbing" | tail -1
"${BUILD_DIR:-build/htmlcss}/bin/margen_g4_p8_plumbing" | tail -1
"${BUILD_DIR:-build/htmlcss}/bin/margen_g4_p10_plumbing" | tail -1

# G1 closing step Z (Z-D): the layer include gate is a required step. It reads Ninja's dependency records of the
# tree just built; any G1 violation fails the tier. G2-boundary pairs are listed but not counted (lead decision).
echo "== G1 include gate (fail-closed self-test, then the tree)"
python3 -I scripts/check-layer-includes.py --self-test
python3 -I scripts/check-layer-includes.py --build "${BUILD_DIR:-build/htmlcss}" | tail -1

# G2 closing step Z: the css model gate is a required step. Link closure (zero css seams, plain closure at most 6 MB, zero resload seams (O2)),
# the model include scan (zero) and the cssparse isolation test (builds the crate without the webkit/ tree). Needs the tree just built.
echo "== G2 gate (link closure, model includes, cssparse isolation)"
BUILD_DIR="${BUILD_DIR:-build/htmlcss}" scripts/g2-gate.sh | grep -E "^G2 (css|resload|link|includes|cssmodel|acceptance)|ISOLATION"
# G3 closing step Z2: the dom gate is a required step. Link closure (domtree and markdom: zero seams, at most 6 MB; svgdom (O2): zero seams, at most 3 MB,
# all three above the lower-crate boundary, which is decided by the unit that defines each symbol; a symbol defined above dom is a seam whatever its class is), the
# per-translation-unit include scan of the domtree and markdom manifests (zero upper-layer headers) and the owner table of svgdom's vendored upper headers. The crates'
# isolation builds are scripts/g3-isolation.sh (docs/cut/G3-design.md "Z2: results").
echo "== G3 gate (link closure, includes)"
BUILD_DIR="${BUILD_DIR:-build/htmlcss}" scripts/g3-gate.sh | grep -E "^G3 (domtree|markdom|svgdom|link|includes)|^ERROR"
# One file, one owner: every file under crates/*/native exists in exactly one crate and has no original left in webkit/ (the crates are the source;
# this replaced the vendored-snapshot freshness check when the copies became the source). Fail-closed self-test first, then the tree.
echo "== one owner per file (fail-closed self-test, then the tree)"
python3 -I scripts/check-one-owner.py --selftest | tail -1
python3 -I scripts/check-one-owner.py
echo "== one list of settings, and a reason for each that is off"
python3 -I scripts/check-settings-profile.py
echo "== assertion-enabled LayoutDisallowedScope state (lower layer only)"
scripts/check-assertion-state.sh

echo "== quick reftests"
RUN="build/reftests/runs/quick-check-quick"
rm -rf "$RUN"
scripts/run-reftests.sh --tier quick --workers 2 --name check-quick | grep -E "^run |canary|blank-versus"

echo "== ratchet (golden tests that are in the quick sample)"
python3 -I scripts/ratchet.py check <(grep -Fxf tests/reftests/quick.txt tests/golden/reftest-pass.txt) "$RUN/pass.txt"

if [ -x scripts/run-features.sh ]; then
  echo "== feature tests"
  scripts/run-features.sh
fi
echo "QUICK TIER OK"
